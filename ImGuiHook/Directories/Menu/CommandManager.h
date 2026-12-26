#pragma once
#include <deque>
#include <algorithm>
#include <string>
#include <filesystem>
#include <fstream>
#include <windows.h>
#include "../ImGui/imgui.h"

// Owned by the render thread. Only one Lua script may be outstanding.
class CommandManager {
    using Reply = void (*)(bool, const std::string&);
    struct Entry {
        unsigned id;
        std::string script, status;
        bool error = false;
        Reply reply = nullptr;
        std::string response;
    };
    std::deque<Entry> pending, history;
    unsigned sequence = 0;
    std::filesystem::path script, result;
    ULONGLONG started = 0, nextPoll = 0;
    bool active = false;

    void finish(std::string message, bool error = true, const std::string& data = {}) {
        auto& entry = pending.front();
        auto callback = entry.reply;
        entry.response = data;
        entry.status = std::move(message);
        entry.error = error;
        history.push_front(std::move(entry));
        if (history.size() > 100) history.pop_back();
        pending.pop_front();
        if (!script.empty()) DeleteFileW(script.c_str());
        if (!result.empty()) DeleteFileW(result.c_str());
        script.clear();
        result.clear();
        active = false;
        if (callback) {
            const auto resultText = error ? history.front().status : data;
            callback(!error, resultText);
        }
    }

    void dispatch(HMODULE module) {
        if (!module) return finish("Python DLL unavailable");
        auto ready = reinterpret_cast<int (__cdecl*)()>(GetProcAddress(module, "Py_IsInitialized"));
        auto ensure = reinterpret_cast<int (__cdecl*)()>(GetProcAddress(module, "PyGILState_Ensure"));
        auto release = reinterpret_cast<void (__cdecl*)(int)>(GetProcAddress(module, "PyGILState_Release"));
        auto run = reinterpret_cast<int (__cdecl*)(const char*, void*)>(GetProcAddress(module, "PyRun_SimpleStringFlags"));
        if (!ready || !ensure || !release || !run) return finish("Missing Python exports");
        if (!ready()) return finish("Python is not initialized");

        std::error_code ec;
        auto dir = std::filesystem::current_path(ec);
        if (ec) return finish("Cannot locate working folder");
        const auto stem = "anno_cmd_" + std::to_string(GetCurrentProcessId()) + "_" +
            std::to_string(GetTickCount64()) + "_" + std::to_string(pending.front().id);
        script = dir / (stem + ".lua");
        result = dir / (stem + ".txt");
        std::ofstream out(script, std::ios::binary);
        out << "local _f=io.open(\"" << result.generic_u8string() << "\",\"w\") if _f then _f:write('STARTED\\n') _f:close() end\n"
            << "local ok,err=pcall(function()\n" << pending.front().script <<
            "\nend)\nlocal f=io.open(\"" << result.generic_u8string() <<
            "\",\"w\")\nif f then\nif ok then f:write('OK') if type(err)=='string' then f:write('\\n'..err) end else f:write('ERROR '..(tostring(err):gsub('[\\r\\n]', ' '))) end\n"
            "f:write('\\nEND\\n')\nf:close()\nend\n";
        out.close();
        if (!out) return finish("Cannot write command file");
        const auto call = "console.startScript(\"" + script.generic_u8string() + "\")";
        int state = ensure();
        int rc = run(call.c_str(), nullptr);
        release(state);
        if (rc) return finish("Python dispatch failed");
        started = GetTickCount64();
        nextPoll = started;
        active = true;
    }

public:
    void enqueue(const std::string& code, Reply reply = nullptr) {
        if (pending.size() >= 32) {
            if (reply) reply(false, "Queue full");
            history.push_front({++sequence, code, "Queue full, discarded", true});
            if (history.size() > 100) history.pop_back();
            return;
        }
        pending.push_back({++sequence, code, "Queued", false, reply});
    }

    void cancelQueued() {
        while (pending.size() > (active ? 1u : 0u)) {
            auto reply = pending.back().reply;
            pending.pop_back();
            if (reply) reply(false, "Cancelled");
        }
    }

    bool idle() const { return pending.empty(); }

    void tick() {
        if (pending.empty()) return;
        process(active ? nullptr : GetModuleHandleW(L"python35.dll"), GetTickCount64());
    }

    const char* lastStatus() const { return history.empty() ? "" : history.front().status.c_str(); }

    void process(HMODULE module, ULONGLONG now) {
        if (pending.empty()) return;
        if (!active) return dispatch(module);
        if (now < nextPoll) return;
        nextPoll = now + 50;
        std::ifstream in(result);
        std::string line, part, data;
        if (std::getline(in, line)) {
            while (std::getline(in, part)) {
                if (part == "END" && !in.eof()) {
                    in.close();
                    return finish(line == "OK" ? (data.empty() ? "Lua completed" : "Reply received") : line,
                                  line != "OK", data);
                }
                if (!data.empty()) data += '\n';
                data += part;
            }
        }
        in.close();
        if (now - started >= (pending.front().reply ? 15000 : 5000)) {
            cancelQueued();
            if (line == "STARTED")
                finish("Timeout (Lua started, aborted inside call). Queue cleared.");
            else
                finish("Timeout (Lua never started). Queue cleared.");
        }
    }

    int failures() const {
        return int(std::count_if(history.begin(),history.end(),[](const Entry& item) { return item.error; }));
    }
    int timeouts() const {
        return int(std::count_if(history.begin(),history.end(),[](const Entry& item) {
            return item.status.rfind("Timeout",0)==0;
        }));
    }
    void summary() const {
        if (!pending.empty()) ImGui::Text("Queue   %u pending", unsigned(pending.size()));
        else if (!history.empty()) {
            const auto& e=history.front();
            ImGui::TextColored(e.error ? ImVec4(1,.55f,.46f,1) : ImVec4(.49f,.87f,.69f,1),
                "#%u   %.60s",e.id,e.status.c_str());
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s",e.status.c_str());
        } else ImGui::TextDisabled("Queue idle");
    }

    void panel() {
        ImGui::TextWrapped("Lua completion means the script returned without an error. Check the game for the actual effect.");
        if (ImGui::Button("Clear history")) history.clear();
        ImGui::SameLine();
        if (ImGui::Button("Cancel queued")) cancelQueued();
        ImGui::Separator();
        for (auto& item : pending)
            ImGui::Text("#%u  %s", item.id, active && &item == &pending.front() ? "Waiting for Lua" : "Queued");
        for (const auto& item : history) {
            ImGui::PushID(int(item.id));
            ImGui::TextColored(item.error ? ImVec4(1,.5f,.4f,1) : ImVec4(.5f,.9f,.65f,1),
                "#%u  %s", item.id, item.status.c_str());
            if (!item.response.empty() && ImGui::TreeNode("Game reply")) {
                ImGui::TextUnformatted(item.response.c_str());
                ImGui::TreePop();
            }
            if (ImGui::TreeNode("Script")) {
                ImGui::TextWrapped("%s", item.script.c_str());
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
    }
};
