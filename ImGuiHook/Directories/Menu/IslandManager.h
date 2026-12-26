#pragma once
#include <array>
#include <cstring>
#include <sstream>
#include "CommandManager.h"
#include "Navigation.h"

// The catalogue is shared with Resources. Coins have no warehouse capacity.
namespace Islands {
constexpr int count=IM_ARRAYSIZE(resourceOptions);
struct Stock {
    int amount=-1, capacity=-1;
    bool valid() const { return amount>=0 && capacity>0; }
    int missing(int minimum) const {
        return valid() ? (std::max)(0,(std::min)(minimum,capacity)-amount) : 0;
    }
};
struct Snapshot {
    std::string key,name;
    std::array<Stock,count> goods{};
    int added=0,failed=0,unconfirmed=0;
};
using Selection=std::array<bool,count>;
inline int indexOf(const std::string& guid) {
    for (int i=0;i<count;++i)
        if (!resourceOptions[i].islandStorageOnly && guid==resourceOptions[i].guid) return i;
    return -1;
}
inline bool parse(const std::string& reply, Snapshot& out) {
    std::istringstream in(reply);
    Snapshot fresh;
    std::string line;
    if (!std::getline(in,line) || line.rfind("ISLAND|",0)!=0) return false;
    auto split=line.find('|',7);
    if (split==std::string::npos) return false;
    fresh.key=line.substr(7,split-7);
    if (fresh.key.empty() || fresh.key.find_first_not_of("0123456789:")!=std::string::npos) return false;
    fresh.name=line.substr(split+1);
    Selection seen{};
    while (std::getline(in,line)) {
        std::istringstream row(line);
        std::string id;
        row>>id;
        if (id=="SUMMARY") {
            if (!(row>>fresh.added>>fresh.failed>>fresh.unconfirmed)) return false;
            for (int i=0; i<count; ++i)
                if (!resourceOptions[i].islandStorageOnly && !seen[i]) return false;
            out=std::move(fresh);
            return true;
        }
        int i=indexOf(id);
        if (i<0 || seen[i] || !(row>>fresh.goods[i].amount>>fresh.goods[i].capacity)) return false;
        seen[i]=true;
    }
    return false;
}

inline Selection preset(bool construction) {
    Selection picks{};
    const char* ids=construction ? "1010196 1010205 1010218 1010207 1010202" :
        "1010200 1010237 1010216 1010213 1010203 1010214 1010217 1010206 1010247 1010257 120032 1010240 120041 120043";
    std::istringstream list(ids);
    for (std::string id;list>>id;) {
        int i=indexOf(id);
        if (i>=0) picks[i]=true;
    }
    return picks;
}

inline std::string script(int source,const std::string& key,const Selection& chosen,int target) {
    const bool write=!key.empty();
    if (key.find_first_not_of("0123456789:")!=std::string::npos) return "error('Invalid island identifier')";
    std::ostringstream code;
    code<<"local selected="<<(source?"true":"false")<<"\nlocal expected='"<<key<<"'\nlocal target="<<target<<"\nlocal goods={";
    for (int i=0;i<count;++i)
        if (!resourceOptions[i].islandStorageOnly)
            code<<"{"<<resourceOptions[i].guid<<","<<(write && chosen[i]?"true":"false")<<"},";
    code<<"}\n";
    code<<R"lua(
local function area()
    if selected then return ts.Area.CurrentSelectedArea end
    return ts.Area.Current
end
local function number(fn)
    local ok,v=pcall(fn)
    if ok and tonumber(v) then return math.floor(tonumber(v)) end
    return -1
end
local function identity()
    assert(area().IsOwnedByCurrentParticipant==true,'Choose an island you own')
    local region=number(function() return session.getSessionGUID() end)
    local id=number(function() return area().ID end)
    if region<=0 or id<0 then return '' end
    return tostring(region)..':'..tostring(id)
end
local key=identity()
assert(expected=='' or expected==key,'Island changed. Refresh before refilling.')
local ok,name=pcall(function() return area().CityName end)
name=(ok and name and tostring(name) or 'Island'):gsub('[|\r\n]',' ')
local rows={'ISLAND|'..(key~='' and key or '0:0')..'|'..name}
local added,failed,unconfirmed=0,0,0
for _,entry in ipairs(goods) do
    local id=entry[1]
    local amount=number(function() return area().Economy.GetStorageAmount(id) end)
    local cap=number(function() return area().Economy.GetStorageCapacity(id) end)
    if entry[2] then
        if amount<0 or cap<=0 then failed=failed+1
        else
            local goal=target==0 and cap or math.min(target,cap)
            local delta=goal-amount
            if delta>0 then
                assert(key~='' and identity()==expected,'Island changed during refill')
                local sent=pcall(function() area().Economy.AddAmount(id,delta) end)
                local after=number(function() return area().Economy.GetStorageAmount(id) end)
                if not sent then failed=failed+1
                elseif after<goal then unconfirmed=unconfirmed+1
                else added=added+1 end
                amount=after
            end
        end
    end
    rows[#rows+1]=id..' '..amount..' '..cap
end
assert(key==identity(),'Island changed. Refresh again.')
rows[#rows+1]='SUMMARY '..added..' '..failed..' '..unconfirmed
return table.concat(rows,'\n')
)lua";
    return code.str();
}

struct Manager {
    Snapshot stock;
    Selection picks=preset(true), pending{};
    int source=0, slot=0, minimum=50, interval=30, goal=0;
    bool busy=false, maintain=false, shortages=false, selectedOnly=false, startAuto=false;
    int frame=-1;
    ULONGLONG next=0, refreshed=0;
    std::string status="Choose a target and refresh to see warehouse stock.", profileStatus;
    ImGuiTextFilter filter;
    bool identified() const { return !stock.key.empty() && stock.key!="0:0"; }
    void complete(bool ok,const std::string& data,bool write) {
        busy=false;
        Snapshot result;
        if (!ok || !parse(data,result) || (write && stock.key!=result.key)) {
            maintain=false;
            stock={};
            status=ok?"Incomplete reply. Refresh the island.":data;
            return;
        }
        stock=std::move(result);
        refreshed=GetTickCount64();
        next=refreshed+interval*1000ULL;
        if (!identified()) status="Read only. The game did not return an island ID.";
        else if (!write) status="Snapshot received. A dash means the game did not report storage.";
        else {
            status="Refills confirmed: "+std::to_string(stock.added)+"   Skipped: "+std::to_string(stock.failed)
                +"   Unconfirmed: "+std::to_string(stock.unconfirmed);
            if (stock.failed || stock.unconfirmed) {
                maintain=false;
                status+=". Refresh before retrying.";
            }
        }
    }
    void request(CommandManager& commands,bool write);
    void profile(const std::wstring& file,bool save) {
        auto key=L"Stock"+std::to_wstring(slot+1);
        if (file.empty()) { profileStatus="Settings path unavailable."; return; }
        if (save) {
            std::wstring text=std::to_wstring(minimum);
            for (int i=0;i<count;++i) if (picks[i]) {
                const auto id=resourceOptions[i].guid;
                text+=L" "+std::wstring(id,id+strlen(id));
            }
            profileStatus=WritePrivateProfileStringW(L"Islands",key.c_str(),text.c_str(),file.c_str()) ?
                "Saved selection and minimum.":"Could not save preset.";
        } else {
            wchar_t text[2048]={};
            GetPrivateProfileStringW(L"Islands",key.c_str(),L"",text,2048,file.c_str());
            std::wistringstream row(text);
            int value;
            if (!(row>>value) || value<1 || value>100000) { profileStatus="Empty or invalid preset."; return; }
            Selection loaded{};
            for (std::wstring id;row>>id;) {
                if (id.find_first_not_of(L"0123456789")!=std::wstring::npos) continue;
                int index=indexOf(std::to_string(_wtoi(id.c_str())));
                if (index>=0) loaded[index]=true;
            }
            picks=loaded;
            minimum=value;
            profileStatus="Preset loaded.";
        }
    }
    void panel(CommandManager& commands,Navigation::State& nav,const std::wstring& file,ImVec4 accent);
};
inline Manager manager;
inline void Manager::request(CommandManager& commands,bool write) {
    if (busy || !commands.idle() || (write && !identified())) return;
    busy=true;
    status=write?"Checking for shortages...":"Reading island storage...";
    commands.enqueue(script(source,write?stock.key:"",pending,goal),write ?
        +[](bool ok,const std::string& reply){ manager.complete(ok,reply,true); } :
        +[](bool ok,const std::string& reply){ manager.complete(ok,reply,false); });
}
}

namespace Islands {
inline void Manager::panel(CommandManager& commands,Navigation::State& nav,const std::wstring& file,ImVec4 accent) {
    const int nowFrame=ImGui::GetFrameCount();
    if (maintain && frame+1!=nowFrame) {
        maintain=false;
        status="Maintenance stopped when the panel was hidden.";
    }
    frame=nowFrame;
    auto now=GetTickCount64();
    bool confirm=false;
    const char* sources[]={"Current island","Selected building's island"};
    nav.focus("Warehouse stock");
    ImGui::BeginDisabled(maintain || busy || !commands.idle());
    ImGui::SetNextItemWidth((std::min)(260.f,ImGui::GetContentRegionAvail().x));
    if (ImGui::Combo("##island", &source,sources,2)) {
        stock={}; status="Refresh to read the new target.";
    }
    if (ImGui::GetContentRegionAvail().x>420) ImGui::SameLine();
    if (ImGui::Button("Refresh stock")) request(commands,false);
    ImGui::EndDisabled();
    if (!stock.key.empty()) {
        ImGui::TextColored(accent,"%s",stock.name.c_str());
        ImGui::SameLine();
        ImGui::TextDisabled("Last read %llu s ago",(now-refreshed)/1000);
    }
    ImGui::TextWrapped("%s",status.c_str());
    ImGui::Separator();
    nav.focus("Stock presets");
    ImGui::BeginDisabled(maintain || busy);
    if (ImGui::Button("Construction")) picks=preset(true);
    ImGui::SameLine();
    if (ImGui::Button("Resident goods")) picks=preset(false);
    ImGui::SameLine();
    if (ImGui::Button("Clear picks")) picks={};
    if (ImGui::CollapsingHeader("Custom presets")) {
        const char* slots[]={"Preset 1","Preset 2","Preset 3"};
        ImGui::SetNextItemWidth(125);
        if (ImGui::Combo("##presets",&slot,slots,3)) profileStatus.clear();
        ImGui::SameLine();
        if (ImGui::Button("Save")) profile(file,true);
        ImGui::SameLine();
        if (ImGui::Button("Load")) profile(file,false);
        ImGui::TextWrapped("%s",profileStatus.c_str());
    }
    nav.focus("Minimum stock");
    ImGui::SetNextItemWidth(145);
    ImGui::InputInt("Minimum per good",&minimum,1,10);
    minimum=std::clamp(minimum,1,100000);
    ImGui::SetNextItemWidth(145);
    ImGui::SliderInt("Check interval",&interval,10,120,"%d seconds",ImGuiSliderFlags_AlwaysClamp);
    ImGui::EndDisabled();
    int selected=0,low=0,ready=0;
    for (int i=0;i<count;++i) {
        if (picks[i]) {
            ++selected;
            if (stock.goods[i].valid()) ++ready;
        }
        if (stock.goods[i].missing(minimum)) ++low;
    }
    ImGui::Text("%d selected    %d readable    %d low across warehouse",selected,ready,low);
    if (maintain) {
        ImGui::TextColored(accent,"Maintaining %d goods at %d units or capacity",int(std::count(pending.begin(),pending.end(),true)),goal);
        if (ImGui::Button("Stop maintenance")) { maintain=false; status="Maintenance stopped."; }
        if (maintain && now>=next && commands.idle()) request(commands,true);
    } else {
        ImGui::BeginDisabled(!identified() || !ready || !commands.idle() || busy);
        auto action=[&](const char* label,int amount,bool automatic) {
            if (ImGui::Button(label)) {
                pending=picks; goal=amount; startAuto=automatic; confirm=true;
            }
        };
        action("Fill selected",0,false);
        ImGui::SameLine();
        action("Top up once",minimum,false);
        ImGui::SameLine();
        action("Maintain minimum",minimum,true);
        ImGui::EndDisabled();
    }
    ImGui::Separator();
    filter.Draw("##findGood",175);
    if (!filter.IsActive() && !ImGui::IsItemActive()) {
        const auto pos=ImGui::GetItemRectMin();
        ImGui::GetWindowDrawList()->AddText(ImVec2(pos.x+8,pos.y+5),ImGui::GetColorU32(ImGuiCol_TextDisabled),"Find goods");
    }
    ImGui::SameLine();
    ImGui::Checkbox("Low only",&shortages);
    ImGui::SameLine();
    ImGui::Checkbox("Selected only",&selectedOnly);
    const float tableHeight=(std::max)(ImGui::GetTextLineHeight()*8,ImGui::GetContentRegionAvail().y-4);
    const float extra=(std::max)(0.f, ImGui::GetContentRegionAvail().x-ImGui::GetFontSize()*38-80);
    if (ImGui::BeginTable("inventory",5,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH|
        ImGuiTableFlags_ScrollY|ImGuiTableFlags_ScrollX|ImGuiTableFlags_Resizable,ImVec2(0,tableHeight))) {
        const auto unit=ImGui::GetFontSize();
        ImGui::TableSetupScrollFreeze(0,1);
        ImGui::TableSetupColumn("Pick",ImGuiTableColumnFlags_WidthFixed,unit*3);
        ImGui::TableSetupColumn("Good",ImGuiTableColumnFlags_WidthFixed,unit*12+extra*.30f);
        ImGui::TableSetupColumn("Stock / limit",ImGuiTableColumnFlags_WidthFixed,unit*11+extra*.55f);
        ImGui::TableSetupColumn("Shortfall",ImGuiTableColumnFlags_WidthFixed,unit*7+extra*.15f);
        ImGui::TableSetupColumn("Action",ImGuiTableColumnFlags_WidthFixed,unit*5);
        ImGui::TableHeadersRow();
        int matches=0;
        for (int i=0;i<count;++i) {
            const auto& item=resourceOptions[i];
            const auto& row=stock.goods[i];
            int shortage=row.missing(minimum);
            if (item.islandStorageOnly || !filter.PassFilter(item.name) ||
                (shortages && !shortage) || (selectedOnly && !picks[i])) continue;
            ++matches;
            ImGui::PushID(i);
            ImGui::TableNextColumn();
            ImGui::BeginDisabled(maintain || busy);
            ImGui::Checkbox("##pick",&picks[i]);
            ImGui::EndDisabled();
            ImGui::TableNextColumn(); ImGui::TextUnformatted(item.name);
            ImGui::TableNextColumn();
            if (row.valid()) {
                auto label=std::to_string(row.amount)+" / "+std::to_string(row.capacity);
                ImGui::PushStyleColor(ImGuiCol_PlotHistogram,shortage ? ImVec4(.65f,.27f,.18f,1) : ImVec4(.13f,.42f,.36f,1));
                ImGui::ProgressBar(float(row.amount)/row.capacity,ImVec2(-1,unit+7),label.c_str());
                ImGui::PopStyleColor();
            } else ImGui::TextDisabled("-");
            ImGui::TableNextColumn();
            if (!row.valid()) ImGui::TextDisabled("-");
            else if (shortage) ImGui::TextColored(ImVec4(1,.59f,.33f,1),"%d",shortage);
            else ImGui::TextColored(ImVec4(.48f,.86f,.65f,1),"OK");
            ImGui::TableNextColumn();
            ImGui::BeginDisabled(maintain || busy || !commands.idle() || !identified() || !row.valid() || row.amount>=row.capacity);
            if (ImGui::SmallButton("Fill")) {
                pending={}; pending[i]=true; goal=0; startAuto=false; confirm=true;
            }
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        if (!matches) { ImGui::TableNextColumn(); ImGui::TableNextColumn(); ImGui::TextDisabled("No matches"); }
        ImGui::EndTable();
    }
    if (confirm) ImGui::OpenPopup("Confirm refill");
    if (ImGui::BeginPopupModal("Confirm refill",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextColored(accent,"%s",stock.name.c_str());
        if (goal) ImGui::Text("Top up to %d units per good, capped at capacity.",goal);
        else ImGui::TextUnformatted("Fill to reported capacity.");
        if (startAuto) ImGui::Text("Repeat every %d seconds while Islands is open.",interval);
        ImGui::TextDisabled("All picks count, including hidden rows. Amounts are checked again.");
        ImGui::BeginChild("##preview",ImVec2(440,185),true);
        for (int i=0;i<count;++i) if (pending[i]) {
            auto row=stock.goods[i];
            ImGui::TextUnformatted(resourceOptions[i].name);
            ImGui::SameLine(235);
            if (row.valid()) ImGui::Text("+%d",row.missing(goal?goal:row.capacity));
            else ImGui::TextDisabled("Unavailable");
        }
        ImGui::EndChild();
        ImGui::BeginDisabled(!commands.idle() || busy);
        if (ImGui::Button(startAuto?"Start maintenance":"Confirm")) {
            for (int i=0;i<count;++i) pending[i]=pending[i] && stock.goods[i].valid();
            maintain=startAuto;
            request(commands,true);
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}
}
