#pragma once
#include <array>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <windows.h>
#include "CommandManager.h"
#include "Navigation.h"

namespace Fleet {
namespace fs=std::filesystem;
struct Modifier {
    const char *label, *group, *tag;
    int limit;
    bool scalar=false, reduction=false;
};
constexpr Modifier modifiers[]={
    {"Movement speed","VehicleUpgrade","ForwardSpeedUpgrade",400},
    {"Maximum health","AttackableUpgrade","MaxHitpointsUpgrade",900},
    {"Regeneration","AttackableUpgrade","SelfHealUpgrade",900},
    {"Attack damage","AttackerUpgrade","BaseDamageUpgrade",900},
    {"Cargo handling","TradeShipUpgrade","LoadingSpeedUpgrade",900},
    {"Attack range","AttackerUpgrade","AttackRangeUpgrade",200},
    {"Attack speed","AttackerUpgrade","AttackSpeedUpgrade",400,true},
    {"Upkeep reduction","VehicleUpgrade","MaintainanceUpgrade",100,false,true}
};
using Bonuses=std::array<int,IM_ARRAYSIZE(modifiers)>;
constexpr Bonuses defaults={50,50,50,50,100,0,0,0};
constexpr Bonuses merchant={100,50,50,0,300,0,0,50};
constexpr Bonuses combat={50,150,100,100,25,25,50,0};

inline fs::path settingsFile() {
    wchar_t path[MAX_PATH]={};
    auto len=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if (!len || len>=MAX_PATH) return {};
    return fs::path(path).parent_path().parent_path().parent_path() /
        L"Mods/UltimateModMenuShipUpgrades/data/config/export/main/asset/fleet.include.xml";
}

// Edit only the numeric fields within the known UMM buff. Preserve the unlock
// triggers, icon, targets, comments and unrelated user settings verbatim.
inline bool edit(std::string& xml,Bonuses& values,bool writing) {
    const std::string id="<GUID>9900200</GUID>";
    const auto start=xml.find(id);
    if (start==std::string::npos || xml.find(id,start+1)!=std::string::npos) return false;
    for (size_t i=0;i<values.size();++i) {
        const auto& m=modifiers[i];
        const auto end=xml.find("</Asset>",start);
        const std::string open="<"+std::string(m.group)+">", close="</"+std::string(m.group)+">";
        const auto group=xml.find(open,start);
        if (end==std::string::npos || group>=end) return false;
        const auto last=xml.find(close,group);
        if (last>=end) return false;
        const std::string tag="<"+std::string(m.tag)+">", finish="</"+std::string(m.tag)+">";
        const auto pos=xml.find(tag,group);
        if (writing && (values[i]<0 || values[i]>m.limit)) return false;
        const auto number=std::to_string(m.reduction ? -values[i] : values[i]);
        if (pos>=last) {
            if (i<5 || xml.find("<"+std::string(m.tag),group)<last) return false;
            if (!writing) values[i]=0;
            else if (values[i]) {
                auto content=m.scalar ? number : "<Value>"+number+"</Value><Percental>1</Percental>";
                xml.insert(last,"  "+tag+content+finish+"\n        ");
            }
            continue;
        }
        const auto stop=xml.find(finish,pos);
        if (stop>=last || xml.find(tag,pos+1)<last) return false;
        auto first=pos+tag.size(), limit=stop;
        if (!m.scalar) {
            auto v=xml.find("<Value>",first);
            if (v>=stop || xml.find("<Percental>1</Percental>",first)>=stop) return false;
            first=v+7;
            limit=xml.find("</Value>",first);
            if (limit>=stop) return false;
        }
        int current=0;
        auto parsed=std::from_chars(xml.data()+first,xml.data()+limit,current);
        if (parsed.ec!=std::errc{} || parsed.ptr!=xml.data()+limit) return false;
        if (m.reduction) {
            if (current < -m.limit || current>0) return false;
            current=-current;
        }
        if (current<0 || current>m.limit) return false;
        if (writing) xml.replace(first,limit-first,number);
        else values[i]=current;
    }
    return true;
}

inline std::string read(const fs::path& path) {
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if (!file || file.tellg()<=0 || file.tellg()>1024*1024) return {};
    std::string data(size_t(file.tellg()),'\0');
    file.seekg(0);
    if (!file.read(data.data(),data.size())) return {};
    return data;
}

struct Settings {
    fs::path file;
    std::string original,message;
    Bonuses saved=defaults, draft=defaults;
    bool scanned=false,valid=false,restart=false;
    void load(const fs::path& path) {
        file=path; scanned=true;
        original=read(path);
        Bonuses values{};
        valid=edit(original,values,false);
        if (valid) {
            draft=saved=values;
            message="Settings loaded from Ship Upgrades.";
        } else message="Fleet settings unavailable. Check the Ship Upgrades 0.2.1 folder and fleet.include.xml.";
    }
    bool previewBackup() {
        auto backup=read(file.wstring()+L".bak");
        Bonuses previous{};
        if (!valid || !edit(backup,previous,false)) {
            message="No compatible backup found.";
            return false;
        }
        draft=previous;
        message="Backup loaded into the sliders. Save to restore those values.";
        return true;
    }
    bool save() {
        if (!valid || original.empty() || read(file)!=original) {
            message="File changed or unavailable. Reload before saving.";
            return false;
        }
        std::string next=original;
        Bonuses check{};
        if (!edit(next,draft,true) || !edit(next,check,false) || check!=draft) {
            message="Unsupported settings. File unchanged.";
            return false;
        }
        if (next==original) { message="No changes to save."; return true; }
        auto temp=file.wstring()+L".umm-"+std::to_wstring(GetCurrentProcessId())+L".tmp";
        auto backup=file.wstring()+L".bak";
        std::ofstream out(fs::path(temp),std::ios::binary);
        out<<next;
        out.close();
        if (!out || read(temp)!=next || read(file)!=original ||
            !CopyFileW(file.c_str(),backup.c_str(),FALSE) || read(backup)!=original ||
            !MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            DeleteFileW(temp.c_str());
            message="Save failed. Check folder permissions. Original file retained.";
            return false;
        }
        original=next;
        saved=draft; restart=true;
        message="Saved. Previous settings are in fleet.include.xml.bak.";
        return true;
    }
};
inline Settings settings;

inline void panel(Navigation::State& nav,ImVec4 accent) {
    auto& s=settings;
    if (!s.scanned) s.load(settingsFile());
    nav.focus("Fleet bonuses");
    ImGui::TextColored(accent,"Fleet bonuses");
    ImGui::TextWrapped("Changes apply after a restart. Use Ships to activate the buff in your save. Only compatible ships receive each bonus.");
    if (ImGui::Button("Balanced")) s.draft=defaults;
    ImGui::SameLine();
    if (ImGui::Button("Merchant")) s.draft=merchant;
    ImGui::SameLine();
    if (ImGui::Button("Combat")) s.draft=combat;
    ImGui::SameLine();
    if (ImGui::Button("No bonuses")) s.draft={};
    ImGui::Spacing();
    if (ImGui::BeginTable("bonuses",3,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_Resizable)) {
        ImGui::TableSetupColumn("Stat",ImGuiTableColumnFlags_WidthStretch,1.1f);
        ImGui::TableSetupColumn("Bonus",ImGuiTableColumnFlags_WidthStretch,2.f);
        ImGui::TableSetupColumn("Saved",ImGuiTableColumnFlags_WidthFixed,ImGui::GetFontSize()*6);
        ImGui::TableHeadersRow();
        for (int i=0;i<IM_ARRAYSIZE(modifiers);++i) {
            auto& m=modifiers[i];
            ImGui::PushID(i);
            ImGui::TableNextColumn(); ImGui::TextWrapped("%s",m.label);
            ImGui::TableNextColumn(); ImGui::SetNextItemWidth(-1);
            ImGui::SliderInt("##stat",&s.draft[i],0,m.limit,m.reduction?"%d%% off":"+%d%%",ImGuiSliderFlags_AlwaysClamp);
            ImGui::TableNextColumn();
            if (!s.valid) ImGui::TextDisabled("-");
            else ImGui::TextColored(s.saved[i]!=s.draft[i]?accent:ImGui::GetStyleColorVec4(ImGuiCol_Text),
                m.reduction?"%d%% off":"%+d%%",s.saved[i]);
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::TextWrapped("Cargo handling affects loading and unloading. A 100%% speed bonus doubles the base speed.");
    ImGui::Spacing();
    ImGui::BeginDisabled(!s.valid || s.saved==s.draft);
    if (ImGui::Button("Save for next launch")) s.save();
    ImGui::SameLine();
    if (ImGui::Button("Revert edits")) s.draft=s.saved;
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Reload file")) s.load(settingsFile());
    if (ImGui::GetContentRegionAvail().x>600) ImGui::SameLine();
    ImGui::BeginDisabled(!s.valid);
    if (ImGui::Button("Preview backup")) s.previewBackup();
    ImGui::EndDisabled();
    ImGui::TextWrapped("%s",s.message.c_str());
    if (s.restart) ImGui::TextColored(accent,"Restart required");
    if (s.draft!=s.saved) ImGui::TextColored(accent,"Unsaved changes");
}

struct Loadout {
    std::array<int,3> tiers={1,1,1};
    int slot=0;
    std::string note;
    bool profile(const std::wstring& path,bool save) {
        if (path.empty()) return false;
        auto key=L"Set"+std::to_wstring(slot+1);
        if (save) {
            auto value=std::to_wstring(tiers[0])+L" "+std::to_wstring(tiers[1])+L" "+std::to_wstring(tiers[2]);
            return WritePrivateProfileStringW(L"ShipEquipment",key.c_str(),value.c_str(),path.c_str())!=0;
        }
        wchar_t value[64]={};
        GetPrivateProfileStringW(L"ShipEquipment",key.c_str(),L"",value,64,path.c_str());
        std::wistringstream stream(value);
        auto result=tiers;
        for (auto& n:result) if (!(stream>>n) || n<0 || n>4) return false;
        tiers=result;
        return true;
    }
    std::string ids() const {
        std::string ids;
        for (int i=0;i<3;++i) if (tiers[i]>=1 && tiers[i]<=4) {
            if (!ids.empty()) ids+=",";
            ids+=std::to_string(9900000+i*4+tiers[i]);
        }
        return ids;
    }
};
inline Loadout loadout;
inline void equipment(CommandManager& commands,const std::wstring& prefs) {
    auto& kit=loadout;
    ImGui::TextWrapped("Choose up to three items. Select a building on your island to request them in storage, then transfer them to a ship.");
    const char* names[]={"Movement speed","Maximum health","Regeneration"};
    const char* tiers[]={"None","+50%","+100%","+150%","+200%"};
    for (int i=0;i<3;++i) {
        ImGui::SetNextItemWidth(145);
        ImGui::Combo(names[i],&kit.tiers[i],tiers,5);
    }
    const char* slots[]={"Set 1","Set 2","Set 3"};
    ImGui::SetNextItemWidth(145);
    if (ImGui::Combo("##set",&kit.slot,slots,3)) kit.note.clear();
    ImGui::SameLine();
    if (ImGui::Button("Save set")) kit.note=kit.profile(prefs,true)?"Equipment set saved.":"Could not save set.";
    ImGui::SameLine();
    if (ImGui::Button("Load set")) kit.note=kit.profile(prefs,false)?"Equipment set loaded.":"Set empty or unavailable.";
    ImGui::BeginDisabled(!commands.idle() || kit.ids().empty());
    if (ImGui::Button("Send set to island storage")) {
        kit.note="Requesting equipment...";
        std::string cmd;
        for (int i=0;i<3;++i) if (kit.tiers[i]>=1 && kit.tiers[i]<=4)
            cmd+="ts.Area.Current.Economy.SetCheatItem("+std::to_string(9900000+i*4+kit.tiers[i])+")\n";
        commands.enqueue(cmd,[](bool ok,const std::string& result){
            loadout.note=ok ? "Equipment set sent to current island storage." : result;
        });
    }
    ImGui::EndDisabled();
    ImGui::TextWrapped("%s",kit.note.c_str());
}
}
