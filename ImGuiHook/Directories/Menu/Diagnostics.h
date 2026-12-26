#pragma once
#include <shlobj.h>
#include <winver.h>
#include <filesystem>
#include <fstream>
#include <vector>
#include <sstream>
#include "CommandManager.h"
#pragma comment(lib, "version.lib")
#pragma comment(lib, "shell32.lib")

namespace Diagnostics {
namespace fs = std::filesystem;
struct Mod {
    const char* label;
    const char* id;
    std::string loadedVersion;
    bool files = false;
};

inline std::string versionOf(const fs::path& exe) {
    DWORD ignored=0;
    DWORD size=GetFileVersionInfoSizeW(exe.c_str(), &ignored);
    if (!size) return "Unavailable";
    std::vector<BYTE> buffer(size);
    VS_FIXEDFILEINFO* info=nullptr;
    UINT len=0;
    if (!GetFileVersionInfoW(exe.c_str(),0,size,buffer.data()) ||
        !VerQueryValueW(buffer.data(),L"\\",reinterpret_cast<void**>(&info),&len) ||
        len<sizeof(*info)) return "Unavailable";
    return std::to_string(HIWORD(info->dwFileVersionMS))+"."+std::to_string(LOWORD(info->dwFileVersionMS))+
        "."+std::to_string(HIWORD(info->dwFileVersionLS))+"."+std::to_string(LOWORD(info->dwFileVersionLS));
}

struct Report {
    Mod mods[4] = {{"Production","UltimateModMenuProduction"}, {"Ships","UltimateModMenuShipUpgrades"},
                   {"Buildings","UltimateModMenuBuildingRange"}, {"Influence","UltimateModMenuInfluence"}};
    std::string version;
    bool scanned=false, logRead=false, python=false, fleetFile=false;
    void parse(std::istream& input) {
        for (auto& mod:mods) mod.loadedVersion.clear();
        std::string line;
        while (std::getline(input,line)) {
            if (line.find("[info] Load mods")!=std::string::npos)
                for (auto& mod:mods) mod.loadedVersion.clear();
            if (line.find("[info] Load [")==std::string::npos) continue;
            for (auto& mod : mods) {
                auto end=line.find(std::string(", ")+mod.id+")");
                if (end==std::string::npos) continue;
                auto start=line.rfind('(',end);
                if (start!=std::string::npos) mod.loadedVersion=line.substr(start+1,end-start-1);
            }
        }
    }
    // Some Steam installations have no Windows version resource.
    static std::string logVersion(const fs::path& folder) {
        std::error_code ec;
        fs::path latest;
        auto newest=(fs::file_time_type::min)();
        for (fs::directory_iterator it(folder,ec), end; !ec && it!=end; it.increment(ec)) {
            auto path=it->path();
            if (path.filename().wstring().rfind(L"Anno1800_LOGFILE_",0)!=0 || path.extension()!=L".log") continue;
            auto time=it->last_write_time(ec);
            if (!ec && time>newest) { latest=path; newest=time; }
        }
        std::ifstream log(latest);
        std::string line;
        for (int n=0; n<200 && std::getline(log,line); ++n) {
            if (line.find("BuildString:")==std::string::npos) continue;
            auto pos=line.rfind(" v");
            if (pos==std::string::npos) continue;
            auto last=line.find_first_not_of("0123456789.",pos+2);
            auto result=line.substr(pos+2,last-(pos+2));
            if (!result.empty()) return result+" (log)";
        }
        return "Unavailable";
    }
    void refresh() {
        wchar_t exe[MAX_PATH]={}, docs[MAX_PATH]={};
        const auto len=GetModuleFileNameW(nullptr,exe,MAX_PATH);
        if (!len || len>=MAX_PATH) return;
        version=versionOf(exe);
        auto folder=fs::path(exe).parent_path().parent_path().parent_path() / "Mods";
        std::error_code ec;
        for (auto& mod:mods) {
            auto base=folder/mod.id;
            mod.files=fs::is_regular_file(base/"modinfo.json",ec) &&
                fs::is_regular_file(base/"data/config/export/main/asset/assets.xml",ec);
        }
        fleetFile=fs::is_regular_file(folder/mods[1].id/"data/config/export/main/asset/fleet.include.xml",ec);
        std::ifstream log;
        if (SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_PERSONAL,nullptr,SHGFP_TYPE_CURRENT,docs))) {
            auto logs=fs::path(docs)/"Anno 1800/log";
            log.open(logs/"mod-loader.log");
            if (version=="Unavailable") version=logVersion(logs);
        }
        logRead=log.is_open();
        parse(log);
        auto module=GetModuleHandleW(L"python35.dll");
        auto ready=module ? reinterpret_cast<int(__cdecl*)()>(GetProcAddress(module,"Py_IsInitialized")) : nullptr;
        python=ready && ready() && GetProcAddress(module,"PyGILState_Ensure") &&
               GetProcAddress(module,"PyGILState_Release") && GetProcAddress(module,"PyRun_SimpleStringFlags");
        scanned=true;
    }
};
struct Probe {
    const char* name;
    const char* script;
    std::string result="Not tested";
    bool failed=false;
};
inline Probe probes[] = {
    {"Island population","return tostring(ts.Area.Current.Economy.PopulationCount)"},
    {"Selected home","return tostring(ts.Selection.Object.Residence.ResidentCount)"},
    {"Region ships","local n=0; for _ in pairs(session.getObjectGroupByProperty(360)) do n=n+1 end; return tostring(n)"},
    {"Trade vehicles","local n=0; for _ in pairs(session.getObjectGroupByProperty(364)) do n=n+1 end; return tostring(n)"},
    {"Fleet trigger flag","return tostring(ts.Unlock.GetIsUnlocked(9900213))"},
    {"Expeditions","return tostring(ts.Expedition.ExpeditionCount)"}
};
inline int running=-1;
inline void check(CommandManager& commands,int index) {
    running=index;
    probes[index].result="Waiting...";
    probes[index].failed=false;
    commands.enqueue(probes[index].script, [](bool ok,const std::string& reply) {
        auto& p=probes[running];
        p.failed=!ok || reply.empty() || reply=="nil";
        p.result=reply.empty() || reply=="nil" ? "No value" : reply;
        running=-1;
    });
}

inline void panel(CommandManager& commands, const char* version, const char* renderer, ImVec4 accent) {
    static Report report;
    if (!report.scanned) report.refresh();
    const ImVec4 green(.47f,.86f,.62f,1), red(1,.52f,.43f,1), amber(1,.75f,.36f,1);
    ImGui::TextColored(accent,"Runtime");
    ImGui::Text("Menu %s    |    %s    |    Game %s",version,renderer,report.version.c_str());
    ImGui::TextColored(report.python?green:red,"%s",report.python?"Python ready":"Python unavailable");
    ImGui::SameLine();
    if (ImGui::Button("Refresh checks")) report.refresh();
    ImGui::Spacing();
    ImGui::TextColored(accent,"Content mods");
    ImGui::TextWrapped("File checks cover the game Mods folder. Versions come from the latest loader log.");
    if (ImGui::BeginTable("mods",3,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH)) {
        for (auto label:{"Mod","Files","Loader"}) ImGui::TableSetupColumn(label);
        ImGui::TableHeadersRow();
        for (const auto& m:report.mods) {
            ImGui::TableNextColumn(); ImGui::TextUnformatted(m.label);
            ImGui::TableNextColumn(); ImGui::TextColored(m.files?green:red,"%s",m.files?"Found":"Missing");
            ImGui::TableNextColumn();
            ImGui::TextColored(m.loadedVersion.empty()?amber:green,"%s",
                m.loadedVersion.empty()?(report.logRead?"Not listed":"No log"):m.loadedVersion.c_str());
        }
        ImGui::EndTable();
    }
    if (!report.fleetFile || report.mods[1].loadedVersion!="0.2.1")
        ImGui::TextColored(amber,"Check Ship Upgrades 0.2.1 and fleet.include.xml");
    ImGui::Spacing();
    ImGui::TextColored(accent,"Game interfaces");
    ImGui::TextWrapped("Test one read at a time in a loaded save. Select a residence for the home check. A zero is the game's reply and may be incomplete.");
    if (ImGui::BeginTable("probes",3,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH)) {
        ImGui::TableSetupColumn("Query");
        ImGui::TableSetupColumn("Last reply");
        ImGui::TableSetupColumn("Action",ImGuiTableColumnFlags_WidthFixed,ImGui::GetFontSize()*6);
        ImGui::TableHeadersRow();
        for (int i=0;i<IM_ARRAYSIZE(probes);++i) {
            auto& p=probes[i];
            ImGui::TableNextColumn(); ImGui::TextUnformatted(p.name);
            ImGui::TableNextColumn();
            ImGui::PushStyleColor(ImGuiCol_Text,p.failed?red:(p.result=="Not tested"?ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled):accent));
            ImGui::TextWrapped("%s",p.result.c_str());
            ImGui::PopStyleColor();
            ImGui::TableNextColumn();
            ImGui::PushID(i);
            ImGui::BeginDisabled(running>=0 || !commands.idle());
            if (ImGui::Button("Test",ImVec2(-1,0))) check(commands,i);
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::Separator();
    ImGui::Text("Command history    %d errors    %d timeouts",commands.failures(),commands.timeouts());
    static ULONGLONG copiedUntil=0;
    if (ImGui::Button("Copy diagnostic report")) {
        std::ostringstream out;
        out<<"Menu "<<version<<" / "<<renderer<<" / Game "<<report.version<<"\nPython ready "<<report.python
           <<"\nLoader log readable "<<report.logRead<<"\nFleet include "<<report.fleetFile<<"\n";
        for (auto& m:report.mods) out<<m.label<<" files "<<m.files<<" loader "<<m.loadedVersion<<"\n";
        out<<"Errors "<<commands.failures()<<" timeouts "<<commands.timeouts()<<"\n";
        for (auto& p:probes) out<<p.name<<"   "<<p.result<<"\n";
        ImGui::SetClipboardText(out.str().c_str());
        copiedUntil=GetTickCount64()+2500;
    }
    if (GetTickCount64()<copiedUntil) { ImGui::SameLine(); ImGui::TextColored(green,"Copied"); }
}
}
