#pragma once
#include <algorithm>
#include <string>
#include <sstream>
#include <windows.h>
#include "../ImGui/imgui.h"

namespace Navigation {
struct Page { const char* name; const char* section; const char* icon; };
// Each pair of digits is a point on a 10x10 icon grid. Spaces lift the pen.
constexpr Page pages[] = {
    {"Dashboard","OVERVIEW","1141441411 6191946461 1646491916 6696996966"},
    {"Islands","ECONOMY","18263658487898 562423416233 1999"},
    {"Resources",nullptr,"13519397591713 135593 5559"},
    {"Production",nullptr,"181535315553735175788818 3343 6373"},
    {"Population",nullptr,"413223344553624141 1826476878"},
    {"Buildings",nullptr,"155195 24288884 48466868"},
    {"World",nullptr,"31517395795937151331 51353959 51757959 1595"},
    {"Ships","FLEET & WORLD","155395782815 24217474 5358 1999"},
    {"Fleet",nullptr,"11517191 15557595 19597999 3133 7476 3839"},
    {"Trade",nullptr,"1383 618365 8727 452749"},
    {"Diplomacy",nullptr,"14244663847457281814 445673"},
    {"Expeditions",nullptr,"512413285987846151 36734636"},
    {"Research",nullptr,"3161 4144162889756551 2666"},
    {"Cheats","UTILITY","6116463984566461"},
    {"Tools",nullptr,"117788 81711827 3374"},
    {"Commands",nullptr,"113517 4888"},
    {"Diagnostics",nullptr,"05153458718395"},
    {"About",nullptr,"5152 355558 3878"}
};
struct Link { const char* page; const char* title; const char* terms; };
constexpr Link links[] = {
    {"Resources","Resource Manager","goods storage cargo quantity favourites timber steel coins materials"},
    {"Production","Production Controls","factory goods cycle double speed output multiplier presets"},
    {"Production","Saved production profiles","load save slot"},
    {"Production","Factory Storage Capacity","input output minimum buffers"},
    {"Production","Production planner","bottleneck supply demand"},
    {"Production","Selected Building Pause","pause resume factory"},
    {"Population","Population Density & Workforce","residents capacity homes"},
    {"Population","Island Population Overview","refresh selected residence satisfaction happiness count"},
    {"Population","Workforce planner","shortages available required balance"},
    {"Buildings","Building Controls","coverage range marketplace police fire school hospital electricity education item radius"},
    {"World","Influence Management","points per residence"},
    {"Ships","Fleet buff","protection bonuses loading attack health damage"},
    {"Ships","Selected Ship Survival","heal invulnerability invincible"},
    {"Ships","Ship Equipment Items","upgrades cargo socket regeneration speed"},
    {"Ships","Fleet Controls","super speed"},
    {"Trade","Ship View","fleet list route monitor paused unassigned"},
    {"Diplomacy","Diplomacy","reputation opinion target opponent"},
    {"Expeditions","Expeditions","complete all finish overview selected ship count"},
    {"Research","Research","complete skip crafting"},
    {"Cheats","Common","ignore fertility electricity upgrade total trade war"},
    {"Cheats","Items","coins money add materials ship items"},
    {"Cheats","Discovery","reveal hide map"},
    {"Cheats","Completion","shipyard monument research"},
    {"Cheats","Weather","wind direction"},
    {"Cheats","Infection","illness disease fire burn riot freeze uninfect incidents"},
    {"Tools","MODDING TOOLS","file editor console scripts"},
    {"Commands","Commands","queue Lua replies history errors cancel"},
    {"Diagnostics","Diagnostics","game version renderer python mods loaded status tests"},
    {"About","About","preferences colours theme hotkey key opacity scale credits"},
    {"Islands","Warehouse stock","island storage goods capacity target fill shortages"},
    {"Islands","Stock presets","construction materials resident goods custom save load"},
    {"Islands","Minimum stock","automatic maintenance top up refill interval low goods"},
    {"Fleet","Fleet bonuses","ship movement speed health regeneration damage attack cargo loading unloading range upkeep maintenance combat merchant"},
    {"Ships","Equipment presets","sets upgrades storage loadout kit"},
    {"Production","Production speed","cycles faster"},
    {"Production","Factory efficiency","inputs workforce labour warehouse capacity"}
};

inline std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

inline bool matches(const Link& link, const std::string& query) {
    auto text = lower(std::string(link.page)+" "+link.title+" "+link.terms);
    std::istringstream words(lower(query));
    for (std::string word; words >> word;)
        if (text.find(word) == std::string::npos) return false;
    return true;
}

inline void drawIcon(const char* path, ImVec2 pos, float size, ImU32 color) {
    ImVec2 last;
    bool connected = false;
    while (*path) {
        if (*path==' ') { ++path; connected=false; continue; }
        const ImVec2 point(pos.x+(path[0]-'0')*size/10, pos.y+(path[1]-'0')*size/10);
        if (connected) ImGui::GetWindowDrawList()->AddLine(last, point, color, 1.6f);
        last=point;
        connected=true;
        path+=2;
    }
}

struct State {
    std::string page = "Dashboard", target;
    std::wstring file;
    char query[80] = {};
    bool pinned[IM_ARRAYSIZE(links)] = {};
    bool initialized = false, failed = false, changed = false;
    ULONGLONG noticeUntil=0;
    const char* notice="";

    static std::wstring wide(const std::string& name) { return {name.begin(),name.end()}; }
    void init(const std::wstring& path) {
        if (initialized || path.empty()) return;
        file=path;
        wchar_t saved[64]={};
        GetPrivateProfileStringW(L"Navigation", L"Page", L"Dashboard", saved, 64, file.c_str());
        for (auto& p : pages) if (wide(p.name)==saved) page=p.name;
        for (int i=0; i<IM_ARRAYSIZE(links); ++i)
            pinned[i]=GetPrivateProfileIntW(L"Pins",wide(links[i].title).c_str(),0,file.c_str())==1;
        initialized=true;
    }
    void go(const char* next, const char* heading="") {
        page=next;
        target=heading;
        changed=true;
        query[0]=0;
        failed=file.empty() || !WritePrivateProfileStringW(L"Navigation",L"Page",wide(page).c_str(),file.c_str());
    }
    void pin(int i) {
        pinned[i]=!pinned[i];
        noticeUntil=GetTickCount64()+2000;
        notice=pinned[i]?"Shortcut added to dashboard":"Shortcut removed";
        failed=file.empty() || !WritePrivateProfileStringW(L"Pins",wide(links[i].title).c_str(),
            pinned[i]?L"1":L"0",file.c_str());
    }
    void focus(const char* heading, bool expand=false) {
        if (target!=heading) return;
        ImGui::SetScrollFromPosY(ImGui::GetCursorPosY(),0.08f);
        if (expand) ImGui::SetNextItemOpen(true, ImGuiCond_Always);
        target.clear();
    }
    void shortcuts(bool searching, bool popup) {
        int count=0;
        for (int i=0; i<IM_ARRAYSIZE(links); ++i) {
            const auto& item=links[i];
            if (searching ? !matches(item,query) : !pinned[i]) continue;
            ++count;
            ImGui::PushID(i);
            if (ImGui::SmallButton(pinned[i] ? "-" : "+")) pin(i);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", pinned[i]?"Remove shortcut":"Pin to dashboard");
            ImGui::SameLine();
            const float width=ImGui::GetContentRegionAvail().x;
            const auto origin=ImGui::GetCursorScreenPos();
            const auto height=ImGui::CalcTextSize(item.title,nullptr,false,width).y;
            if (ImGui::Selectable("##shortcut",false,ImGuiSelectableFlags_DontClosePopups,ImVec2(width,height))) {
                go(item.page,item.title);
                if (popup) ImGui::CloseCurrentPopup();
                ImGui::PopID();
                break;
            }
            ImGui::GetWindowDrawList()->AddText(nullptr,0,origin,ImGui::GetColorU32(ImGuiCol_Text),item.title,nullptr,width);
            if (searching) ImGui::TextDisabled("    %s",item.page);
            ImGui::PopID();
        }
        if (!count) ImGui::TextWrapped("%s",searching ? "No matching controls." :
            "Search for a control and press + to pin it here.");
    }
    void list(ImVec4 accent, bool popup) {
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##find","Search controls",query,sizeof query);
        if (query[0]) {
            if (ImGui::SmallButton("Clear search")) query[0]=0;
            else { shortcuts(true,popup); return; }
        }
        for (const auto& p : pages) {
            if (p.section) {
                ImGui::Spacing();
                ImGui::TextDisabled("%s",p.section);
            }
            bool active=page==p.name;
            float font=ImGui::GetFontSize();
            ImVec2 pos=ImGui::GetCursorScreenPos();
            ImGui::PushID(p.name);
            if (ImGui::Selectable("##nav",active,0,ImVec2(0,font+12))) {
                go(p.name);
                if (popup) ImGui::CloseCurrentPopup();
            }
            auto color=ImGui::GetColorU32(active ? ImVec4(1,1,1,1) : accent);
            drawIcon(p.icon,ImVec2(pos.x+4,pos.y+5),font+2,color);
            ImGui::GetWindowDrawList()->AddText(ImVec2(pos.x+font+15,pos.y+6),
                ImGui::GetColorU32(ImGuiCol_Text),p.name);
            ImGui::PopID();
        }
    }
};
}
