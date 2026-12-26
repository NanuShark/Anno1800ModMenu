// Headless smoke tests use the real menu and ImGui without either graphics hook.
#include "../ImGuiHook/Directories/Menu/Menu.cpp"
#include <cassert>

int main() {
    const auto path=std::filesystem::temp_directory_path() /
        ("AnnoNav"+std::to_string(GetCurrentProcessId())+".ini");
    prefsPath=path.wstring();
    Navigation::State first;
    first.init(prefsPath);
    assert(first.page=="Dashboard");
    first.go("Ships");
    first.pin(11);
    navigation.init(prefsPath);
    assert(navigation.pinned[11] && navigation.page=="Ships");
    assert(Navigation::matches(Navigation::links[11],"DAMAGE ship"));
    assert(!Navigation::matches(Navigation::links[11],"rain"));
    {
        using namespace Islands;
        Manager picker;
        picker.minimum=115;
        picker.profile(prefsPath,true);
        picker.minimum=1;
        picker.picks={};
        picker.profile(prefsPath,false);
        assert(picker.minimum==115 && picker.picks==preset(true));
        assert(indexOf("1010017")==-1);
        std::ostringstream reply;
        reply<<"ISLAND|123:45|La Isla\n";
        int materials=0;
        for (int i=0;i<count;++i) if (!resourceOptions[i].islandStorageOnly) {
            reply<<resourceOptions[i].guid<<" 20 100\n";
            if (picker.picks[i]) ++materials;
        }
        assert(materials==5);
        Snapshot state;
        assert(!parse(reply.str(),state));
        assert(parse(reply.str()+"SUMMARY 0 0 0",state));
        assert(state.name=="La Isla" && state.goods[indexOf("1010196")].missing(115)==80);
        assert(state.goods[0].missing(10)==0 && Stock{}.missing(100)==0);
        assert(script(1,"123:45",picker.picks,115).find("1010017")==std::string::npos);
        picker.stock=state;
        picker.maintain=true;
        picker.complete(true,reply.str()+"SUMMARY 0 0 1",true);
        assert(!picker.maintain && !picker.busy);
        picker.maintain=true;
        picker.complete(false,"Timeout",true);
        assert(!picker.maintain && !picker.identified());
        manager.complete(true,reply.str()+"SUMMARY 0 0 0",false);
    }
    {
        using namespace Fleet;
        auto xml=read("Mods/UltimateModMenuShipUpgrades/data/config/export/main/asset/fleet.include.xml");
        Bonuses decoded{};
        assert(edit(xml,decoded,false) && decoded==defaults);
        const auto triggers=xml.substr(xml.find("<Template>FeatureUnlock"));
        auto temp=path.wstring()+L".xml";
        std::ofstream(std::filesystem::path(temp),std::ios::binary)<<xml;
        Settings config;
        config.load(temp);
        assert(config.valid);
        config.draft=combat;
        assert(config.save() && read(temp+L".bak")==xml);
        config.load(temp);
        assert(config.valid && config.saved==combat);
        config.draft=merchant;
        assert(config.save());
        config.load(temp);
        assert(config.valid && config.saved==merchant);
        assert(config.previewBackup() && config.draft==combat && config.saved==merchant);
        assert(config.original.find(triggers)!=std::string::npos);
        assert(config.original.find("<MaintainanceUpgrade><Value>-50</Value>")!=std::string::npos);
        config.draft[0]=9000;
        assert(!config.save() && read(temp)==config.original);
        std::ofstream(std::filesystem::path(temp))<<"external edit";
        assert(!config.save() && read(temp)=="external edit");
        std::filesystem::remove(temp); std::filesystem::remove(temp+L".bak");
        Loadout kit;
        kit.tiers={1,0,4};
        assert(kit.ids()=="9900001,9900012");
        assert(kit.profile(prefsPath,true));
        kit.tiers={0,0,0};
        assert(kit.profile(prefsPath,false) && kit.ids()=="9900001,9900012");
    }
    Diagnostics::Report report;
    std::istringstream log("[info] Load [Cheat] Example (0.1.0, UltimateModMenuShipUpgrades) from mods\n"
        "[info] Load mods\n[info] Load [Cheat] Example (0.2.1, UltimateModMenuShipUpgrades) from mods\n");
    report.parse(log);
    assert(report.mods[1].loadedVersion=="0.2.1" && report.mods[0].loadedVersion.empty());
    for (float width : {1600.f, 670.f}) {
        ImGui::CreateContext();
        ImGuiIO& io=ImGui::GetIO();
        io.IniFilename=nullptr;
        io.DisplaySize=ImVec2(width,900);
        io.Fonts->Build();
        Menu menu{};
        auto frame=[&]() {
            ImGui::NewFrame();
            menu.Render(nullptr,"Test renderer");
            ImGui::Render();
            assert(ImGui::GetDrawData()->TotalVtxCount>0);
        };
        for (auto p:Navigation::pages) {
            navigation.go(p.name);
            frame();
            frame();
        }
        for (auto link:Navigation::links) {
            navigation.go(link.page,link.title);
            frame();
            frame();
            if (navigation.page!="Commands" && navigation.page!="Diagnostics" && navigation.page!="About")
                assert(navigation.target.empty());
        }
        assert(commands.idle());
        ImGui::DestroyContext();
    }
    std::filesystem::remove(path);
    puts("Navigation, loader parsing and headless UI checks passed");
}
