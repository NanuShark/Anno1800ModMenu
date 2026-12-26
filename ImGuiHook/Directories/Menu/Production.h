#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "Planning.h"

namespace Production {
struct Options {
    int speed=1;
    int inputCut=0;
    int labourCut=0;
    int warehouse=0;
    bool valid() const {
        return speed>=1 && speed<=5 && inputCut>=0 && inputCut<=75 && inputCut%25==0 &&
               labourCut>=0 && labourCut<=75 && labourCut%25==0 && warehouse>=0 && warehouse<=2000;
    }
    bool operator!=(const Options& o) const {
        return speed!=o.speed || inputCut!=o.inputCut || labourCut!=o.labourCut || warehouse!=o.warehouse;
    }
    std::wstring encode() const {
        return std::to_wstring(speed)+L" "+std::to_wstring(inputCut)+L" "+
               std::to_wstring(labourCut)+L" "+std::to_wstring(warehouse);
    }
};
inline bool parseProfile(const std::wstring& text,int& goods,int& input,int& output,Options& options) {
    std::wistringstream row(text);
    int amount=0,storageIn=0,storageOut=0;
    Options loaded;
    if (text.rfind(L"v2 ",0)==0) {
        row.ignore(3);
        if (!(row>>amount>>storageIn>>storageOut>>loaded.speed>>loaded.inputCut>>loaded.labourCut>>loaded.warehouse)) return false;
    } else {
        int boost=0;
        if (!(row>>amount>>boost>>storageIn>>storageOut) || boost<0 || boost>1) return false;
        loaded.speed=1+boost;
    }
    row>>std::ws;
    if (!row.eof() || !loaded.valid() || amount<1 || amount>20 ||
        storageIn<0 || storageIn>500 || storageOut<0 || storageOut>1000) return false;
    goods=amount; input=storageIn; output=storageOut; options=loaded;
    return true;
}

inline bool decode(const std::string& xml,Options& result) {
    Options config;
    const std::string marker="<!-- UMMProduction ";
    auto pos=xml.find(marker);
    if (pos!=std::string::npos) {
        std::istringstream row(xml.substr(pos+marker.size()));
        std::string end;
        if (!(row>>config.speed>>config.inputCut>>config.labourCut>>config.warehouse>>end) ||
            end!="-->" || !config.valid()) return false;
    } else if (xml.find("production_speed_boost.include.xml")!=std::string::npos) config.speed=2;
    else if (xml.find("<ModOp ")!=std::string::npos || xml.find("<Include ")!=std::string::npos) return false;
    if (xml.find("<ModOps")==std::string::npos) return false;
    result=config;
    return true;
}

inline bool cycles(std::istream& file,int speed,std::wostringstream& xml) {
    std::string line;
    std::set<int> ids;
    while (std::getline(file,line)) {
        if (line.find("<ModOp ")==std::string::npos) continue;
        auto value=[&](const std::string& tag,const std::string& terminator) {
            auto start=line.find(tag);
            if (start==std::string::npos) return -1;
            start+=tag.size();
            auto end=line.find(terminator,start);
            if (end==std::string::npos) return -1;
            int result=0;
            auto parsed=std::from_chars(line.data()+start,line.data()+end,result);
            return parsed.ec==std::errc{} && parsed.ptr==line.data()+end ? result : -1;
        };
        const int id=value("GUID=\"","\""), half=value("<CycleTime>","</CycleTime>");
        if (id<=0 || !ids.insert(id).second || half<1 || half>86400) return false;
        xml<<L"  <ModOp Type=\"merge\" Path=\"/Values/FactoryBase\" GUID=\""<<id
           <<L"\"><FactoryBase><CycleTime>"<<Planning::cycleSeconds(half*2,speed)
           <<L"</CycleTime></FactoryBase></ModOp>\n";
    }
    return !file.bad() && ids.size()==91;
}

// Emit exact matches in ascending order. A reduced amount cannot enter a later rule.
inline void reduce(std::wostringstream& xml,const wchar_t* path,int n,int cut) {
    const int reduced=Planning::remaining(n,cut);
    if (n==reduced) return;
    xml<<L"  <ModOp Type=\"replace\" Path=\""<<path<<L"[Amount="<<n
       <<L"]/Amount\"><Amount>"<<reduced<<L"</Amount></ModOp>\n";
}

inline bool generate(const Options& options,const std::filesystem::path& reference,std::wstring& result) {
    if (!options.valid()) return false;
    std::wostringstream xml;
    xml<<L"<!-- UMMProduction "<<options.encode()<<L" -->\n<ModOps>\n";
    if (options.speed!=1) {
        std::ifstream file(reference);
        if (!cycles(file,options.speed,xml)) return false;
    }
    if (options.inputCut) {
        for (int n=2;n<=20;++n)
            reduce(xml,L"//Values/FactoryBase/FactoryInputs/Item",n,options.inputCut);
    }
    if (options.labourCut) {
        constexpr auto workers=L"//Values[FactoryBase]/Maintenance/Maintenances/Item[Product=1010052 or Product=1010115 or Product=1010116 or Product=1010117 or Product=1010128 or Product=1010366 or Product=1010367]";
        for (int n=2;n<=200;++n)
            if (n<=10 || n%5==0) reduce(xml,workers,n,options.labourCut);
        for (int n:{225,250,275,300,350,400,450,500,600,750,1000})
            reduce(xml,workers,n,options.labourCut);
    }
    if (options.warehouse)
        xml<<L"  <ModOp Type=\"replace\" Path=\"//Values/Warehouse/WarehouseStorage/StorageMax[. &gt; 0 and . &lt; "
           <<options.warehouse<<L"]\"><StorageMax>"<<options.warehouse<<L"</StorageMax></ModOp>\n";
    xml<<L"</ModOps>\n";
    result=xml.str();
    return true;
}
}
