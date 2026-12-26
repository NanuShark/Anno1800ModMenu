# Anno 1800 Mod Menu v2.7.0

An ImGui overlay and modding toolkit for Anno 1800. The current codebase includes DirectX 11 and DirectX 12 hook builds, cheat controls, an item selector, a file editor, and an experimental Resources panel.

By default, press **F7** in the game window to show or hide the menu. The active renderer is selected from the game's `engine.ini` configuration.

## Updating to v2.7.0

Close Anno and merge the update archive's Bin folder into your v2.6.0 installation. Keep the existing Production mod and settings. Older profiles load with speed set to 1x or 2x. Save changes in Production and restart Anno to apply them.

Production now offers 1x to 5x cycle speed, separate input and workforce reductions and a minimum capacity per warehouse. The planner estimates one input at a time using the current controls. Other production mods can override these changes.

## v2.6.0

For a v2.5.0 installation with Ship Upgrades 0.2.1, close Anno and merge the update archive's Bin folder into the game directory. Keep the existing proxy, ship mod and settings. For a fresh install, use the full archive.

### Fleet

Choose Balanced, Merchant, Combat or No bonuses, then adjust individual sliders. The presets change one shared fleet effect. Merchant and Combat do not split ships into separate groups. Only ships supporting each stat can benefit. The Saved column shows the settings file values. Save for next launch, restart Anno, load a single-player test save and activate the buff from Ships. Check speed and maximum HP against a ship without the buff. The trigger flag alone does not verify that stats changed.

Saving updates the known fields in Mods/UltimateModMenuShipUpgrades/data/config/export/main/asset/fleet.include.xml and keeps one previous version in fleet.include.xml.bak. The folder must be writable. Preview backup loads the previous values into the sliders. Save again to restore those values. Use Reload file if you edited the file elsewhere. Replacing the ship content folder from the full archive will reset customised values.

### Equipment presets

Under Ships, open Equipment presets and choose one item per category or None. Save and load three independent sets in Anno1800Menu.ini. Select a building on your own island before sending a set to storage. Check your warehouse for the items and transfer them manually. The response counts requests rather than confirmed inventory changes. Existing ship sockets are untouched by this action.

## Previous changes in v2.5.0

### Islands

1. In a single-player test save, pick Current island or Selected building's island and click Refresh stock. Check the target name and compare the displayed values with the warehouse. A dash indicates missing data. If the game does not provide a stable island and region ID, the readings are view-only.
2. Select goods with Pick, Construction or Resident goods. The two built-in groups are curated subsets of the Resources catalogue. Coins are excluded. Each of three custom presets saves the selected goods and minimum in Anno1800Menu.ini. It excludes the island and automatic mode.
3. Fill targets a single good. Fill selected targets every readable pick up to its reported capacity. Top up once only adds enough to reach the minimum, capped at capacity. Review the confirmation list, including rows hidden by filters. The script checks ownership, region and island again and recomputes shortages before adding. A multi-good operation can apply partially.
4. Maintain minimum repeats at the selected interval while Islands is open. Switching pages or hiding the menu stops further checks. An already dispatched command may still finish. Maintenance is never restored on startup. It also stops if an addition fails or cannot be confirmed immediately. A delayed game update may arrive later. Check the warehouse before retrying.

The live storage methods need confirmation in Anno. The included tests simulate game responses, including unavailable values, ownership changes and delayed updates.

## Previous changes in v2.4.0

Keep Ship Upgrades 0.2.1 for the fleet controls.

The Dashboard opens on first use. Search the sidebar for a feature or choose a section from the grouped menu. Narrow windows have a Menu button. Use the plus button beside a result or the Shortcuts menu on a page to pin controls. The last page and shortcuts are saved automatically in Anno1800Menu.ini. Opacity and scale have moved to About.

Diagnostics shows renderer, game build, Python availability and the four bundled mods. File status checks the game Mods folder. The loader column uses the latest local mod-loader log. A version marked (log) comes from the newest game log. Logs can reflect a previous launch. Refresh checks rereads the files. The six Test buttons issue separate read-only queries in a loaded save. Select a home before testing the resident count. A reported zero or false is a returned value and does not independently confirm the state of your save. Copy diagnostic report copies the readings to the clipboard without automatically sending anything.

## Previous changes in v2.3.1

Ship Upgrades 0.2.1 added the revised fleet triggers.

The first launch of this layout uses 88% of the game height up to 1080 pixels. Later launches remember manual resizing. For population, select a home and stay on that island until both replies arrive. Compare the reported tier sum to the island total. The home scan counts only readable residences on the same island. Some housing types may be missing. For trade, an empty result is treated as unconfirmed. The fallback can identify only known ship types. Fleet state reports the content trigger flag. Compare actual ship speed and health before and after on a test save.

## Previous changes in v2.3.0

Test with a separate single-player save.

The Ships tab now requests speed, hit point, regeneration, damage and cargo handling upgrades through the content mod. This is independent of debug invulnerability. If you used Protect fleet in v2.2.1, remove the old protection in that version before updating. The new controls never clear invulnerability flags.

Select a residence to query its island. Trade counts ships and trade vehicles in the active region, not routes. Both panels request counts separately from detailed rows. Commands > Game reply shows returned data. Expeditions polls for a count decrease or a returning ship for up to four checks after dispatch. These checks cannot establish reward delivery. Inspect the game before repeating a request.

## Changes in v2.2.1

The menu is resizable. Production uses a compact planner and a shorter speed setting. Goods and expeditions now live in their own tabs. Trade and Population use command replies and pause automatic refresh on failure. Previous data can remain visible after a failed query. Fleet protection targets existing owned ships in the current session. Expedition requests can target the overview and now report whether a change was observed.

## Changes in v2.2.0

Production has three local profile slots. Load a profile to preview its values before saving XML. Trade can refresh automatically while visible. Diplomacy requires a fresh target and confirmation. Commands still report script completion only.

## Changes in v2.1.0

Production estimates output, input demand and bottlenecks. Population compares available and required workforce by tier. These are manual planning tools. They do not modify a save.

## Changes in v2.0.0

Use Find a panel to jump by feature keyword. About saves a gold, ocean or jade accent with the menu preferences. The header adapts to narrow windows.

## Changes in v1.9.0

Resources gains saved favourites and quantity shortcuts. Trade gains fleet counts, route filters and search.

## Checking the loaded build

Look for **v2.7.0** in the overlay header and About. The version belongs to the renderer DLL. Updating only the proxy will leave the old menu loaded. About lets you save the function key, opacity and scale to Anno1800Menu.ini in the working directory.

The **Commands** page shows up to 100 results and expandable Lua scripts. Up to 32 commands can be outstanding. Scripts execute one at a time against the selection at execution time. Keep the target selected until completion. Cancel queued leaves the active command running. Timeouts clear waiting commands after five seconds for ordinary commands or fifteen seconds for data requests. Check the game before retrying because a timeout does not establish whether a change took effect. Lua completion only confirms a normal script return. Scripts need a writable working folder and Lua file access for acknowledgements.

Production presets change the controls until you save and restart. Population can refresh every ten seconds while its tab is visible. Ship upgrades use the existing goods command with a quantity of one. Verify cargo behaviour on a test save.

## Build

Build with Visual Studio and the Windows SDK. Open `Anno1800ImGui.sln` to build both hook DLLs. Build `ProxyDLL.sln` separately to produce the `bink2w64.dll` proxy. The project files target `v143`; if your installed compiler uses a different toolset, pass that version instead. The build setup documented for this project uses `v145`.

Example from a Visual Studio Developer PowerShell:

```powershell
msbuild Anno1800ImGui.sln /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v145 /m
msbuild ProxyDLL.sln /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v145 /m
```

The solution builds write these files under `Build\`:

- `Anno1800ModMenuDX11.dll`
- `Anno1800ModMenuDX12.dll`
- `bink2w64.dll`

Build `ProxyDLL.sln` as a solution, not the project file directly, so its output uses the shared `Build\` directory.

## Install

The proxy uses the game's `bink2w64.dll` import and forwards its exports to the original library.

1. Close the game and back up the original `Bin\Win64\bink2w64.dll`.
2. Rename the original to `bink2w64_real.dll` in the same directory.
3. Copy the three DLLs from `Build\` into `Bin\Win64\`.
4. Copy the content mod folders from `Mods\` into the game's `Mods\` folder.
5. Launch Anno 1800 and press **F7**.

The proxy writes diagnostics to `logs\modmenu.log` under the game directory. To remove the mod, delete the three mod DLLs and restore the original filename `bink2w64.dll` from your backup.

## Current features

- Sidebar navigation for Dashboard, Diagnostics, Islands, Resources, Ships, Fleet, Production, Population, World, Buildings, Trade, Diplomacy, Expeditions, Research, Cheats, Tools, and About. The Trade tab includes a read-only ship view with names and trade route assignments. Ships includes custom upgrades and fleet stat bonuses. Diplomacy can apply +/-10 reputation to the selected opponent's opinion of the player. Expeditions includes global completion and a selected expedition ship action; Research includes current-project completion. Production includes saved goods-per-cycle and adjustable cycle speed, input, labour and warehouse settings plus selected-object pause control. Population includes saved residence density. World includes an XML setting for influence generated by supported residences. Buildings includes restart-applied coverage toggles for Market/Bazaar, electricity, emergency services, education, other resident services, and item building radius. The Cheats tab also includes buttons for completing ships, monument phases and current research.
- DirectX 11 and DirectX 12 rendering backends.
- Game cheat controls and selected-ship incident controls.
- Item selection and add-to-economy controls.
- A Resources panel with a searchable goods picker, quantity control, current island storage target, and selected ship cargo target. Selected-warehouse support still needs a verified game command.
- A Ships panel with the global super-speed toggle, selected-ship invulnerability controls, a full-heal button, and custom ship upgrade items for movement speed, maximum hit points, and health regeneration. Each stat has 50%, 100%, 150%, and 200% tiers. Request cargo delivery, an equipment socket or island storage.
- A Population dashboard with a refreshable island snapshot for supported resident tiers, need-satisfaction values, and selected-residence details when a residence is selected. It also includes a saved residence-density control that scales housing capacity and workforce availability from 100% to 500%; higher capacity increases resident goods demand and requires a game restart. Game API results are read through the command reply and should be confirmed in-game.
- Lua/Python-oriented file editing tools and console visibility control.
- Adjustable overlay UI scale.

## Custom ship upgrade content

The Anno XML content mod is in `Mods\UltimateModMenuShipUpgrades`. Copy that folder into the game's `Mods` directory and restart the game to load the custom items. Keep the content mod installed when using the matching menu DLL; the Ships panel references its item GUIDs. The GUIDs currently use Anno's personal-use range and must be replaced with a reserved range before public release.

The health category changes ship health regeneration. The hit point category increases maximum hit points. All three categories target combat ships, trade ships, and airships.

## Production content

`Mods\UltimateModMenuProduction` provides the restart-applied production and residence-density settings. The goods-per-cycle control changes factory outputs whose original amount is 1; `1` is the base quantity and larger values do not change cycle speed. The 2x to 5x speed range enables fixed `FactoryBase` cycle-time patches derived from [Production-Boosts-Updated](https://github.com/Codex101/Production-Boosts-Updated), covering the animal, raw-resource, and refined-goods assets present in that project. Shorter cycles increase throughput and can also increase input consumption per unit of time. Residence density scales the `ResidentMax` values for supported base-game, regional, Hacienda, and High Life residences from 100% to 500%; more capacity provides room for more workforce and increases goods demand as residents move in. It does not automatically balance every production chain, and it can conflict with other population-density mods. These are XML settings, not live changes. The content mod must be installed, and the game folder must allow writes, for the Save buttons to work. Restart Anno 1800 after saving.

`Mods\UltimateModMenuInfluence` provides the restart-applied residence influence setting in the World tab. It changes the influence amount generated by supported residences, not the current influence balance. A value of `0` keeps the game or another mod's value. Other mods that change residence influence can conflict. Thanks to **Taludas** for the [Combined Influence Mod for Residences](https://github.com/Taludas/SmallModsCollection), which helped us identify the `InfluenceSource` XML setting; our implementation is separate and does not include Taludas' code.

`Mods\UltimateModMenuBuildingRange` provides the restart-applied Buildings coverage toggles. Marketplace, Bazaar, and Arctic Canteen range doubles both satisfaction-distance thresholds; electricity doubles `Powerplant/IndustrializationDistance` for supported oil, gas, fuel, colony, and dam power plants. Additional independent toggles cover supported police, fire stations, hospitals, schools, universities, Samba School, pubs, churches, cabarets, regional resident services, and item influence radius for the Trade Union, Town Hall, Harbourmaster's Office, and Docklands Main Wharf. Other mods that patch the same buildings or range fields can conflict.

The Ships tab includes a fleet bonus control alongside the individual ship item controls. The Cheats tab has completion buttons for ships, monument phases and current research.

The menu uses the mockup's slate-charcoal and brass-gold visual theme. The header includes a live opacity slider alongside UI scale.

## Credits

- **ChrisAnd1998** — original Anno 1800 ImGui mod menu and foundational implementation.
- **NanuShark** — menu development and current project work.
- **Nikolay Gekht** — compatibility updates.
- **Dear ImGui** by Omar Cornut and contributors — UI library ([repository](https://github.com/ocornut/imgui)).
- **MinHook** — API hooking library ([repository](https://github.com/TsudaKageyu/minhook)).

This project builds on earlier contributors' work. Keep these credits and any upstream license notices when redistributing or modifying the project; check the included third-party files for their license terms. We thank **Codex101** for [Production-Boosts-Updated](https://github.com/Codex101/Production-Boosts-Updated): its code and XML examples helped us understand how to implement production changes through Anno's `FactoryBase` data. Our production speed patch adapts cycle-time entries from that project; it does not include its menu code. The upstream project credits **Slvrmane** for the original Production Boosts mod, which also informed this work. We also thank **Taludas** for the [Combined Influence Mod for Residences](https://github.com/Taludas/SmallModsCollection), which helped us identify the residence `InfluenceSource` XML setting. The source project is used under its MIT license, included with the production content mod.


## Local checks

In an x64 Visual Studio Developer PowerShell after building, run each standalone check from the repository root.

```powershell
cl.exe /nologo /EHsc /std:c++17 tests\SettingsFiles.cpp /FoBuild\SettingsFiles.obj /FeBuild\SettingsFiles.exe
.\Build\SettingsFiles.exe
cl.exe /nologo /EHsc /std:c++17 tests\Commands.cpp /FoBuild\Commands.obj /FeBuild\Commands.exe
.\Build\Commands.exe
```

The commands test simulates Python exports and Lua result files. For a live smoke test, check both renderers separately, toggle the menu, resize the window, refresh population, and inspect Commands before testing cargo on a spare save.

The headless navigation test uses the compiled DX11 Release objects. In x64 Visual Studio Developer PowerShell after the Release build, run the following commands.

```powershell
$obj = 'ImGuiHook\DirectX11\x64\Release'
cl.exe /nologo /EHsc /std:c++17 /MD /O1 /DNOMINMAX tests\MenuUI.cpp /FoBuild\MenuUI.obj /FeBuild\MenuUI.exe "$obj\imgui.obj" "$obj\imgui_draw.obj" "$obj\imgui_widgets.obj" "$obj\imgui_tables.obj" "$obj\TextEditor.obj" user32.lib imm32.lib /link /LTCG
.\Build\MenuUI.exe
```
