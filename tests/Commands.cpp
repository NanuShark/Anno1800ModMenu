#include "../ImGuiHook/Directories/Menu/CommandManager.h"
#include <cassert>

namespace fs = std::filesystem;
static int initialized = 1, calls = 0, gil = 0;
static fs::path script;
extern "C" {
    __declspec(dllexport) int Py_IsInitialized() { return initialized; }
    __declspec(dllexport) int PyGILState_Ensure() { return ++gil; }
    __declspec(dllexport) void PyGILState_Release(int state) { assert(state == 1); --gil; }
    __declspec(dllexport) int PyRun_SimpleStringFlags(const char* code, void*) {
        assert(gil == 1);
        std::string call(code);
        script = fs::u8path(call.substr(call.find('"') + 1, call.rfind('"') - call.find('"') - 1));
        assert(fs::exists(script));
        ++calls;
        return 0;
    }
}

int main() {
    CommandManager manager;
    auto module = GetModuleHandleW(nullptr);
    manager.enqueue("first()");
    manager.process(nullptr, 0);
    assert(manager.idle() && !calls);
    initialized = 0;
    manager.enqueue("second()");
    manager.process(module, 0);
    assert(manager.idle() && !calls);
    initialized = 1;
    manager.enqueue("third()");
    manager.enqueue("fourth()");
    manager.process(module, 0);
    assert(calls == 1 && !gil);
    auto first = script;
    auto result = fs::path(script).replace_extension(".txt");
    std::ofstream(result) << "OK\n";
    manager.process(module, GetTickCount64()+100);
    assert(calls == 1 && fs::exists(first));
    std::ofstream(result) << "OK\nEND\n";
    manager.process(module, GetTickCount64()+200);
    assert(!fs::exists(first) && !fs::exists(result));
    assert(std::string(manager.lastStatus()) == "Lua completed");
    manager.process(module, 0);
    assert(calls == 2 && script != first);
    std::ofstream(fs::path(script).replace_extension(".txt")) << "ERROR no ship\nEND\n";
    manager.process(module, GetTickCount64()+100);
    assert(manager.idle() && std::string(manager.lastStatus()) == "ERROR no ship");
    static std::string response;
    manager.enqueue("return 'data'", [](bool ok, const std::string& data) { assert(ok); response = data; });
    manager.process(module, 0);
    result = fs::path(script).replace_extension(".txt");
    std::ofstream(result) << "OK\nTOTAL|256\nSTATUS|ready\nEND";
    manager.process(module, GetTickCount64()+100);
    assert(!manager.idle() && response.empty());
    std::ofstream(result, std::ios::app) << "\n";
    manager.process(module, GetTickCount64()+200);
    assert(manager.idle() && response == "TOTAL|256\nSTATUS|ready");
    manager.enqueue("fifth()");
    manager.enqueue("sixth()");
    manager.process(module, 0);
    manager.process(module, GetTickCount64()+6000);
    assert(manager.idle() && !fs::exists(script) && calls == 4);
}
