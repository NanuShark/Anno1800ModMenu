#include "../ImGuiHook/Directories/Menu/Production.h"
#include <cassert>

int main() {
    auto normal = Planning::estimate(2, 60, 3, 1, 1, 2);
    assert(normal.output == 6 && normal.shortfall == 0);
    auto limited = Planning::estimate(2, 60, 3, 2, 2, 5);
    assert(limited.demand == 8 && limited.shortfall == 3 && limited.output == 7.5);
    auto raw = Planning::estimate(3, 30, 1, 2, 0, 0);
    assert(raw.output == 12 && raw.demand == 0);

    assert(Planning::remaining(1,75)==1 && Planning::remaining(3,50)==2);
    assert(Planning::estimate(1,30,1,3,8,100,50).demand==24);
    int goods=0,in=0,out=0;
    Production::Options o;
    assert(Production::parseProfile(L"3 1 10 20",goods,in,out,o) && o.speed==2);
    assert(Production::decode("<ModOps><Include File=\"production_speed_boost.include.xml\"/></ModOps>",o) && o.speed==2);
    assert(Production::parseProfile(L"v2 4 20 40 3 50 50 250",goods,in,out,o));
    assert(!Production::parseProfile(L"v2 9 0 0 6 25 0 0",goods,in,out,o) && goods==4 && o.speed==3);
    std::wstring xml,repeat;
    auto ref="Mods/UltimateModMenuProduction/data/config/export/main/asset/production_speed_boost.include.xml";
    assert(!Production::generate(o,"missing.xml",xml));
    assert(Production::generate(o,ref,xml));
    assert(Production::generate(o,ref,repeat) && xml==repeat);
    std::string data(xml.begin(),xml.end());
    Production::Options decoded;
    assert(Production::decode(data,decoded) && !(o!=decoded));
    assert(data.find("1010017")==std::string::npos);
    std::ofstream file("Build/ProductionTest.xml");
    assert(file<<data);
}
