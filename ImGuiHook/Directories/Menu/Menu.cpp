#include <string>
#include <fstream>
#include <iostream>
#include <sstream> //std::stringstream
#include <direct.h>
#include <wtypes.h>
#include <windows.h>
#include <cwchar>
#include <vector>
#include <cctype>
#include "Menu.h"
#include "../ImGui/imgui.h"
#include "TextEditor.h"
#include "imfilebrowser.h"

#define GetCurrentDir _getcwd

#include "CommandManager.h"
#include "SettingsFiles.h"
#include "Production.h"
#include "Navigation.h"
#include "Fleet.h"
#include "Diagnostics.h"
#define MENU_VERSION "v2.7.0"
static Navigation::State navigation;
static CommandManager commands;




using namespace ImGui;

TextEditor editor;

// create a file browser instance
ImGui::FileBrowser fileDialog;

bool savefile = false;

static std::string editorStatus;

std::string currentFile = "";
static float menuOpacity = 92.0f;
static float uiScale = 1.0f;
static int toggleKey = 7;
static int accent = 0;
static std::wstring prefsPath;
static std::string prefsStatus;

bool Menu::TogglePressed()
{
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        std::error_code ec;
        auto folder = std::filesystem::current_path(ec);
        if (!ec) {
            prefsPath = (folder / L"Anno1800Menu.ini").wstring();
            auto setting = [](const wchar_t* name, int initial, int low, int high) {
                int value = GetPrivateProfileIntW(L"Menu", name, initial, prefsPath.c_str());
                return value >= low && value <= high ? value : initial;
            };
            accent = setting(L"Accent", 0, 0, 2);
            toggleKey = setting(L"FunctionKey", 7, 1, 12);
            menuOpacity = float(setting(L"Opacity", 92, 45, 100));
            uiScale = setting(L"Scale", 100, 75, 200) / 100.f;
        }
    }
    return (GetAsyncKeyState(VK_F1 + toggleKey - 1) & 1) != 0;
}

struct PopulationTierSnapshot
{
	const char* name;
	int guid;
	int residents;
	float satisfaction;
	bool hasResidents;
	bool hasSatisfaction;
};

static PopulationTierSnapshot populationTiers[] = {
	{ "Farmers", 15000000, 0, 0.0f, false, false },
	{ "Workers", 15000001, 0, 0.0f, false, false },
	{ "Artisans", 15000002, 0, 0.0f, false, false },
	{ "Engineers", 15000003, 0, 0.0f, false, false },
	{ "Investors", 15000004, 0, 0.0f, false, false },
	{ "Jornaleros", 15000005, 0, 0.0f, false, false },
	{ "Obreros", 15000006, 0, 0.0f, false, false },
	{ "Explorers", 112642, 0, 0.0f, false, false },
	{ "Technicians", 112643, 0, 0.0f, false, false }
};
static int islandPopulationTotal = 0;
static bool hasIslandPopulationTotal = false;
static int selectedResidenceCount = 0;
static int selectedResidenceMaximum = 0;
static float selectedResidenceWorkforce = 0.0f;
static float selectedResidenceHappiness = 0.0f;
static bool hasResidenceCount = false;
static bool hasResidenceMaximum = false;
static bool hasResidenceWorkforce = false;
static bool hasResidenceHappiness = false;
static std::string populationSnapshotStatus = "Select Refresh to read the current island.";
struct ShipViewRow
{
	int guid;
	std::string name;
	std::string route;
	bool paused;
};
static std::vector<ShipViewRow> shipViewRows;
static std::string shipViewStatus = "Select Refresh to list your ships and their trade route assignments.";
static bool shipViewQueryPending = false;
static int diplomacyTargetId = -1;
static std::string diplomacyTargetName = "No selected opponent";
static std::string diplomacyStatus = "Select an AI-owned object, then refresh the diplomacy view.";

static int productionOutputMultiplier = 1;
static int savedProductionOutputMultiplier = 1;
static Production::Options productionOptions, savedProductionOptions;
static std::string loadedSpeedXml;
static int factoryInputStorageMinimum = 0;
static int savedFactoryInputStorageMinimum = 0;
static int factoryOutputStorageMinimum = 0;
static int savedFactoryOutputStorageMinimum = 0;
static bool productionSettingsLoaded = false;
static std::string productionSettingsStatus = "Production output is at the game default (1 good per cycle).";
static int residenceDensityPercent = 100;
static int savedResidenceDensityPercent = 100;
static bool residenceDensitySettingsLoaded = false;
static std::string residenceDensitySettingsStatus = "Residence density is at the game default (100%).";
static int influencePerResidence = 0;
static int savedInfluencePerResidence = 0;
static bool influenceSettingsLoaded = false;
static std::string influenceSettingsStatus = "Residence influence is using the game default.";
static bool marketplaceRangeBoostEnabled = false;
static bool savedMarketplaceRangeBoostEnabled = false;
static bool electricityRangeBoostEnabled = false;
static bool savedElectricityRangeBoostEnabled = false;
static bool fireRangeBoostEnabled = false;
static bool savedFireRangeBoostEnabled = false;
static bool policeRangeBoostEnabled = false;
static bool savedPoliceRangeBoostEnabled = false;
static bool hospitalRangeBoostEnabled = false;
static bool savedHospitalRangeBoostEnabled = false;
static bool educationRangeBoostEnabled = false;
static bool savedEducationRangeBoostEnabled = false;
static bool residentServicesRangeBoostEnabled = false;
static bool savedResidentServicesRangeBoostEnabled = false;
static bool itemBuildingRadiusBoostEnabled = false;
static bool savedItemBuildingRadiusBoostEnabled = false;
static bool buildingRangeSettingsLoaded = false;
static std::string buildingRangeSettingsStatus = "Building service ranges are at the game defaults.";

struct BuildingRangePatch
{
	int guid;
	const wchar_t* path;
	const wchar_t* valueName;
	int baseValue;
};

static const BuildingRangePatch marketRangePatches[] = {
	{ 1010372, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 35 },
	{ 1010372, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 70 },
	{ 114518, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 25 },
	{ 114518, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 50 },
	{ 114889, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 20 },
	{ 114889, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 40 }
};

static const BuildingRangePatch electricityRangePatches[] = {
	{ 100780, L"/Values/Powerplant/IndustrializationDistance", L"IndustrializationDistance", 35 },
	{ 117547, L"/Values/Powerplant/IndustrializationDistance", L"IndustrializationDistance", 42 },
	{ 7399, L"/Values/Powerplant/IndustrializationDistance", L"IndustrializationDistance", 42 },
	{ 5164, L"/Values/Powerplant/IndustrializationDistance", L"IndustrializationDistance", 50 },
	{ 6006, L"/Values/Powerplant/IndustrializationDistance", L"IndustrializationDistance", 500 }
};

static const BuildingRangePatch fireRangePatches[] = {
	{ 1010463, L"/Values/IncidentInfluencer/Influence/Fire/Distance", L"Distance", 15 },
	{ 1010463, L"/Values/IncidentInfluencer/Influence/Explosion/Distance", L"Distance", 9 },
	{ 119892, L"/Values/IncidentInfluencer/Influence/Fire/Distance", L"Distance", 15 },
	{ 119892, L"/Values/IncidentInfluencer/Influence/Explosion/Distance", L"Distance", 9 },
	{ 6354, L"/Values/IncidentInfluencer/Influence/Fire/Distance", L"Distance", 25 },
	{ 6354, L"/Values/IncidentInfluencer/Influence/Explosion/Distance", L"Distance", 15 },
	{ 6354, L"/Values/IncidentInfluencer/PublicServiceData/FullSatisfactionDistance", L"FullSatisfactionDistance", 20 },
	{ 6259, L"/Values/IncidentInfluencer/Influence/Fire/Distance", L"Distance", 25 },
	{ 6259, L"/Values/IncidentInfluencer/Influence/Explosion/Distance", L"Distance", 15 },
	{ 6259, L"/Values/IncidentInfluencer/PublicServiceData/FullSatisfactionDistance", L"FullSatisfactionDistance", 20 }
};

static const BuildingRangePatch policeRangePatches[] = {
	{ 1010462, L"/Values/IncidentInfluencer/Influence/Riot/Distance", L"Distance", 15 },
	{ 6353, L"/Values/IncidentInfluencer/Influence/Riot/Distance", L"Distance", 25 },
	{ 6353, L"/Values/IncidentInfluencer/PublicServiceData/FullSatisfactionDistance", L"FullSatisfactionDistance", 15 },
	{ 6258, L"/Values/IncidentInfluencer/Influence/Riot/Distance", L"Distance", 25 },
	{ 6258, L"/Values/IncidentInfluencer/PublicServiceData/FullSatisfactionDistance", L"FullSatisfactionDistance", 15 }
};

static const BuildingRangePatch hospitalRangePatches[] = {
	{ 1010464, L"/Values/IncidentInfluencer/Influence/Illness/Distance", L"Distance", 20 },
	{ 6355, L"/Values/IncidentInfluencer/Influence/Illness/Distance", L"Distance", 30 },
	{ 6355, L"/Values/IncidentInfluencer/PublicServiceData/FullSatisfactionDistance", L"FullSatisfactionDistance", 20 },
	{ 6260, L"/Values/IncidentInfluencer/Influence/Illness/Distance", L"Distance", 30 },
	{ 6260, L"/Values/IncidentInfluencer/PublicServiceData/FullSatisfactionDistance", L"FullSatisfactionDistance", 20 }
};

static const BuildingRangePatch educationRangePatches[] = {
	{ 1010360, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 35 },
	{ 1010360, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 70 },
	{ 1010362, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 45 },
	{ 1010362, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 90 },
	{ 5840, L"/Values/BuffFactory/PublicServiceData/FullSatisfactionDistance", L"FullSatisfactionDistance", 50 },
	{ 5840, L"/Values/BuffFactory/PublicServiceData/NoSatisfactionDistance", L"NoSatisfactionDistance", 100 }
};

static const BuildingRangePatch residentServicesRangePatches[] = {
	{ 1010358, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 30 },
	{ 1010358, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 60 },
	{ 1010359, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 40 },
	{ 1010359, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 80 },
	{ 1010361, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 40 },
	{ 1010361, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 80 },
	{ 1010364, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 35 },
	{ 1010364, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 70 },
	{ 1010365, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 45 },
	{ 1010365, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 90 },
	{ 101258, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 30 },
	{ 101258, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 60 },
	{ 100767, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 40 },
	{ 100767, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 80 },
	{ 112684, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 32 },
	{ 112684, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 52 },
	{ 114519, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 30 },
	{ 114519, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 50 },
	{ 114520, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 30 },
	{ 114520, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 60 },
	{ 118736, L"/Values/PublicService/FullSatisfactionDistance", L"FullSatisfactionDistance", 25 },
	{ 118736, L"/Values/PublicService/NoSatisfactionDistance", L"NoSatisfactionDistance", 50 }
};

// Item buildings use SocketScopeRadius for the reach of their equipped items.
// These values double the vanilla radius for the Trade Union, Town Hall,
// Harbourmaster's Office, and Docklands Main Wharf.
static const BuildingRangePatch itemBuildingRadiusPatches[] = {
	{ 1010516, L"/Values/ItemContainer/SocketScopeRadius", L"SocketScopeRadius", 15 },
	{ 100415, L"/Values/ItemContainer/SocketScopeRadius", L"SocketScopeRadius", 20 },
	{ 100586, L"/Values/ItemContainer/SocketScopeRadius", L"SocketScopeRadius", 20 },
	{ 601470, L"/Values/ItemContainer/SocketScopeRadius", L"SocketScopeRadius", 30 }
};

struct ResidenceDensityAsset
{
	int guid;
	int residentMax;
};

// Base resident capacities from the installed game assets, including regional residences and High Life housing.
static const ResidenceDensityAsset residenceDensityAssets[] = {
	{ 1010343, 10 }, { 1010344, 20 }, { 1010345, 30 }, { 1010346, 40 }, { 1010347, 50 },
	{ 101254, 10 }, { 101255, 20 }, { 112091, 10 }, { 112652, 20 },
	{ 114436, 10 }, { 114437, 20 }, { 114445, 120 },
	{ 601888, 60 }, { 601889, 80 }, { 601890, 100 },
	{ 601882, 75 }, { 601883, 100 }, { 601884, 125 }, { 601886, 150 }, { 601891, 175 },
	{ 24792, 20 }, { 24793, 30 }, { 5405, 40 }, { 6086, 30 }
};

static const int influenceResidenceGuids[] = {
	1010343, 1010344, 1010345, 1010346, 1010347,
	101254, 101255, 112091, 112652, 114436, 114437, 114445,
	601888, 601889, 601890, 601882, 601883, 601884, 601886, 601891,
	24792, 24793, 5405, 6086
};

static std::wstring getProductionSettingsPath()
{
	HMODULE module = GetModuleHandleW(L"Anno1800ModMenuDX11.dll");
	if (module == NULL)
		module = GetModuleHandleW(L"Anno1800ModMenuDX12.dll");
	if (module == NULL)
		return L"";

	wchar_t modulePath[MAX_PATH] = {};
	if (GetModuleFileNameW(module, modulePath, MAX_PATH) == 0)
		return L"";

	// The hook DLL is installed under <game root>\\Bin\\Win64.
	for (int i = 0; i < 3; ++i)
	{
		wchar_t* slash = wcsrchr(modulePath, L'\\');
		if (slash == NULL)
			return L"";
		*slash = L'\0';
	}

	return std::wstring(modulePath) + L"\\mods\\UltimateModMenuProduction\\data\\config\\export\\main\\asset\\production_multipliers.include.imyatweak.include.xml";
}

static std::wstring getProductionSpeedSettingsPath()
{
	const std::wstring outputPath = getProductionSettingsPath();
	if (outputPath.empty())
		return L"";
	const std::wstring::size_type slash = outputPath.find_last_of(L'\\');
	if (slash == std::wstring::npos)
		return L"";
	return outputPath.substr(0, slash + 1) + L"production_speed_settings.include.xml";
}

static std::wstring getProductionStorageSettingsPath()
{
	const std::wstring outputPath = getProductionSettingsPath();
	if (outputPath.empty())
		return L"";
	const std::wstring::size_type slash = outputPath.find_last_of(L'\\');
	if (slash == std::wstring::npos)
		return L"";
	return outputPath.substr(0, slash + 1) + L"storage_settings.include.xml";
}

static std::wstring getResidenceDensitySettingsPath()
{
	const std::wstring outputPath = getProductionSettingsPath();
	if (outputPath.empty())
		return L"";
	const std::wstring::size_type slash = outputPath.find_last_of(L'\\');
	if (slash == std::wstring::npos)
		return L"";
	return outputPath.substr(0, slash + 1) + L"residence_density_settings.include.xml";
}

static std::wstring getInfluenceSettingsPath()
{
	HMODULE module = GetModuleHandleW(L"Anno1800ModMenuDX11.dll");
	if (module == NULL)
		module = GetModuleHandleW(L"Anno1800ModMenuDX12.dll");
	if (module == NULL)
		return L"";
	wchar_t modulePath[MAX_PATH] = {};
	if (GetModuleFileNameW(module, modulePath, MAX_PATH) == 0)
		return L"";
	for (int i = 0; i < 3; ++i)
	{
		wchar_t* slash = wcsrchr(modulePath, L'\\');
		if (slash == NULL)
			return L"";
		*slash = L'\0';
	}
	return std::wstring(modulePath) + L"\\mods\\UltimateModMenuInfluence\\data\\config\\export\\main\\asset\\influence_settings.include.xml";
}

static std::wstring getBuildingRangeSettingsPath()
{
	HMODULE module = GetModuleHandleW(L"Anno1800ModMenuDX11.dll");
	if (module == NULL)
		module = GetModuleHandleW(L"Anno1800ModMenuDX12.dll");
	if (module == NULL)
		return L"";
	wchar_t modulePath[MAX_PATH] = {};
	if (GetModuleFileNameW(module, modulePath, MAX_PATH) == 0)
		return L"";
	for (int i = 0; i < 3; ++i)
	{
		wchar_t* slash = wcsrchr(modulePath, L'\\');
		if (slash == NULL)
			return L"";
		*slash = L'\0';
	}
	return std::wstring(modulePath) + L"\\mods\\UltimateModMenuBuildingRange\\data\\config\\export\\main\\asset\\building_range_settings.include.xml";
}

static void loadProductionOutputSetting()
{
	if (productionSettingsLoaded)
		return;
	productionSettingsLoaded = true;

	const std::wstring path = getProductionSettingsPath();
	if (path.empty())
	{
		productionSettingsStatus = "Install the Ultimate Mod Menu Production Settings content mod to save this value.";
		return;
	}

	FILE* file = NULL;
	if (_wfopen_s(&file, path.c_str(), L"r") != 0 || file == NULL)
	{
		productionSettingsStatus = "Production content mod not found. Install it in the game's mods folder to save a value.";
		return;
	}

	wchar_t line[256] = {};
	while (fgetws(line, IM_ARRAYSIZE(line), file) != NULL)
	{
		wchar_t* amount = wcsstr(line, L"<Amount>");
		if (amount != NULL)
		{
			amount += 8;
			const long value = wcstol(amount, NULL, 10);
			if (value >= 1 && value <= 20)
			{
				productionOutputMultiplier = (int)value;
				savedProductionOutputMultiplier = (int)value;
			}
			break;
		}
	}
	fclose(file);

	const std::wstring speedPath = getProductionSpeedSettingsPath();
	loadedSpeedXml = Fleet::read(speedPath);
    const bool validSpeed = Production::decode(loadedSpeedXml, productionOptions);
    savedProductionOptions = productionOptions;
    const std::wstring storagePath = getProductionStorageSettingsPath();
	FILE* storageFile = NULL;
	if (_wfopen_s(&storageFile, storagePath.c_str(), L"r") == 0 && storageFile != NULL)
	{
		while (fgetws(line, IM_ARRAYSIZE(line), storageFile) != NULL)
		{
			wchar_t* inputMinimum = wcsstr(line, L"FactoryInputStorageMinimum=");
			if (inputMinimum != NULL)
				factoryInputStorageMinimum = (int)wcstol(inputMinimum + wcslen(L"FactoryInputStorageMinimum="), NULL, 10);
			wchar_t* outputMinimum = wcsstr(line, L"FactoryOutputStorageMinimum=");
			if (outputMinimum != NULL)
				factoryOutputStorageMinimum = (int)wcstol(outputMinimum + wcslen(L"FactoryOutputStorageMinimum="), NULL, 10);
		}
		fclose(storageFile);
	}
	if (factoryInputStorageMinimum < 0 || factoryInputStorageMinimum > 500)
		factoryInputStorageMinimum = 0;
	if (factoryOutputStorageMinimum < 0 || factoryOutputStorageMinimum > 1000)
		factoryOutputStorageMinimum = 0;
	savedFactoryInputStorageMinimum = factoryInputStorageMinimum;
	savedFactoryOutputStorageMinimum = factoryOutputStorageMinimum;
	productionSettingsStatus = validSpeed ? "Loaded production settings." : "Check the production mod. Advanced settings could not be read.";
}

static bool saveProductionSettings()
{
	const std::wstring path = getProductionSettingsPath();
	if (path.empty())
	{
		productionSettingsStatus = "Could not locate the game folder from the menu DLL.";
		return false;
	}
	const std::wstring speedPath = getProductionSpeedSettingsPath();
	if (speedPath.empty())
	{
		productionSettingsStatus = "Could not locate the production speed setting file.";
		return false;
	}
	const std::wstring storagePath = getProductionStorageSettingsPath();
	if (storagePath.empty())
	{
		productionSettingsStatus = "Could not locate the factory storage setting file.";
		return false;
	}

	Production::Options previous;
    if (!Production::decode(loadedSpeedXml, previous) || Fleet::read(speedPath) != loadedSpeedXml) {
        productionSettingsStatus = "Missing or changed production settings. Check the installation and restart before saving.";
        return false;
    }
    std::wstring speedXml;
    if (!Production::generate(productionOptions, std::filesystem::path(speedPath).parent_path() / L"production_speed_boost.include.xml", speedXml)) {
        productionSettingsStatus = "Check production values and the factory speed reference file.";
        return false;
    }
    const std::wstring tempPath = path + L".tmp";
	const std::wstring speedTempPath = speedPath + L".tmp";
	const std::wstring storageTempPath = storagePath + L".tmp";
	FILE* file = NULL;
	if (_wfopen_s(&file, tempPath.c_str(), L"w") != 0 || file == NULL)
	{
		productionSettingsStatus = "Could not write the production setting. Check that the content mod is installed and writable.";
		return false;
	}

	FILE* speedFile = NULL;
	if (_wfopen_s(&speedFile, speedTempPath.c_str(), L"w") != 0 || speedFile == NULL)
	{
		fclose(file);
		DeleteFileW(tempPath.c_str());
		productionSettingsStatus = "Could not write the production speed setting. Check that the content mod is installed and writable.";
		return false;
	}
	FILE* storageFile = NULL;
	if (_wfopen_s(&storageFile, storageTempPath.c_str(), L"w") != 0 || storageFile == NULL)
	{
		fclose(file);
		fclose(speedFile);
		DeleteFileW(tempPath.c_str());
		DeleteFileW(speedTempPath.c_str());
		productionSettingsStatus = "Could not write the factory storage setting. Check the content mod installation and permissions.";
		return false;
	}

	fwprintf(file,
		L"<ModOps>\n"
		L"  <ModOp Path=\"//Values/FactoryBase/FactoryOutputs/Item[Amount='1']\" Type=\"merge\">\n"
		L"    <Amount>%d</Amount>\n"
		L"  </ModOp>\n"
		L"</ModOps>\n",
		productionOutputMultiplier);
	const bool writeSucceeded = closeSettingsFile(file);
	fputws(speedXml.c_str(), speedFile);
    const bool speedWriteSucceeded = closeSettingsFile(speedFile);
	fwprintf(storageFile,
		L"<!-- FactoryInputStorageMinimum=%d -->\n"
		L"<!-- FactoryOutputStorageMinimum=%d -->\n"
		L"<ModOps>\n",
		factoryInputStorageMinimum, factoryOutputStorageMinimum);
	if (factoryInputStorageMinimum > 0)
		fwprintf(storageFile,
			L"  <ModOp Type=\"merge\" Path=\"//FactoryBase/FactoryInputs/Item[StorageAmount &lt; %d]\">\n"
			L"    <StorageAmount>%d</StorageAmount>\n"
			L"  </ModOp>\n",
			factoryInputStorageMinimum, factoryInputStorageMinimum);
	if (factoryOutputStorageMinimum > 0)
		fwprintf(storageFile,
			L"  <ModOp Type=\"merge\" Path=\"//FactoryBase/FactoryOutputs/Item[StorageAmount &lt; %d]\">\n"
			L"    <StorageAmount>%d</StorageAmount>\n"
			L"  </ModOp>\n",
			factoryOutputStorageMinimum, factoryOutputStorageMinimum);
	fwprintf(storageFile, L"</ModOps>\n");
	const bool storageWriteSucceeded = closeSettingsFile(storageFile);
	if (!writeSucceeded || !speedWriteSucceeded || !storageWriteSucceeded)
	{
		DeleteFileW(tempPath.c_str());
		DeleteFileW(speedTempPath.c_str());
		DeleteFileW(storageTempPath.c_str());
		productionSettingsStatus = "Could not write production settings. Check permissions for the game's mods folder.";
		return false;
	}
	const std::wstring paths[] = { path, speedPath, storagePath };
    if (!commitProductionFiles(paths, productionSettingsStatus)) return false;

    savedProductionOutputMultiplier = productionOutputMultiplier;
	savedProductionOptions = productionOptions;
    loadedSpeedXml = Fleet::read(speedPath);
	savedFactoryInputStorageMinimum = factoryInputStorageMinimum;
	savedFactoryOutputStorageMinimum = factoryOutputStorageMinimum;
	productionSettingsStatus = "Saved production and factory storage settings. Restart Anno 1800 to apply.";
	return true;
}

static void RestartRequiredMarker(const char* id)
{
	ImGui::SameLine(0.0f, 6.0f);
	const float diameter = ImGui::GetTextLineHeight();
	const ImVec2 position = ImGui::GetCursorScreenPos();
	ImGui::InvisibleButton(id, ImVec2(diameter, diameter));
	const ImVec2 center(position.x + diameter * 0.5f, position.y + diameter * 0.5f);
	const ImU32 color = ImGui::GetColorU32(ImGuiCol_TextDisabled);
	ImDrawList* drawList = ImGui::GetWindowDrawList();
	drawList->AddCircle(center, diameter * 0.42f, color, 0, 1.2f);
	const char* mark = "!";
	const ImVec2 markSize = ImGui::CalcTextSize(mark);
	drawList->AddText(ImVec2(center.x - markSize.x * 0.5f, center.y - markSize.y * 0.5f), color, mark);
	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Save this setting and restart Anno 1800 to apply it.");
}

static void loadResidenceDensitySetting()
{
	if (residenceDensitySettingsLoaded)
		return;
	residenceDensitySettingsLoaded = true;
	const std::wstring path = getResidenceDensitySettingsPath();
	if (path.empty())
	{
		residenceDensitySettingsStatus = "Install the Ultimate Mod Menu Production Settings content mod to save this value.";
		return;
	}

	FILE* file = NULL;
	if (_wfopen_s(&file, path.c_str(), L"r") != 0 || file == NULL)
	{
		residenceDensitySettingsStatus = "Residence density setting file not found. Install or update the content mod.";
		return;
	}
	wchar_t line[256] = {};
	while (fgetws(line, IM_ARRAYSIZE(line), file) != NULL)
	{
		wchar_t* value = wcsstr(line, L"DensityPercent=");
		if (value != NULL)
		{
			const long parsed = wcstol(value + 15, NULL, 10);
			if (parsed >= 100 && parsed <= 500)
				residenceDensityPercent = (int)parsed;
			break;
		}
	}
	fclose(file);
	savedResidenceDensityPercent = residenceDensityPercent;
	residenceDensitySettingsStatus = "Loaded residence density: " + std::to_string(residenceDensityPercent) + "%.";
}

static bool saveResidenceDensitySetting()
{
	const std::wstring path = getResidenceDensitySettingsPath();
	if (path.empty())
	{
		residenceDensitySettingsStatus = "Could not locate the game folder from the menu DLL.";
		return false;
	}
	const std::wstring tempPath = path + L".tmp";
	FILE* file = NULL;
	if (_wfopen_s(&file, tempPath.c_str(), L"w") != 0 || file == NULL)
	{
		residenceDensitySettingsStatus = "Could not write the residence density setting. Check that the content mod is installed and writable.";
		return false;
	}
	fwprintf(file, L"<!-- DensityPercent=%d -->\n<ModOps>\n", residenceDensityPercent);
	for (int i = 0; i < IM_ARRAYSIZE(residenceDensityAssets); ++i)
	{
		const int maxResidents = (residenceDensityAssets[i].residentMax * residenceDensityPercent + 50) / 100;
		fwprintf(file,
			L"  <ModOp Type=\"replace\" GUID=\"%d\" Path=\"/Values/Residence7/ResidentMax\">\n"
			L"    <ResidentMax>%d</ResidentMax>\n"
			L"  </ModOp>\n",
			residenceDensityAssets[i].guid, maxResidents);
	}
	fwprintf(file, L"</ModOps>\n");
	const bool writeSucceeded = closeSettingsFile(file);
	if (!writeSucceeded)
	{
		DeleteFileW(tempPath.c_str());
		residenceDensitySettingsStatus = "Could not write residence density settings. Check permissions for the game's mods folder.";
		return false;
	}
	if (!MoveFileExW(tempPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		DeleteFileW(tempPath.c_str());
		residenceDensitySettingsStatus = "Could not save residence density settings. Check permissions for the game's mods folder.";
		return false;
	}
	savedResidenceDensityPercent = residenceDensityPercent;
	residenceDensitySettingsStatus = "Saved " + std::to_string(residenceDensityPercent) + "% residence density. Restart Anno 1800 to apply.";
	return true;
}

static void loadInfluenceSetting()
{
	if (influenceSettingsLoaded)
		return;
	influenceSettingsLoaded = true;
	const std::wstring path = getInfluenceSettingsPath();
	if (path.empty())
	{
		influenceSettingsStatus = "Install the Ultimate Mod Menu Influence content mod to save this value.";
		return;
	}
	FILE* file = NULL;
	if (_wfopen_s(&file, path.c_str(), L"r") != 0 || file == NULL)
	{
		influenceSettingsStatus = "Influence setting file not found. Install or update the content mod.";
		return;
	}
	wchar_t line[256] = {};
	while (fgetws(line, IM_ARRAYSIZE(line), file) != NULL)
	{
		wchar_t* value = wcsstr(line, L"InfluencePerResidence=");
		if (value != NULL)
		{
			const long parsed = wcstol(value + 22, NULL, 10);
			if (parsed >= 0 && parsed <= 50)
				influencePerResidence = (int)parsed;
			break;
		}
	}
	fclose(file);
	savedInfluencePerResidence = influencePerResidence;
	if (influencePerResidence == 0)
		influenceSettingsStatus = "Loaded: use the game or other mod's residence influence values.";
	else
		influenceSettingsStatus = "Loaded: " + std::to_string(influencePerResidence) + " influence per residence.";
}

static bool saveInfluenceSetting()
{
	const std::wstring path = getInfluenceSettingsPath();
	if (path.empty())
	{
		influenceSettingsStatus = "Could not locate the game folder from the menu DLL.";
		return false;
	}
	const std::wstring tempPath = path + L".tmp";
	FILE* file = NULL;
	if (_wfopen_s(&file, tempPath.c_str(), L"w") != 0 || file == NULL)
	{
		influenceSettingsStatus = "Could not write the influence setting. Check that the content mod is installed and writable.";
		return false;
	}
	fwprintf(file, L"<!-- InfluencePerResidence=%d -->\n<ModOps>\n", influencePerResidence);
	if (influencePerResidence > 0)
	{
		for (int i = 0; i < IM_ARRAYSIZE(influenceResidenceGuids); ++i)
		{
			fwprintf(file,
				L"  <ModOp Type=\"merge\" GUID=\"%d\" Path=\"/Values/InfluenceSource\">\n"
				L"    <InfluenceAmount>%d</InfluenceAmount>\n"
				L"    <InfluenceSource>Culture</InfluenceSource>\n"
				L"  </ModOp>\n",
				influenceResidenceGuids[i], influencePerResidence);
		}
	}
	fwprintf(file, L"</ModOps>\n");
	const bool writeSucceeded = closeSettingsFile(file);
	if (!writeSucceeded)
	{
		DeleteFileW(tempPath.c_str());
		influenceSettingsStatus = "Could not write influence settings. Check permissions for the game's mods folder.";
		return false;
	}
	if (!MoveFileExW(tempPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		DeleteFileW(tempPath.c_str());
		influenceSettingsStatus = "Could not save influence settings. Check permissions for the game's mods folder.";
		return false;
	}
	savedInfluencePerResidence = influencePerResidence;
	if (influencePerResidence == 0)
		influenceSettingsStatus = "Saved: residence influence will use the game or other mod's value. Restart Anno 1800 to apply.";
	else
		influenceSettingsStatus = "Saved " + std::to_string(influencePerResidence) + " influence per residence. Restart Anno 1800 to apply.";
	return true;
}

static void loadBuildingRangeSettings()
{
	if (buildingRangeSettingsLoaded)
		return;
	buildingRangeSettingsLoaded = true;
	const std::wstring path = getBuildingRangeSettingsPath();
	if (path.empty())
	{
		buildingRangeSettingsStatus = "Install the Ultimate Mod Menu Building Range content mod to save these values.";
		return;
	}
	FILE* file = NULL;
	if (_wfopen_s(&file, path.c_str(), L"r") != 0 || file == NULL)
	{
		buildingRangeSettingsStatus = "Building range setting file not found. Install or update the content mod.";
		return;
	}
	wchar_t line[256] = {};
	while (fgetws(line, IM_ARRAYSIZE(line), file) != NULL)
	{
		wchar_t* market = wcsstr(line, L"MarketRangeEnabled=");
		if (market != NULL)
			marketplaceRangeBoostEnabled = wcstol(market + wcslen(L"MarketRangeEnabled="), NULL, 10) != 0;
		wchar_t* electricity = wcsstr(line, L"ElectricityRangeEnabled=");
		if (electricity != NULL)
			electricityRangeBoostEnabled = wcstol(electricity + wcslen(L"ElectricityRangeEnabled="), NULL, 10) != 0;
		wchar_t* fire = wcsstr(line, L"FireRangeEnabled=");
		if (fire != NULL)
			fireRangeBoostEnabled = wcstol(fire + wcslen(L"FireRangeEnabled="), NULL, 10) != 0;
		wchar_t* police = wcsstr(line, L"PoliceRangeEnabled=");
		if (police != NULL)
			policeRangeBoostEnabled = wcstol(police + wcslen(L"PoliceRangeEnabled="), NULL, 10) != 0;
		wchar_t* hospital = wcsstr(line, L"HospitalRangeEnabled=");
		if (hospital != NULL)
			hospitalRangeBoostEnabled = wcstol(hospital + wcslen(L"HospitalRangeEnabled="), NULL, 10) != 0;
		wchar_t* education = wcsstr(line, L"EducationRangeEnabled=");
		if (education != NULL)
			educationRangeBoostEnabled = wcstol(education + wcslen(L"EducationRangeEnabled="), NULL, 10) != 0;
		wchar_t* residentServices = wcsstr(line, L"ResidentServicesRangeEnabled=");
		if (residentServices != NULL)
			residentServicesRangeBoostEnabled = wcstol(residentServices + wcslen(L"ResidentServicesRangeEnabled="), NULL, 10) != 0;
		wchar_t* itemBuildings = wcsstr(line, L"ItemBuildingRadiusEnabled=");
		if (itemBuildings != NULL)
			itemBuildingRadiusBoostEnabled = wcstol(itemBuildings + wcslen(L"ItemBuildingRadiusEnabled="), NULL, 10) != 0;
	}
	fclose(file);
	savedMarketplaceRangeBoostEnabled = marketplaceRangeBoostEnabled;
	savedElectricityRangeBoostEnabled = electricityRangeBoostEnabled;
	savedFireRangeBoostEnabled = fireRangeBoostEnabled;
	savedPoliceRangeBoostEnabled = policeRangeBoostEnabled;
	savedHospitalRangeBoostEnabled = hospitalRangeBoostEnabled;
	savedEducationRangeBoostEnabled = educationRangeBoostEnabled;
	savedResidentServicesRangeBoostEnabled = residentServicesRangeBoostEnabled;
	savedItemBuildingRadiusBoostEnabled = itemBuildingRadiusBoostEnabled;
	buildingRangeSettingsStatus = "Loaded building coverage settings.";
}

static void writeBuildingRangePatches(FILE* file, const BuildingRangePatch* patches, int count)
{
	for (int i = 0; i < count; ++i)
	{
		fwprintf(file,
			L"  <ModOp Type=\"replace\" GUID=\"%d\" Path=\"%ls\"><%ls>%d</%ls></ModOp>\n",
			patches[i].guid, patches[i].path, patches[i].valueName, patches[i].baseValue * 2, patches[i].valueName);
	}
}

static bool saveBuildingRangeSettings()
{
	const std::wstring path = getBuildingRangeSettingsPath();
	if (path.empty())
	{
		buildingRangeSettingsStatus = "Could not locate the game folder from the menu DLL.";
		return false;
	}
	const std::wstring tempPath = path + L".tmp";
	FILE* file = NULL;
	if (_wfopen_s(&file, tempPath.c_str(), L"w") != 0 || file == NULL)
	{
		buildingRangeSettingsStatus = "Could not write building range settings. Check that the content mod is installed and writable.";
		return false;
	}
	fwprintf(file,
		L"<!-- MarketRangeEnabled=%d -->\n<!-- ElectricityRangeEnabled=%d -->\n"
		L"<!-- FireRangeEnabled=%d -->\n<!-- PoliceRangeEnabled=%d -->\n"
		L"<!-- HospitalRangeEnabled=%d -->\n<!-- EducationRangeEnabled=%d -->\n"
		L"<!-- ResidentServicesRangeEnabled=%d -->\n<!-- ItemBuildingRadiusEnabled=%d -->\n<ModOps>\n",
		marketplaceRangeBoostEnabled ? 1 : 0, electricityRangeBoostEnabled ? 1 : 0,
		fireRangeBoostEnabled ? 1 : 0, policeRangeBoostEnabled ? 1 : 0,
		hospitalRangeBoostEnabled ? 1 : 0, educationRangeBoostEnabled ? 1 : 0,
		residentServicesRangeBoostEnabled ? 1 : 0, itemBuildingRadiusBoostEnabled ? 1 : 0);
	if (marketplaceRangeBoostEnabled)
		writeBuildingRangePatches(file, marketRangePatches, IM_ARRAYSIZE(marketRangePatches));
	if (electricityRangeBoostEnabled)
		writeBuildingRangePatches(file, electricityRangePatches, IM_ARRAYSIZE(electricityRangePatches));
	if (fireRangeBoostEnabled)
		writeBuildingRangePatches(file, fireRangePatches, IM_ARRAYSIZE(fireRangePatches));
	if (policeRangeBoostEnabled)
		writeBuildingRangePatches(file, policeRangePatches, IM_ARRAYSIZE(policeRangePatches));
	if (hospitalRangeBoostEnabled)
		writeBuildingRangePatches(file, hospitalRangePatches, IM_ARRAYSIZE(hospitalRangePatches));
	if (educationRangeBoostEnabled)
		writeBuildingRangePatches(file, educationRangePatches, IM_ARRAYSIZE(educationRangePatches));
	if (residentServicesRangeBoostEnabled)
		writeBuildingRangePatches(file, residentServicesRangePatches, IM_ARRAYSIZE(residentServicesRangePatches));
	if (itemBuildingRadiusBoostEnabled)
		writeBuildingRangePatches(file, itemBuildingRadiusPatches, IM_ARRAYSIZE(itemBuildingRadiusPatches));
	fwprintf(file, L"</ModOps>\n");
	const bool writeSucceeded = closeSettingsFile(file);
	if (!writeSucceeded)
	{
		DeleteFileW(tempPath.c_str());
		buildingRangeSettingsStatus = "Could not write building range settings. Check permissions for the game's mods folder.";
		return false;
	}
	if (!MoveFileExW(tempPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		DeleteFileW(tempPath.c_str());
		buildingRangeSettingsStatus = "Could not save building range settings. Check permissions for the game's mods folder.";
		return false;
	}
	savedMarketplaceRangeBoostEnabled = marketplaceRangeBoostEnabled;
	savedElectricityRangeBoostEnabled = electricityRangeBoostEnabled;
	savedFireRangeBoostEnabled = fireRangeBoostEnabled;
	savedPoliceRangeBoostEnabled = policeRangeBoostEnabled;
	savedHospitalRangeBoostEnabled = hospitalRangeBoostEnabled;
	savedEducationRangeBoostEnabled = educationRangeBoostEnabled;
	savedResidentServicesRangeBoostEnabled = residentServicesRangeBoostEnabled;
	savedItemBuildingRadiusBoostEnabled = itemBuildingRadiusBoostEnabled;
	buildingRangeSettingsStatus = "Saved building coverage settings. Restart Anno 1800 to apply.";
	return true;
}

static void fileEdit(const std::string& path)
{
    std::ifstream input(path);
    std::string data;
    char chunk[8192];
    while (input.read(chunk, sizeof chunk)) data.append(chunk, sizeof chunk);
    if (!input.eof() || input.bad()) {
        editorStatus = "Open failed. The previous document is unchanged.";
        return;
    }
    data.append(chunk, size_t(input.gcount()));
    editor.SetText(data);
    currentFile = path;
    editorStatus.clear();
}

std::string curDir(std::string file)
{
	char buffer[MAX_PATH];
	GetCurrentDir(buffer, sizeof(buffer));
	std::string::size_type pos = std::string(buffer).find_last_of("\\/") - 1;
	return std::string(buffer) + "\\" + file;
}

static void sendCommand(const std::string& cmd) { commands.enqueue(cmd); }

static void addCargo(const std::string& guid, int amount)
{
    sendCommand("local o=ts.Selection.Object; assert(o and o.ItemContainer, 'Select a ship with cargo space'); "
        "o.ItemContainer.SetCheatItemInSlot(" + guid + ", " + std::to_string(amount) + ")");
}

static bool autoPopulation = false, populationPending = false;
static void readPopulationSnapshot(bool ok, const std::string& data, bool details = false)
{
    populationPending = false;
    if (!ok || data.find("TOTAL|") != 0) {
        autoPopulation = false;
        populationSnapshotStatus = "Refresh stopped. Showing last available data. " + data;
        return;
    }
    std::istringstream file(data);
    for (auto& tier : populationTiers) tier.hasResidents = tier.hasSatisfaction = false;
    if (!details) hasResidenceCount = hasResidenceMaximum = hasResidenceWorkforce = hasResidenceHappiness = false;
    std::string line;
	while (std::getline(file, line))
	{
		std::stringstream row(line);
		std::string kind;
		std::getline(row, kind, '|');
		if (kind == "TOTAL")
		{
			std::string value;
			std::getline(row, value, '|');
			try { islandPopulationTotal = std::stoi(value); hasIslandPopulationTotal = true; }
			catch (...) { hasIslandPopulationTotal = false; }
		}
		else if (kind == "TIER")
		{
			std::string guidText, residentsText, satisfactionText;
			std::getline(row, guidText, '|');
			std::getline(row, residentsText, '|');
			std::getline(row, satisfactionText, '|');
			try
			{
				const int guid = std::stoi(guidText);
				for (int i = 0; i < IM_ARRAYSIZE(populationTiers); ++i)
				{
					if (populationTiers[i].guid != guid)
						continue;
					try { populationTiers[i].residents = std::stoi(residentsText); populationTiers[i].hasResidents = true; }
					catch (...) { populationTiers[i].hasResidents = false; }
					try { populationTiers[i].satisfaction = std::stof(satisfactionText); populationTiers[i].hasSatisfaction = true; }
					catch (...) { populationTiers[i].hasSatisfaction = false; }
					break;
				}
			}
			catch (...) {}
		}
		else if (kind == "RESIDENCE")
		{
			std::string countText, maximumText, workforceText, happinessText;
			std::getline(row, countText, '|');
			std::getline(row, maximumText, '|');
			std::getline(row, workforceText, '|');
			std::getline(row, happinessText, '|');
			try { selectedResidenceCount = std::stoi(countText); hasResidenceCount = true; }
			catch (...) { hasResidenceCount = false; }
			try { selectedResidenceMaximum = std::stoi(maximumText); hasResidenceMaximum = true; }
			catch (...) { hasResidenceMaximum = false; }
			try { selectedResidenceWorkforce = std::stof(workforceText); hasResidenceWorkforce = true; }
			catch (...) { hasResidenceWorkforce = false; }
			try { selectedResidenceHappiness = std::stof(happinessText); hasResidenceHappiness = true; }
			catch (...) { hasResidenceHappiness = false; }
		}
		else if (kind == "STATUS")
		{
			std::getline(row, populationSnapshotStatus);
		}
	}
}

static void requestPopulationDetails()
{
    commands.enqueue(R"lua(
local function number(fn)
    local ok,v=pcall(fn)
    if ok then return tonumber(v) end
end
local selected=number(function()
    if ts.Area.CurrentSelectedArea.IsOwnedByCurrentParticipant then
        return ts.Area.CurrentSelectedArea.Economy.PopulationCount
    end
end)
local total=selected or number(function() return ts.Area.Current.Economy.PopulationCount end)
if not total or total==0 then
    total=number(function() return ts.AreaManager.AreaPopulation.PopulationCount end) or total
end
local scope=selected and 'Selected island' or 'Current island'
local function island()
    if selected then return ts.Area.CurrentSelectedArea end
    return ts.Area.Current
end
-- Collect occupied homes only on the island used for the headline.
local areaID=number(function() return island().ID end)
local residents, homes = {}, 0
local ok,group=pcall(function() return session.getObjectGroupByProperty(793) end)
if areaID and ok and group then
    for _,house in pairs(group) do
        local oid=number(function() return house:getName():match('oid%s+(%d+)') end)
        if oid and number(function() return ts.Objects.GetObject(oid).Area.ID end)==areaID then
            local level=number(function() return ts.Objects.GetObject(oid).Residence.PopulationLevel.Guid end)
            local n=number(function() return ts.Objects.GetObject(oid).Residence.ResidentCount end)
            if level and n and n>=0 then
                residents[level]=(residents[level] or 0)+n
                homes=homes+1
            end
        end
    end
end
local rows={'TOTAL|'..(total or '-')}
local sum,known=0,0
for _,id in ipairs({15000000,15000001,15000002,15000003,15000004,15000005,15000006,112642,112643}) do
    local count=residents[id]
    if not count and homes==0 then
        count=number(function() return island().Economy.GetPopulationCount(id) end)
    end
    if homes==0 and not selected and (not count or count==0) then
        count=number(function() return ts.AreaManager.AreaPopulation.GetPopulationCount(id) end) or count
    end
    local sat=count and count>0 and number(function() return island().Economy.GetSatisfaction(id) end)
    if count then sum=sum+count known=known+1 end
    rows[#rows+1]='TIER|'..id..'|'..(count or '-')..'|'..(sat or '-')
end
if (not total or total==0) and sum>0 then
    rows[1]='TOTAL|-'
    scope='Reported tiers only: '..sum..' residents'
elseif not total or total==0 then
    local global=number(function() return ts.Economy.PopulationCount end)
    scope='Select a building on a settled island and refresh.'
    if global and global>0 then scope='All islands: '..global..' residents. '..scope end
end
if homes>0 then scope=scope..' | '..homes..' homes read' end
rows[#rows+1]='STATUS|'..scope
return table.concat(rows,'\n')
)lua", [](bool ok, const std::string& reply) { readPopulationSnapshot(ok, reply, true); });
}

// Fetch a small result first. A failing optional property must not hide the total.
static void requestPopulationSnapshot()
{
    if (populationPending || !commands.idle()) return;
    populationPending = true;
    populationSnapshotStatus = "Refreshing island population...";
    commands.enqueue(R"lua(
local area=ts.Area.CurrentSelectedArea.IsOwnedByCurrentParticipant and 'selected' or 'current'
local total
if area=='selected' then total=ts.Area.CurrentSelectedArea.Economy.PopulationCount
else total=ts.Area.Current.Economy.PopulationCount end
local result='TOTAL|'..tostring(total or '-')
if area=='selected' then
    local function value(fn)
        local ok,v=pcall(fn)
        return ok and tonumber(v) or '-'
    end
    local max=value(function() return ts.Selection.Object.Residence.ResidentMax end)
    if max~='-' and max>0 then
        local n=value(function() return ts.Selection.Object.Residence.ResidentCount end)
        local work=value(function() return ts.Selection.Object.Residence.WorkforceOutput end)
        local happy=value(function() return ts.Selection.Object.Residence.GetHappiness() end)
        result=result..'\nRESIDENCE|'..n..'|'..max..'|'..work..'|'..happy
    end
end
return result..'\nSTATUS|Reading population details...'
)lua", [](bool ok, const std::string& reply) {
        if (!ok && reply == "Cancelled") return readPopulationSnapshot(false, reply);
        if (ok) readPopulationSnapshot(true, reply);
        else hasResidenceCount = hasResidenceMaximum = hasResidenceWorkforce = hasResidenceHappiness = false;
        populationPending = true;
        requestPopulationDetails();
    });
}

static bool monitorFleet = false, fleetLoaded = false;
static std::string fleetCount;
static void readShipViewSnapshot(bool ok, const std::string& data)
{
    shipViewQueryPending = false;
    if (!ok || data.find("DONE") == std::string::npos) {
        monitorFleet = false;
        shipViewStatus = "Refresh stopped. Showing last available data. " + data;
        return;
    }
    std::istringstream file(data);
    std::vector<ShipViewRow> updatedRows;
	std::string updatedStatus;
	bool complete = false;
	std::string line;
	while (std::getline(file, line))
	{
		std::stringstream row(line);
		std::string kind;
		std::getline(row, kind, '|');
		if (kind == "SHIP")
		{
			std::string guidText, name, route, pausedText;
			std::getline(row, guidText, '|');
			std::getline(row, name, '|');
			std::getline(row, route, '|');
			std::getline(row, pausedText, '|');
			try { updatedRows.push_back({ std::stoi(guidText), name, route, pausedText == "1" }); }
			catch (...) {}
		}
		else if (kind == "STATUS")
			std::getline(row, updatedStatus);
		else if (kind == "DONE")
			complete = true;
	}
	if (complete)
	{
		shipViewRows.swap(updatedRows);
        if (fleetCount == "Checking cargo carriers for ships...") fleetCount.clear();
        fleetLoaded = true;
		shipViewStatus = updatedStatus.empty() ? "Ship view refreshed." : updatedStatus;
		shipViewQueryPending = false;
	}
}

static const char* fleetHelpers = R"lua(
local function read(fn)
    local ok,v=pcall(fn)
    if ok then return v end
    return nil
end
local function oidOf(ship)
    return tonumber(read(function() return ship:getName():match('oid%s+(%d+)') end))
end
local ships,seen={},{}
local function collect(property,filter)
    local list=read(function() return session.getObjectGroupByProperty(property) end)
    if not list then return end
    for _,ship in pairs(list) do
        local id=oidOf(ship)
        local key=id or ship
        if not seen[key] and (not filter or (id and filter[read(function() return ts.Objects.GetObject(id).GetGUID() end)])) then
            seen[key]=true
            ships[#ships+1]=ship
        end
    end
end
collect(360)
collect(364)
local limited=#ships==0
if limited then
    local types={}
    for _,id in ipairs({100438,143763,144085,100660,100437,100439,119094,100441,143706,105538,
        100440,119093,1010062,100442,102425,100443,1537,119095,720,968,118718,15836,132404,132706,15835,132094,100853}) do
        types[id]=true
    end
    collect(740,types)
end
local player=tonumber(read(function() return ts.Participants.GetCurrentParticipantID end))
    or tonumber(read(function() return ts.Participants.GetGetCurrentParticipantID() end))
)lua";

static void requestShipDetails()
{
    shipViewQueryPending = true;
    shipViewStatus = "Refreshing fleet...";
    commands.enqueue(std::string(fleetHelpers) + R"lua(
local rows={}
local function clean(v) return (tostring(v):gsub('[|\r\n]', ' ')) end
for _,ship in pairs(ships) do
    local id=oidOf(ship)
    local owner=id and tonumber(read(function() return ts.Objects.GetObject(id).GetOwner() end))
    if (not limited and (not player or not owner)) or (player and owner==player) then
        local guid=id and read(function() return ts.Objects.GetObject(id).GetGUID() end)
        local name=id and read(function() return ts.Objects.GetObject(id).Nameable.GetName() end)
        local route=id and read(function() return ts.Objects.GetObject(id).TradeRouteVehicle.RouteName end)
        local paused=route and route~="" and read(function() return ts.Objects.GetObject(id).TradeRouteVehicle.IsPaused end)
        if not name or name=='' then name='Ship '..(#rows+1) end
        rows[#rows+1]='SHIP|'..(tonumber(guid) or 0)..'|'..clean(name)..'|'..clean(route or 'Unknown')..'|'..(paused and 1 or 0)
    end
end
if #rows==0 then rows[#rows+1]='STATUS|No ships returned. The regional fleet count is unconfirmed.'
elseif limited then rows[#rows+1]='STATUS|Cargo scan only. Some ship types may be missing.'
else rows[#rows+1]='STATUS|Current session fleet refreshed.' end
rows[#rows+1]='DONE'
return table.concat(rows,'\n')
)lua", readShipViewSnapshot);
}

static void requestShipViewSnapshot()
{
    shipViewQueryPending = true;
    fleetCount.clear();
    shipViewStatus = "Counting ships...";
    commands.enqueue(R"lua(
local ships=session.getObjectGroupByProperty(360)
local traders=session.getObjectGroupByProperty(364)
if not ships and not traders then error('Open a region before counting ships') end
local function size(group)
    if not group then return 'N/A' end
    local n=0
    for _ in pairs(group) do n=n+1 end
    return n
end
local a,b=size(ships),size(traders)
if a==0 and b==0 then return 'Checking cargo carriers for ships...' end
return 'Region: '..a..' ships, '..b..' trade vehicles'
)lua", [](bool ok, const std::string& response) {
        if (!ok && response == "Cancelled") return readShipViewSnapshot(false, response);
        if (ok) fleetCount = response;
        requestShipDetails();
    });
}

static std::string fleetBuffStatus, equipmentStatus, expeditionStatus;
static ULONGLONG fleetCheckAt = 0;
static bool fleetEnableRequested = false;
static void setFleetBuff(bool enable)
{
    fleetEnableRequested = enable;
    fleetBuffStatus = "Sending fleet request...";
    commands.enqueue(enable ? "ts.Unlock.SetUnlockNet(9900211)" : "ts.Unlock.SetUnlockNet(9900212)",
        [](bool ok, const std::string& reply) {
            if (!ok && reply.find("Timeout") == std::string::npos) {
                fleetBuffStatus = reply;
                return;
            }
            fleetBuffStatus = ok ? "Waiting for the fleet trigger..." : "No reply. Checking trigger state...";
            fleetCheckAt = GetTickCount64() + 1800;
        });
}

static void checkFleetBuff()
{
    fleetCheckAt = 0;
    commands.enqueue(R"lua(
local active=ts.Unlock.GetIsUnlocked(9900213)
if active==true or active==1 then return 'enabled' end
if active==false or active==0 then return 'disabled' end
error('Fleet state unavailable')
)lua",
        [](bool ok, const std::string& reply) {
            if (!ok) fleetBuffStatus = "Could not verify fleet trigger. " + reply;
            else if (reply == (fleetEnableRequested ? "enabled" : "disabled"))
                fleetBuffStatus = "Fleet trigger state: " + reply + ". Check ship stats.";
            else fleetBuffStatus = "Requested state not reached. Check Ship Upgrades 0.2.1 in the mod browser.";
        });
}

static void giveUpgrade(const std::string& guid, const char* destination, int socket)
{
    static std::string pendingOkMessage;
    equipmentStatus = "Sending equipment request...";
    std::string cmd;
    if (std::string(destination) == "island")
    {
        cmd = "ts.Area.Current.Economy.SetCheatItem(" + guid + ")";
        pendingOkMessage = "Added upgrade (GUID " + guid + ") to current island storage.";
    }
    else if (std::string(destination) == "cargo")
    {
        cmd = "ts.Selection.Object.ItemContainer.SetCheatItemInSlot(" + guid + ", 1)";
        pendingOkMessage = "Added upgrade (GUID " + guid + ") to selected ship cargo.";
    }
    else
    {
        cmd = "ts.Selection.Object.ItemContainer.SetCheatItemInSocket(" + std::to_string(socket) + ", " + guid + ")";
        pendingOkMessage = "Equipped upgrade (GUID " + guid + ") in socket " + std::to_string(socket) + ".";
    }
    commands.enqueue(cmd, [](bool ok, const std::string& reply) {
        equipmentStatus = ok ? pendingOkMessage : reply;
    });
}

static ULONGLONG expeditionCheckAt = 0;
static int expeditionBefore = -1, checksLeft = 0;
static std::string expeditionAction;
static void expeditionRequest(const std::string& action)
{
    bool poll = action == "poll";
    if (!poll) {
        expeditionAction = action;
        checksLeft = 0;
        expeditionStatus = "Checking expeditions...";
    }
    commands.enqueue("local action='" + expeditionAction + "'\nlocal poll=" + (poll ? "true\n" : "false\n") + R"lua(
local function target()
    if action=='overview' then return ts.Expedition.Overview end
    if action=='ship' then return ts.Selection.Object.Expedition end
end
local count=tonumber(ts.Expedition.ExpeditionCount)
if action=='check' then return 'Expedition count: '..tostring(count or 'unavailable') end
if poll then
    if action~='all' then
        local ok,returning=pcall(function() return target().ExpeditionShipReturning end)
        if ok and returning then return 'Returning' end
    end
    return 'Count '..tostring(count or -1)
end
if action=='all' then
    ts.Expedition.SetCheatEndExpeditions()
else
    local e=assert(target(),'Open the expedition overview or select its ship')
    assert(e.Guid and e.Guid~=0,'No expedition selected')
    assert(not target().ExpeditionShipReturning,'Ship is already returning')
    if action=='overview' then ts.Expedition.Overview.SetCheatEndExpedition()
    else ts.Selection.Object.Expedition.SetCheatEndExpedition() end
end
return 'Sent '..tostring(count or -1)
)lua", [](bool ok, const std::string& reply) {
        if (ok && reply.rfind("Sent ",0)==0) {
            expeditionBefore = atoi(reply.c_str()+5);
            checksLeft = 4;
        } else if (ok && reply.rfind("Count ",0)==0) {
            int after = atoi(reply.c_str()+6);
            if (after >= 0 && after < expeditionBefore) {
                expeditionStatus = "Expedition count fell from " + std::to_string(expeditionBefore) + " to " + std::to_string(after);
                checksLeft = 0;
                return;
            }
            if (--checksLeft <= 0) {
                expeditionStatus = "No change detected after 8 seconds. Check for a pending event or returning ship.";
                return;
            }
        } else {
            expeditionStatus = reply == "Returning" ? "Ship is returning." : reply;
            checksLeft = 0;
            return;
        }
        expeditionStatus = "Request sent. Waiting for the game to update...";
        expeditionCheckAt = GetTickCount64()+2000;
    });
}

void Menu::Tick()
{
    commands.tick();
    if (fleetCheckAt && commands.idle() && GetTickCount64() >= fleetCheckAt) checkFleetBuff();
    if (checksLeft && commands.idle() && GetTickCount64() >= expeditionCheckAt)
        expeditionRequest("poll");
}

static void readDiplomacySnapshot()
{
	std::ifstream file(curDir("diplomacy_snapshot.txt"));
	if (!file.is_open())
		return;
	std::string line;
	while (std::getline(file, line))
	{
		std::stringstream row(line);
		std::string kind;
		std::getline(row, kind, '|');
		if (kind == "TARGET")
		{
			std::string idText;
			std::getline(row, idText, '|');
			std::getline(row, diplomacyTargetName, '|');
			try { diplomacyTargetId = std::stoi(idText); }
			catch (...) { diplomacyTargetId = -1; }
		}
		else if (kind == "STATUS")
			std::getline(row, diplomacyStatus);
	}
}

static void requestDiplomacySnapshot()
{
	diplomacyTargetId = -1;
	diplomacyTargetName = "No selected opponent";
	diplomacyStatus = "Diplomacy query sent; waiting for Anno 1800.";
	std::string outputPath = curDir("diplomacy_snapshot.txt");
	for (std::string::size_type i = 0; i < outputPath.size(); ++i)
		if (outputPath[i] == '\\') outputPath[i] = '/';
	{
		std::ofstream clearFile(curDir("diplomacy_snapshot.txt"), std::ios::trunc);
		clearFile << "STATUS|Diplomacy query sent; waiting for Anno 1800.\n";
	}
	std::string script =
		"local f=io.open(\"" + outputPath + "\", \"w\")\n"
		"if f then\n"
		"  local selected=ts.Selection.Object\n"
		"  local function clean(v) if v==nil then return '' end return tostring(v):gsub('[|\\r\\n]', ' ') end\n"
		"  if selected~=nil and selected.Owner~=nil and selected.Owner~='' then\n"
		"    local owner=tonumber(selected.Owner)\n"
		"    local okName,name=pcall(function() return ts.Participants.GetParticipantName(owner) end)\n"
		"    if owner~=nil then\n"
		"      local targetName='Participant '..owner\n"
		"      if okName and name~=nil then targetName=clean(name) end\n"
		"      f:write('TARGET|'..owner..'|'..targetName..'\\n')\n"
		"    end\n"
		"    f:write('STATUS|Selected opponent identified. Reputation changes adjust the selected participant opinion toward you.')\n"
		"  else f:write('STATUS|Select an AI-owned island, ship, or building first.') end\n"
		"  f:close()\n"
		"end\n";
	sendCommand(script);
}

bool showModEditor = false;
static bool bES_active0;
static bool bES_active1;
static bool bES_active2;
static bool bES_active3;
static bool bES_active4;

static const char* items[] = { "18-Pounder Long Gun", "1801 Nights", "50 Shades of Gravy", "A Bottle of Champagne", "A Child's Letter", "A Dithyrambic Note From the Queen", "A Letter to Kahina", "A Letter to Kahina", "A Letter to Kahina", "A Letter to Kahina", "A Mighty Martial Law Declaration", "A Nice Cup Of Darjeeling", "A Note From the Queen", "A Remedy", "A Shimmering Stone", "A Study For Men", "A Vindication of Women's Rights", "Aaden Issack, World-Famous Enbesan Chef", "Abb�", "Absinthe", "Abus Gun", "Actor", "Adjustable Mannequin", "Admiral Haynes, Beholder of Far Horizons.", "Admiral Nadasky's Sabre", "Advanced Agricultural Textbook", "Advanced Fertiliser", "Advanced Industrial Toxin Filter", "Advanced Pyrphorian Calciner", "Advanced Sluice Gate", "Advanced Soil Sampler", "Advanced Trash Filter", "Advanced Umbilical Cable", "Advanced Weapons", "Aesop, the Fabled Storyteller", "Affiliated Anarchist", "Agriculturalist", "Airmail Stamp", "Airship Cargo Loader", "Airship Engine Mechanic", "Airship Logistician", "Airship Munitions Loader", "Airship Technician", "Akdamot Port Registry", "Albino Alligator", "Albino Fennec", "Albino Gorilla", "Alcohol Crate", "Alexander Hancock", "Algologist", "Alligator Gar", "Alonso's Blunted Bone Saw", "Alonso's Hand Drill", "Alonso's Tranquilizers", "Alpaca Wool", "Alpaca", "Altar of Uppsidaisi", "AlterN8 Current Generator", "Aluminium Profiles", "Amadi Ilga, Ketema's Chief Civil Engineer", "Amazing Fashion Designer", "Amelia Coleman, Expert Aviator", "Ammonia", "Ammonites", "Amnesty on Religious Symbology", "An Anarchist: A Self-Portrait", "An Essay on Birth Control", "An Old Medallion", "Anarchist's Bomb Pack", "Ancient Manifest", "Ancient Tabot of Waha Desher", "Angel Wings Lotus", "Angela Meg Iver, The Polyvalent", "Angelic Anthrax Vaccine", "Angler", "Angler", "Animal Figure", "Animal Nutritionist", "Anna Union, Engineer of Extravagant Steamers", "Anne Kenyatta, Special Needs Teacher", "Anne's Gramophone", "Anne's Message in A Bottle", "Anthony Anchovy, Salvager of Sunken Sumps", "Anti-Bourgeois Cocktail", "Anti-Bourgeois Gas Pipe", "Anti-Bourgeois Midnight Infusion", "Anti-Clerical Lecturer", "Antique Novel", "Antiseptics", "Antler Iggaak", "Apatosaurus", "Aquafarm Fish Eggs (Limited Use)", "Aquafarm Fish Eggs (Persistent)", "Arabesque Trinkets", "Arboriculturist", "Arborist", "Arch-Archbishop Archibald", "Archbishop Stipwick's Stiff-Lipped Curfew", "Arctic Fox", "Arctic Gas Expert", "Arctic Gas", "Arctic Science Reporter", "Arctic Wolf", "Arek Lisowski, the Architect", "Aristelia Bataille, of the Novelty Store", "Arksum Obelisk", "Armagnac Bottles", "Arnarunn the Seamless", "Arsonist", "Art and Craft Festival Poster", "Artful Inuit Hunter", "Arthur Ramshackle's Grand Reservoir Plans", "Artillerywoman", "Artur's Magnifying Glass", "Artur's Portfolio", "Aspirin Machine", "AssassiN8r", "Assembly Hall of Blissful Joy and Tireless Labour", "Assembly Line", "Associate Professor of Faculty", "Astute Dog-Breeder", "Atlantean Tablet", "Atlantean Wall", "Atole", "Atole", "Atole", "Audrey the Marine Archaeologist", "Augustan Forum", "Aureus Coins", "Authentic Ark of the Covenant", "Automatic Souvenir Kiosk", "Auxetophone", "Award-Winning Brewer", "Bag of Money", "Baiji", "Bait Specialist", "Baker", "Balance Plough", "Ball and Chain", "Ballast Cable", "Ballasted Diving Bell", "Balloon Fish", "Bank Holiday Decree", "Banker", "Banner of La Corona", "Banquet Chef", "Bar Shots", "Barbarossa's Bones", "Bartender", "Basic Agricultural Textbook", "Basic Fertiliser", "Bat-Eared Fennec", "Bauxite", "Bean Sifter", "Bear Fur", "Beard of the Year Award", "Bearded Vulture", "Beatific Bishopess", "Bechamel Converter", "Beef", "Beer", "Beeswax", "Bekonin, Spirit of Liberty", "Belinda San Pedro, Head of Arcade Acquisitions", "Bente Jorgensen's Perfectly Paid Vacations Act", "Bente's Rarefied Seedling", "Bente's Travel Journal", "Berkeley Meat Sunderer", "Bertie Pinkie-Toff's Edict of Elitism", "Beryl's Barrel", "Beryl's Fosterling", "Beryl's Mink Coat", "Beryl's Nail Clippers", "Bespoke Tailor", "Bicycle Repair Kit", "Big Alcohol Crate", "Big Anarchist's Bomb Pack", "Big Bag of Money", "Big Box of Dynamite", "Big MagN8", "Bilberry", "Billiard Tables", "Biniam's Floodgate", "Bird-of-Paradise", "Birdhouse", "Biscuits", "Bison", "Black Bear", "Black Caiman", "Black Flag", "Black Flag", "Black Jaguar", "Black Powder Fireworks", "Black Rhino", "Black Swallower", "Blending Tank", "Blobfish", "Blotherhithe's Fusing Machine", "Blown-Apart 12-Pounder", "Blue Skies Delivery Service", "Blue Skies Janitor", "Blue Skies Maid", "Blueprint For An Infeasibly Large Ocean Liner", "Boilermaker", "Bomb", "Bombins", "Bone Adze", "Book-Binding Frame", "Boreal Caribou", "Bosun", "Botanist", "Bottlenose Dolphin", "Bovine Ivory Ring", "Bow Of The Lnu", "Bow Saw", "Boy's Choir Flyer", "Brass", "Brasserie Patron Mertens", "Bread", "Brewmaster Bill", "Brickmaker", "Bricks", "Brilliant Fireworks", "Broadcast Relay Station", "Bronze Helmet", "Bronze Performance Medal", "Bronze Sword", "Brother Hilarius, Purveyor of Monastic Mixtures", "Brown Bear", "Brownbeard's Cutlass", "Bruiser", "Bruno Ironbright, Engineering Giant", "Br�n Dolmen", "Builder's Tools", "Bumm Brimmell, the Original Dandy", "Bureau of Worker-Owned Cooperatives", "Burner", "Burrstone", "Butcher", "Butterflies", "CTC Extinguisher", "CV and Cover Letter from 'Decorated General' Tutor", "CV and Cover Letter from 'Master Craftsman' Tutor", "CV and Cover Letter from 'Noble' Tutor", "Cabinet Maker", "Cabinet of Curiosities Pamphlet", "Cable-Backed Bow", "Cake Sale Flyer", "Calamari", "Calciner", "California Gull", "Calla Lily, Of The Desert Bloom", "Camellia Garden", "Camellia Garden", "Camellia Garden", "Camphor Wax", "Can Seamer", "Cane Saplings", "Canister Shot", "Canned Food", "Canner", "Cannoneer", "Canterbarry's Countryside Cruise Leaflet", "Caoutchouc Cable", "Caoutchouc Saplings", "Caoutchouc", "Capacious Waste Treatment Tank", "Caprice Ltd, The Monopoly On Local Construction", "Captain Felicity Phoenix, Back From the Grave.", "Captain Ibrahim", "Captain Kadijah", "Captain Moby, Old Dog of the Sea", "Captain Nineveh's Miraculous Lobster Trap", "Captain Richard Moses, Skipper of Schooners", "Captain Smith, Titan of the Sea.", "Captain of Marines", "Captains Of Industry, Vol IV", "Captains Of Industry, Vol XVI", "Captains Of Industry, Vol XXXI", "Caracal", "CarboN8r", "Careful Craftsman", "Caribou Meat", "Carpenter's Tools", "Carpenter", "Carpenter", "Carriage Wheel", "Cartographic Sketchbook", "Carved Stone Bear", "Cast Iron Stove", "Cast Mortar", "Cattle", "Cattle", "Cauldron of Fish Stew", "Cecilia the Coffeessieur", "Cellar Man", "Celluloid", "Cement", "Cemented Steel Shells", "Cementer", "Censored Books Act", "Ceramics", "Certificate of Industrial Standard", "Certificate of Inspection", "Chain Shots", "Champagne Taster", "Champagne", "Champak", "Chandler", "Chantelle the Charcutier", "Charcutier", "Charlotte the Chocoholic", "Chassis", "Cheetah", "Chef Michel", "Chemical Fertiliser", "Cherry Wood", "Chewing Gum", "Chewing Gum", "Chicken", "Chief George Doughty, Smouldering Hero", "Chief Superintendent Clifford", "Chimney Sweep Charter", "Chital", "Chocolate", "Chocolatier", "Chronicles of Enbesa", "Chronicles of Enbesa", "Chronicles of Enbesa", "Chronicles of Enbesa", "Chronometrist Chiara", "Church Tax Law", "Cigar Afficionado", "Cigars", "Cinnamon", "Circular Rip Saw", "Circular Saw", "Citrus", "City Map Act", "Clay Kudlik", "Clay Pipes", "Clay", "Cliffside Map", "Clockmaker", "Coal Burner Advertisement", "Coal Permit", "Coal", "Coastal Dredge", "Coastal Leopard", "Cobbler's Last", "Cocoa Beans", "Cocoa", "Coconut Oil", "Coconut Palm", "Coelacanth", "Coffee Beans", "Coffee Beans", "Coffee Sommelier", "Coffee", "Cognac", "Coins", "Coke", "Cola Mola Wola Machine", "Collection Of Lost Expedition Relics", "Collegiate Bill", "Colonel Barzagli", "Coloured Fireworks", "Colourful Textiles", "Combustion Chemist", "Comedian", "Commmodore Stephen Drake, The Besieger.", "Commodore's Medal", "Common Reed", "Communal Garden", "Concierge", "Condor", "Confectioner", "Confessor of the Burgeois", "Congrave Rocket", "Constable Chaos", "Contraception Regulation", "Controllable-Pitch Propeller", "Conveyor", "Copper Distiller", "Copper Ring", "Copper", "Copperplate Printer", "Corn Seeds", "Corn", "Cosmo Castelli, Agronomic Trailblazer", "Costume Designer", "Costumes", "Cotton Fabric", "Cotton Seeds", "Cotton", "Court of Laws", "Court-Sealed Map", "Craft Beer To Takeaway", "Crate of Convulsing Bait", "Crimbles Choral Society Poster", "Criminal Esoterica", "Cristobal Taffeta, The Trendsetter", "Critically-Acclaimed Tragedian", "Crocodile", "Cropper", "Curly-Hair Tarantula", "Cursed Mummy of Cabot", "Cyanide", "Damaged Statue", "Dandelion", "Daring Scuba Diver", "Dario the Mechanical Engineer", "Dean, the Dean of Deansville University", "Decaying Mummy", "DeciN8r", "Decreased Alcohol Tax Act", "Decreased Alcohol Tax Bylaws", "Dedicated Airship Hoist", "Deep Blue Ship Blueprints", "Deep-Sea Dragonfish", "Deke's Indispensible Dockyard Crate", "Delicatesseur", "Delores the Diplomat", "Demijohn of Milk", "Democratically Elected Minister", "Demonstration Ban", "Dennis Brammen, the Food Critic", "Depleted Treasure Chest", "Diamond", "Diary of Mekdem's Guard", "Dietary Advice", "Digger", "Dionysian Mosaic", "Dire Wolf", "Distiller", "Diver", "Djimon, the Melancholic Expatriate", "Dockyard Tool System", "Dockyard Toolbox", "Dockyard Toolchest", "Dog Fox", "Dog-Breeder", "Domestic Cat", "Domestic Dog", "Domestic Pig", "DomiN8r", "Donkey", "Double Canister Shot", "Double Iron Grillwork", "Double Redundancy", "Dr. Ali Al-Zahir, the Botanical Director", "Dr. Maurice Slim, Former Head of Promise Trust", "Dr. Mercier's Anarchy Poster", "Dr. Mercier's Feverishly Federating Flag of the Free", "Dr. Salvador", "Dr. ��igo Flores", "Drae von Gast", "Drakkar Carving", "Draughtswoman", "Dredger", "Dressmaker", "Drew Durnil, the Speculative Historian", "Dried Meat", "Drift Net", "Driftwood Baleen Boat", "Driftwood Iggaak", "Drill", "Driller", "Drip Coffee Pot", "Dromedary", "Druid's Sickle", "Drum of Selamawi", "Drunken Dave's Distillery Dive Leaflet", "Dubious Treasure Map", "Dubious Treasure Map", "Dunnite Shells", "Dusky Dolphin", "Dynamic Loudspeaker", "Dynamite", "Dynamite", "Dynamite", "Dynamo", "Eagerly's Every-Fifth-Day-a-Half-Day Act", "Eagle of the Sceptre of Capon", "Eagle", "Early Closure Act", "Eastern Elephant", "Eastern Giant Snail", "Eastern Water Buffalo", "Echo Sounder", "Eduardo Bernal, the Father of Public Relations", "Eduardo the Expert Broker", "Edvard's Judicial Sentencing", "Elder Selassy'e", "Elderberry", "Electric Cable", "Electric Cables", "Elephant", "Elevator", "Elite Airship Gunner", "Elk", "Ella Golden, The Anarchist Luminary", "Elliot Blitz, the Security Engineer", "Elmer's Electric Oven", "Emperor Scorpion", "Enbesa's Bronze Age (Notes)", "Enbesa's Silver Age (Notes)", "Enbesan Animal Nutritionist", "Enbesan Bishop", "Enbesan Book-Binding Kit", "Enbesan Envoy", "Enbesan Fire Tamer", "Enbesan Wolf", "Encyclopaedia Universalis Vol. IV", "Endangered Butterflies", "Ensign", "Enthusiast Cook", "Entremetier", "Ermenegilda Di Mercante, Purveyor of Tall Ships.", "Ernest the Educator", "Eshe, the Eager Enbesan Entrepreneur", "Espeletia", "Essays on the Freedom to Love", "Ethanol", "Evangeliser's Tracts", "Evening Curfew", "Evil ExsanguiN8r", "Exchange Rate Increase", "Excommunication Act", "Exhaust Blower", "Expert Agricultural Textbook", "Expert Grazer", "Expert Hunter", "Expert Planter", "Exporter of Goods", "Extended Schooling Act", "ExtermiN8r", "Extra Ore Extractor", "Extra Virgin Oily Sucker", "Extractor of Ore-someness", "Extremely Loud Bell", "Eyeleting Machine", "Fabulous Feed Yard", "Factory Overcrowding Regulations", "Factory Regulations", "Fake Fur Frame Loom", "False Killer Whale", "Fans", "Fat Chunk Candle Maker", "Fedora", "Feed Yard", "Fellow", "Felt", "Fennec", "Feras Alsarami, the Persuader", "Ferhat the Experienced Builder", "Fernando de Faro, Coffee-Lover and All-Round Cad", "Fertiliser", "Field Marshall Matravers, Conductor of Armies.", "Filaments", "Film Reel", "Fine Cake Decorator", "Fine Couturier", "Fine Curing Chamber", "Fine Feed Yard", "Fine Fishing Net", "Fine Handheld Power Auger", "Fine Spyglass", "Fine Steel Hull", "Fine Wooden Hull", "Finery", "Fire Chief Mills", "Fire Extinguishers", "Fire Prevention Directive", "Fire Safety Poster", "Firefly Squid", "First-Rate Sapper", "Fish Oil", "Fish Stew", "Fish", "Fizgig's Fabulous Fireproofing Failsafe", "Fjordbuster Mk. VI Propulsion Array", "Flame Hose", "Flame Thrower", "Flamingo", "Flour", "Flower Girl", "Foam Extinguisher", "Fodder Supplements", "Foghorn", "Folk Tales", "Fool", "Footman", "Fore-and-Aft Rig Sails", "Forester Seed Collection (Limited Use)", "Forester Seed Collection (Persistent)", "Forester", "Forged Steel Shells", "ForkTuN8 Mk.1", "ForkTuN8 Mk.2", "ForkTuN8 Mk.3 - Very ForktuN8 Indeed", "Former Corsair", "Former Pirate", "Former Pyrphorian Whizz", "Foxglove", "Franck von Lewenstein, Warmest of Hosts", "Fran�ois Strindberg, Crown Jeweller", "Fran�ois Thorne, The Industrial Reinforcer", "Free Press Act", "Freedom For All Poster", "Freedom of Association Act", "Freedom of Faith Act", "Freight Elevator", "Fried Plantains", "Frozen Woolly Mammoth", "Fuel", "Fuel", "Fuel", "Fuel", "Fur Coats", "Furrow Plough", "Furs", "Gantry Crane", "Gantry Repair Crane", "Gasparov's Chest of Shame", "Geckos", "Gelada", "Gelatier", "General Ewing Thomson, Planter of Flags.", "General Foreman", "Generous Cheese Board", "Generous Innkeeper", "Gennaro Garibaldi, Chocolatier by Royal Appointment", "Gentian Garden", "Gentian Garden", "Gentian Garden", "George Smith's Statute of Universal Collaboration", "George's Ear Trumpet", "George's Police Badge", "George's Sewing Machine", "Georgina Duffy, The Call your Bluffy.", "Gerhard Fuchs, of the Patent Eyeglass.", "Germ Resistant Soap", "Get Rich Quick Vol I: Pestilential Profit", "Get Rich Quick Vol II: What Shape is a Banana Anyway?", "Get Rich Quick Vol III: Pretty Polyculture", "Get Rich Quick Vol IV: The Wasteland", "Get Rich Quick Vol IX: Paid To Perform", "Get Rich Quick Vol V: The Geppetto Gambit", "Get Rich Quick Vol VI: Night Moves", "Get Rich Quick Vol VII: Automation Nation", "Get Rich Quick Vol VIII: Backlogs On The Fire", "Ghebbi Diorama", "Giant Deer", "Giant Water Lily", "Gideon Small, Guru of Pirate Gunboats", "Giorgis, the Eminent Hymnodist", "Giraffe", "Glass Blower", "Glass Maker", "Glass", "Glassblower", "Glory of Kings", "Glossy Black Cockatoo", "Gl�gg Splurger", "Goat Meat", "Goat Milk", "Goat", "Goblin Shark", "Goidelic Stone Circle", "Goidelic Stone Knot", "Gold Ore", "Gold Performance Medal", "Gold", "Golden Harvester From The Future", "Golden War Helm", "Goldsmith Gilbert", "Goods Duties Reduction Act", "Goose Feathers", "Gordon the Master Grocer", "Gorilla", "Goulash", "Governess", "Grain Seeds", "Grain", "Gramophones", "Gramophonist", "Grand Trading Charter", "Grandiloquent Copper Distiller", "Grape Vines", "Grapes", "Grapeshot Cast Mortar", "Grave Human Skull", "Graveyard Relocation Measures", "Great Auk", "Great Star Coral", "Great White Flag", "Great White Shark", "Greedy Mitts", "Greek Fire", "Green Turtle", "Green's Law to Postpone The Apocalypse", "Grey Crowned Crane", "Grey Wolf", "Grigor the Geologist", "Gritty Gas Extractor", "Grocer", "Grower", "Grubby Hands", "Guayacan de Manizales", "Guide", "Gungurru", "Gunner", "Gunsmith", "Gyroscopic Gold Panner", "Gyroscopic Torpedo", "HMS Hades Replica", "Haha, you're dead meat", "Half-Frozen Rats", "Hall of Collective Property", "Hall of Mutualist Ideologies", "Hand-Blown Grenade", "Hand-Pollination Method", "Handicrafter", "Handler", "Hans Eichendorf, A Wholesale Success", "Hans Gun", "Hans Klein, Old Grandfather Time", "Happy Homesteader", "Harker's Electric Treadle Lathe", "Harlow Family Heirloom", "Harlow Family Ring", "Harvest Fayre Flyer", "Harvester", "Hat Maker", "Hatter", "Headmistress", "Headteacher's Charter", "Heat Activated CTC Grenade", "Heat Exchanger", "Heated Jacket Of Pouchiness", "Heavy Coal Permit", "Heavy Drill", "Hedge Maze", "Hedge Maze", "Hedge Maze", "Heimskringla", "Helical Planer", "Helium Expert", "Helium", "Helmet Jellyfish", "Hemp", "Henri Zanchi, Man of Steel", "Herbal Hygienist", "Herbarium", "Herbs", "Herdsman", "Herv� Savonne, Suppressor of Grime", "Hevea Tree", "Hibiscus Garden", "Hibiscus Garden", "Hibiscus Garden", "Hibiscus Petals", "Hibiscus Tea", "Hide Scraper", "Hieromonk Bede's Cheeky Little Tithe Law", "High Fees Law", "High-Powered Scope", "Hilarious Helium Party Balloon Pump", "Hippopotamus", "Historical Preservation Act", "Hive Smoker", "Hobby Diver", "Hogarth the Harbourmaster, Veteran Of Trelawney", "Hollow-Tree Drum", "Holy Moly", "Hop Seeds", "Hops", "Hor Statue", "Horse", "Horticulturalist Hermann", "Hot Sauce", "House Doctor", "Housemaid", "Huge Alcohol Crate", "Huge Bag of Money", "Human IncarN8 Nr. 9", "Huskies", "Husky Sleds", "Hybrid Cane Saplings", "Hybrid Caoutchouc Saplings", "Hybrid Cocoa Beans", "Hybrid Coffee Beans", "Hybrid Corn Seeds", "Hybrid Cotton Seeds", "Hybrid Grain Seeds", "Hybrid Grape Vines", "Hybrid Hop Seeds", "Hybrid Oyster Spawn", "Hybrid Plantain Saplings", "Hybrid Potato Sprouts", "Hybrid Red Pepper Seeds", "Hybrid Tobacco Seeds", "Hydraulic Crane", "Hydraulic Repair Crane", "Hydroelectric Wheel", "Hydrostatic Torpedo", "Ice Cream", "Ice Maker", "Iconography of the Human Mind", "Idol of Hueyaca", "Igluit", "Iguaca", "Illuminated Manuscript", "Illuminated Script", "Illustrious Gemologist", "Impala", "Imperial Eagle Mosaic", "Imperial Figurehead", "Imperial Zebra", "ImpersoN8r Nr. 531", "Import Tax Reduction Act", "Incendiary Grenades", "Incendiary Grenades", "Incendiary", "Indigo Dye", "IndiscrimiN8r", "Industrial Binding Machine", "Industrial Chemist", "Industrial Lubricant", "Industrial Thresher", "Industrial Toxin Filter", "Industrious Embroidress", "Inflammable Concoction", "Influence", "Inma's International Trade Fair Billboard", "Inspector", "Interspecies Grafting", "Intoxicator", "Intricate Baked Mud Tile", "Inuinnaq Case", "Inuit Hunter", "Inuit Seamster", "Inunnguaq Inuksuk", "Iris Garden", "Iris Garden", "Iris Garden", "Iron Factory Bell", "Iron Founder", "Iron Grillwork", "Iron Helm", "Iron Oven", "Iron Shield", "Iron Sword", "Iron and Glass Grillwork", "Iron", "Island Charter", "Itsuko the International Exporter", "Ivory Gull", "Ivory Iggaak", "Ivory Kudlik", "Jaafan the Cruise Impresario", "Jade Pearl", "Jaguar", "Jakob Sokow, The Charitable Banker", "Jalea", "Jam", "Jar of Worms", "Jean's Little Helper", "Jellyfish", "Jerusalem Sage", "Jet Propeller � Cyclone", "Jet Propeller � Hurricane", "Jet Propeller � Squall", "Jeweller", "Jewellery", "Jittery Pyromaniac", "Johan the Inventor", "Joiner", "Jorgensen Trust Manifesto", "Joseph Beaumont, Historic Society Founder", "Journal of Common Thought", "Journal of Popular Thought", "Juanita the Mummy", "Jukebox", "J�rg von Malching, Augur of the Auric", "J�rmungandr's Lair", "Kaldi, Infuser Of Teas", "Kantyi of the Quinoa", "Kaputaq Awl", "Ketema's Cousin", "Ketema's Industrial Kiln", "Khadija Tsegaye, Angereb's Market Master", "Kidusi Anitoni Port Registry", "Kidusi Church Diorama", "Kiln Keeper", "King Wag's Last Testament", "Kingfisher", "Kiosk of Flighty Fortunes", "Kitchen Help", "Knitter", "Kolponomos", "Krapotkin, Evolutionist of Kindness", "Kyria's Old Diary", "La Condesa Del Amor's Majestic Dance Billboard", "La Tribune Libre", "Lacquer", "Lader", "Lady Banes, Proponent of Protectionism.", "Lady Cerebellum's Ickle Bickle Classrooms Charter", "Lady Dumbedown's Colossal Class Size Charter", "Lady Hunt's Advice on Being A Patient Spouse", "Lady Hunt's Order of Silence", "Lady Jane Smythe, Queen of Haute Couture", "Lady Lu, the Redeemed Pirate", "Lake Orangutan", "Lalla Mazigh, Merchant of a Free Market", "Lamie The Wistful Pirate", "Landscape Planner", "Lanterns", "Lapidary", "Large Communal Garden", "Large Looting Net", "Lateen Style Sails", "Lax Water Treatment Law", "Le Tocsin", "Leading Electrical Engineer", "Leather Boots", "Lector", "Lecturer", "Leghold Trap", "Lemonade", "Lender", "Length of Rope", "Lens Designer", "Letter of Immunity", "Letter of Marque", "Light Bulbs", "Lily Garden", "Lily Garden", "Lily Garden", "Lily the Fashion Designer", "Line Fisherman", "Lineman", "Lineman", "Linen", "Linseed", "Lion of Selamawi", "Lion's Mane Jellyfish", "Lion", "Lionfish", "Little MagN8", "Livestock Farmer", "Lobster", "Lobsterman", "Local Mail", "Local Stamp", "Long Range Bottom Trawl", "Lord Farquahar's Alcohol Tax Amendment", "Lord Footprint's Gargantuan Smokestack Act", "Lord High Admiral Nadasky, The Astute.", "Lord Stringer's Stringent Usury Laws", "Lord Wainthrop's Booze Taxationations Most Severe!", "Lost Expedition Scrap", "Louis P. Hecate, Arm-Puncturing Pioneer", "Lovelyman's Grinding Machine", "Loving Cattleherd", "Lucius' Long-Lost Doctrine of the Faith", "Luggage Size Regulations", "Lumberjack", "Lungnibbel Ring", "Machinist", "Mad Mary, Dynamite Enthusiast", "Mad Monkey's Incisor", "Madame Blanc, Ma�tre d'h�tel", "Madame Kahina's Executive Tourism Drive", "Magan, the Master Craftsman", "Magnetist", "Magnifying Glass", "Magnifying Glasses", "Mai Kalan, Descryer Of Brilliant Jewels", "Maimer of Mustelids", "Major Cyclideon Exhibition: Literature", "Major Cyclideon Exhibition: Science", "Major Income Tax Amendment", "Major Tourism Campaign", "Malching's Back-to-Back Itinerary for Serfs", "Malt", "Mandatory Mass Law", "Manta Ray", "Map Provided By Imperial Sailors", "Map Taken from an Insurance Report", "Map from a Recent Shipwreck", "Map of Ancient Ruins", "Map of Isabel Sarmento's Emergency Vault", "Map of Old Nate's Prototype Airship Crash Site", "Map of Sile'Amidos", "Map of Vicente Silva's Sunken Ship-of-the-Line", "Map of Willie Wibblesock's Wondrous Stash", "Map of a Barrier Reef", "Map of a Coral Garden", "Map of a Domestic Skirmish", "Map of a Forgotten Wreck", "Map of a Ghost Ship Sighting", "Map of a Huddlesome Bay Trading Post", "Map of a Kelp Forest", "Map of a Lost Shepherds' Camp", "Map of a Lost Temple", "Map of a Rebel Incursion", "Map of a Remote Trading Post", "Map of a Seagrass Meadow", "Map of a Seal Feeding Ground", "Map of a Sunken City", "Map of a Sunken Estate", "Map of a Sunken La Corona Clipper", "Map of a Sunken Rebel Supply Ship", "Map of a Sunken Royal Clipper", "Map of a Trelawney Skirmish", "Map of an Abandoned Inuit Village", "Map of an Abyssal Zone", "Map of an Ancient Naval Battlefield", "Map of an Ancient Outpost", "Map of an Arctic Basin", "Map of an Inuit Dispute", "Map of an Oceanic Trench", "Map of an Underwater Pyramid", "Marcel Forcas, Celebrity Chef", "Marco de la Mocha, Crusher of Beans", "Maria Maravilla", "Maria Pizarro, Maker of Pirate Monitors", "Mariana the Master Stylist", "Marie-Antoine, P�tissier Royale", "Marie-Louise Car�me, Chef de Cuisine", "Marigold Garden", "Marigold Garden", "Marigold Garden", "Marine Biologist", "Marine Biologist", "Mark van der Mark, Breeder of Shepherd Dogs", "Marsh-Mallow", "Mason", "Massive MagN8", "Master Confectioner", "Master Craftsman Franke", "Master Craftsman Morris", "Master of the Forges", "Masu Masu's Trinket", "Masu's Mapamundi", "Mate", "Mathematician", "Mathilde the Parrot", "Maxime Graves, Delicatesseur Extraordinaire", "Maxime Renard the One-Man Show", "Meadow Sage", "Meaningless Bling", "Meat Guillotine", "Mechanic", "Mechanical Drill", "Mechanical Loom", "Mechanical Panner", "Mechanised Glass Blower", "Medal-Winning Producer", "Medicine", "Medium Looting Net", "Megalodon's Abyss", "Megaphone", "Melancholic Artisan", "Melinite Shells", "Melting Point Apparatus", "Menhirs", "Merchant", "Mercier's Cookbook", "Mercier's Manifesto of the Free", "Mercier's Megaphone", "Mercier's Separate Church and State Clause", "Mercury Thermometer", "Mesoan Calendar", "Mesoan Glyphs", "Mesoan Harbour", "Mesoan House", "Mesoan Temple", "Metaxya Fern", "Mezcal", "Mezoan Horn Cone", "Micaela the Mining Engineer", "Mickleton's Hydraulic Compacting Press", "Microbiologist", "Midnight Curfew", "Midshipman", "Miles the Master Butler", "Military Logistician", "Milk", "Millicent's Manifesto of the Suffragette", "Milliner", "Millstone", "Mined Quartz", "Miner", "Mineralogist", "Minerals", "Minimum Schooling Act", "Minimum Working Age 6 Act", "Minimum Working Age 8 Act", "Minor Cyclideon Exhibition: Agriculture", "Minor Cyclideon Exhibition: Industry", "Minor Income Tax Amendment", "Minor Tourism Campaign", "Miraculous Steel Plough", "Miserable Max's Brutal Tax Legislation", "Miss Jorgensen's Exemplary School-to-16 Proposal", "Miss Rodriguez, the Conservationist", "Mixer", "Mme. Elise The Nose Bouquet", "Moderate Alcohol Tax", "Moderation Act", "Modern Ship Tools", "Modiste", "Mole Master", "Monkey-Tooth Amulet", "Moon Orchid", "Moon Pool Diving Bell", "Moonshiner", "Mordant Conservative Playwright", "Morning Glory", "Mortar", "Morticromicron", "Mosasaurus Fossil", "Mosquito Net", "Mother and Child Figure", "Mother of Pearls", "Mother-In-Law's Tongue", "Motor", "Moulder", "Mountain Nyala", "Mr. Bertram, Hotel Manager", "Mr. Garrick, Founder of the Entrepreneur Gentlemen's Club", "Mr. Slippery's Splendiferous Sewage Proposal", "Mr. Swell, the Hydrodynamist", "Mrs. Beetle's Repulsive Law on Pestilence", "Mrs. Brown the Cultivator", "Mrs. Mayson, The Very Good Housekeeper", "Mrs. O'Mara's Marvellous Tax Relief Regulations", "Ms. Amelia's Essential Prohibition Measures", "Mssr. Fontaine's Street Signage Solution", "Mud Bricks", "Mulatu, the Musical Maestro", "Mulcher M1897", "Mullivann's Multi-Shot Mortar", "Multiple Expansion Steam Engine", "Mummy Bandages", "Music Box", "Musk Ox", "Mystery Vending Box", "N.8.D.A.R", "Naaqtuuq the Sled-Builder", "Nadasky's Journal (Incomplete)", "Nadasky's Journal (Near Complete)", "Nadasky's Journal", "Nadasky's Medal", "Nadia the Spotter", "Nandu Feathers", "Nandu Leather", "Narwhal", "Nate's Darling Kettle", "Nate's Experimental Illuminations", "Nate's Magically Morphomatic Rockets", "Naval Architect", "Nazcan Tomb", "Neanderthal Skeleton", "Net Trap", "New World Science Reporter", "Nice Scrap", "Night Pollution By-Law", "Night and Day Pollution By-Law", "Non-Functional Sea Mine", "Noon Closure Act", "Norfolk Kaka", "Nurse", "Nuyakpak", "Ocean Plotting Sheet of the Southern Hemisphere", "Oceanic Dredge", "Oil Lamps", "Oil", "Oily Sucker", "Oily Super-Sucker", "Old Factory Bell", "Olympian Temple Remains", "On Civil Disobedience", "On the Inferior Nature of Women", "One-Man-Band Billboard", "One-Turn Screw Propeller", "Optician", "Optimised Automatic Loom", "Optimized Pruning", "Optometrist Otto", "Orangutan", "Orca", "Orchid", "Ore Extractor", "Orichalcum Statue", "Oriel's Automatic Blowing Machine", "Oriental Cherry", "Oriental Fireworks", "Oriental Tassel Fern", "Original Vanity Screen Advertisement", "Ornate Candles", "Orvette Charles, of The Royal Society of Oceanographers.", "Oryxe", "Ostrich", "Outdoor Cook", "Outdoorsy Grill", "Ox", "Oxford Electrical Bell", "Oyster Spawn", "Painted Mask", "Painted Stones", "Palm Tree", "Pantry Chef", "Pantry Maid", "Papal Paper of Prenatal Preservation", "Paper", "Papyrus", "Parish Tax Law", "Park Ranger", "Parkas", "Parrot", "Particularly Pull-y Pulley", "Pastry Chef", "Pastry Cook", "Patent Steel Seed Drill", "Pater Dekama", "Patriarch Grigor's Calendar of Holy Days", "Patriarch Matteos X", "Patriarchy, the Root of Class Struggle", "Paul Poiret, Shocking Fashion Designer", "Peacock", "Pearl Diver", "Pearls", "Peddler", "Pedologist", "Pedro, Captain of the Panama", "Pelican", "Pemmican", "Penicillin", "Penny Farthings", "People's Jury Hall", "Peppermint", "Perfumes", "Perfumier Prunella", "Perry's Giant Sunburst", "Pertwee's Turbo Generator", "Pes�os", "Peter Flinders, Conservator of Artefacts", "Petra Piper, Fashioner of Pirate Frigates", "Phoenix Egg", "Phosphorus Dissipation Recipe", "Physicist", "Piano Concerto Billboard", "Picker", "Pietro Jonah Proud, The Philosopher of the Public Good", "Pigeon", "Pigments", "Pigs", "Pillar Coral", "Pilot", "Pink River Dolphin", "Pink Sugarbush", "Pirate Captain's Black Flag", "Pirujaqarvik Inuksuk", "Pititsi", "Planer", "Plantain Saplings", "Plantains", "Plate Heat Exchanger", "Ploughman", "Poacher", "Pocket Watches", "Poetry Subscription", "Polar Bear", "Police Equipment", "Political Club Dissolution Order", "Polyglot Scholar Rahim", "Pommel of the Sceptre of Capon", "Ponchos", "Pope Lucius I, The Rejuvenator", "Poppinjay's Pulleyed Patcher-Upper", "Poppy", "Popular People's Court", "Port Dealer", "Porthampton Mass Conveyor", "Postal Banker", "Poster of the Leader", "Potager", "Potato Sprouts", "Potatoes", "Potholes Decree", "Potter's Wheel", "Power Loom", "Practised Inuit Seamster", "Precious Royal Jewellery", "Precision Horologist", "Prickly Sea-Devil", "Pride of Madeira", "Priest", "Primitive Fabrics", "Printing Press", "Proclamation of Knighthood", "Prof. Iwa Ebashi, Pioneer of the Radioactive", "Prof. Ram Devi, The Bundle of Energy", "Professor Razzaq", "Prospector Of Auspiciousness", "Prospector", "Prosperity Contract", "Protoceratops Eggs", "Prototype Torpedo", "Public Campaign: Eat those Proteins!", "Publican", "Puma", "Punctilious Physician", "Purple Pitcher Plant", "Purple Saxifrage", "Pygmy Hedgehog", "Pygmy Killer Whale", "Pyrite Crystals", "Pyrphorian Calciner", "Pyrphorian Flame Thrower", "Pyrphorian Machine Instructions", "P�tissier Patrice", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "QI_Treasure_Dummy", "Qajak", "Qing's Eyeglasses", "Qing's Volume of Poetry", "Quality Cane Saplings", "Quality Caoutchouc Saplings", "Quality Chocolatier", "Quality Cocoa Beans", "Quality Coffee Beans", "Quality Corn Seeds", "Quality Cotton Seeds", "Quality Grain Seeds", "Quality Grape Vines", "Quality Hop Seeds", "Quality Oyster Spawn", "Quality Plantain Saplings", "Quality Potato Sprouts", "Quality Red Pepper Seeds", "Quality Tobacco Seeds", "Quarry Foreman", "Quarryman", "Quartz Crystals", "Quartz Sand", "Queen of the Andes", "Queen's Birthday Decree", "Queenby Apiary Suit", "Quipu", "Rabies Vaccine", "RacioN8d Super Spinner", "Radiator", "Railroad Crane", "Railway Repair Crane", "Rare Artifacts Pamphlet", "Rats", "Re-Rendering", "Rear Admiral Richard B. Sharpe, The Eagle-Eyed", "Recipe Archivist", "Recycling Expert", "Recycling Specialist", "Red Deer", "Red Fox", "Red Pepper Seeds", "Red Peppers", "Red Tiger Lotus", "Red White Petunia Garden", "Red White Petunia Garden", "Red White Petunia Garden", "Refined Fertiliser", "Refined Fodder Supplements", "Refined Industrial Toxin Filter", "Refined Water Distiller", "Refiner", "RefridgerN8r", "Regal Gold Ring", "Regional Mail", "Register of the IXth Regiment", "Registration Confirmation: Stage One", "Registration Confirmation: Stage Three", "Registration Confirmation: Stage Two", "Reinforced Bulkhead", "Reinforced Concrete", "Religious Schooling Charter", "Renowned Excavator", "Repairman", "Researcher's Old Map", "Resin", "Respected Oenologist", "Reverberatory Furnace", "Rhododendron", "Richardson's Log", "Right of Protest Act", "Ringed Seal", "Rioter Amesty Law", "Rioter Immunity Act", "Roaster", "Rocket Barrage", "Rocket Salvo", "Rod of the Sceptre of Capon", "Rodrigo the Ranchero", "Rohit Bhargava, the Naval Architect", "Royal Airship Stamp Mimic", "Royal Crown", "Royal Letter of Immunity", "Royal Letter of Marque", "Royal Letter", "Royal Palm", "Royal Trading Charter", "Rudimentary Necklace", "Rugged Outdoor Cook", "Rum Blender", "Rum Runner", "Rum", "Rusty Sestertius", "R�is", "Sabbath Repeal Law", "Sacred Blue Lily", "Safer Roofs Fund", "Safety Elevator", "Sailor", "Sails", "Saint D'Artois, Vision of the Valley", "Sakku", "Sales Clerk", "Salima the Shipping Operator", "Salt", "Saltpetre", "Salvador, the Stalwart", "Sanctuary of Hellebore", "Sandro the Nature Chef", "Sanga Cow", "Santillana Cave Painting", "Saponification Tax", "Sarah Bartok, The Golden Voice", "Sausages", "Savvy Customs Officer", "Scammer", "Scara the Marine Biologist", "Schnapps", "School Discipline Charter", "Schoolteacher", "Science Whizz", "Scooter", "Scrap", "Scrap", "Sea Heart Liana", "Sea Mine", "Sea Thrift", "Sea-lavender", "Seafood Stew", "Seagull", "Seahorses", "Seal Skin", "Seamstress", "Seasoned Salter", "Secularised Bylaws", "Seraphim Papadikas, The Window Dresser", "Serendipitous Tombola of Inexplicable Curiosity", "Sergeant", "Sergeant", "Sewing Machines", "Sewing Threads", "Sgt. Nicolas Gabriel, the Over-Achiever", "Shampoo", "Sharp Sled Builder", "Shayi Shaah, Tea House Empress", "Sheep", "Sheet Music Anno 1404", "Sheet Music Anno 1701", "Sheet Music Anno 1800", "Sheet Music Anno 2070", "Sheet Music Anno 2205", "Shepherd", "Shih Yang, Sirer of Pirate Ships-of-the-Line", "Shiny Pearls", "Ship Builder", "Ship Piston Engine", "Ship Tool Chest", "Ship Tool Trolley", "Ship Toolbox", "Ship Tools", "Ship Turbine", "Ship's Chaplain", "Shipper", "Shipwrecked Captain's Map", "Shroud of the Great King", "Silken Fabrics", "Silva's Tortilla", "Silver Amalgam", "Silver Bars", "Silver Coins", "Silver Helmet", "Silver Necklace", "Silver Ore", "Silver Performance Medal", "Silver Ring", "Silver Shield", "Silver Sword", "Silverback Gorilla", "Simmons Electrifying Elevator", "Simon Sarmento's Sword", "Singh's Steel Double-Hull", "Sir Archie's Royal Minty Printy Thingy", "Sir Charles Rafferty, Metropolitan Commissioner", "Sir Lewis Brindley, the Chemist", "Sir Milfoy Credenza-Belfry-Guscott, HM Ship Architect", "Slave Owner's Ledger", "Sled Builder", "Sleds", "Sleeping Bags", "Slinky Sinistra, Warlock of Pyrphorian Warships", "Sluggish Surge-Wheel", "Slurry Pit", "Slurry Tank", "Small Alcohol Tax", "Small Looting Net", "Smoke Detector", "Snow Gum", "Soap Maker", "Soap", "Soapstone Kudlik", "Soccer Balls", "Soda-Acid Extinguisher", "Soft Drink Seller", "Soil Sampler", "Sole-Searcher's Stitcher", "Sommelier Raymond", "Song of Ilion", "Song of Odysseus", "Sophisticated Slurry Lagoon", "Sous-Chef", "Southern Gull", "Souvenir Seller", "Souvenirs", "Spare Wheel", "Sparky", "Spartan Schooling Charter", "Spear of Selamawi", "Spear of Selamawi", "Special Scrap", "Spectacle-Maker", "Spectacled Bear", "Spectacles", "Sperm Whale", "Spice Master", "Spiced Flour", "Spices", "Spitting Cobra", "Spoondrift � Nathaniel's Pressurised Diving Bell", "Sports Gondola", "Spotted Dolphin", "Spotted Hyena", "Square Rig", "Staghorn Coral", "Stainless Hydroelectric Wheel", "Standard Pirate Flag", "Star Jasmine", "Statue of Anubis", "Statue of Enesidaone", "Statue of a Jade Dragon", "Statutory Night Work Act", "Statutory Twelve Hour Day Act", "Steam Carriages", "Steam Engineer", "Steam Motors", "Steam Powered Brewing Machine", "Steam Turbine", "Steel Beams", "Steel Moulds", "Steel", "Steely-Eyed Steelsmith", "Stegosaurus", "Steven MacLeod, Geological Surveyor", "Steward", "Sticky Shiny Claws", "Stilton Snood, Purveyor of Pyrphorian Monitors", "Stone Statue", "Stop Gate", "Store Greeter", "Stork", "Strange Serum", "Strange Talisman", "Striking Terracotta Figure", "Strongarm's Disappearing Gun", "Subalpine Fir", "Submarine Oscillator", "SubordiN8 Nr. 360", "Sugar Cane", "Sugar", "Summit of Atlantis", "Sunday Best Law", "Sunday Roast", "Superintendent", "Superphosphate Fertiliser", "Susannah Brightwoman, A Glimmer In The Darkness", "Susannah the Steam Engineer", "Suspended Frosted Glass Grenade", "Suspicia Slyhood, Begetter of Pyrphorian Battle Cruisers", "Swan", "Swift", "Swordfish", "Synthetic Chemist", "S�mundar Edda", "T-Rex", "TNT Bomb", "Taboo Books Act", "Tailor", "Tailored Suits", "Takal's Necklace", "Taliriktug The Husky-Voiced", "Tallow", "Tambacto Diorama", "Tanner", "Tapestries", "Tara Brooch", "Tarnished Silver Coins", "Tatiana the Taste-Tester", "Tattered White Flag", "Tax Rebates", "Tax Reduction Legislation", "Taxman Tim", "Tea Selector", "Technician", "Teetotalers Manifesto", "Teff", "Telemobiloscope", "Telephone Repeater", "Telephones", "Temperate Pedologist", "Temple of Enesidaone", "Temple of Nafir Diorama", "Temple of Poseidon", "Ten-String Krar", "Teutonic Technical Secateurs", "The Ark of the Covenant", "The Art of Medicine", "The Art of Rule", "The Banyan Tree", "The Bish Bang Bibbly Experimental Display", "The Bizarro-Balloono- Magn8", "The Bizarro-Balloono-Magn8", "The Brazil Nut Tree", "The Capitalist", "The Country Bumpkin Cigar Roller", "The Cutting Edge", "The Don't Leave It 'Til L8r! EspressoN8r", "The Elusive Fern Flower", "The Epic of the Land of Lions", "The Epic of the Land of Lions", "The Epic of the Land of Lions", "The Epic of the Land of Lions", "The Exquisite", "The Firebrand and the Free", "The Gates to Paititi", "The Hades Asphodel", "The Herdsman's Journal", "The Historical Sophisms of the Doctrinaire School of Communism", "The Holy Book", "The Hopedale Loom", "The International Liberal Forum on Art and Craft", "The Jujube Lotus", "The Kaleidoscopeum Quarterly Review", "The Kraken's Pit", "The Kraken", "The Lord's Blessing", "The Magnificone Ice Cream Maker", "The Mine-o-taur", "The Nest of Gukulmatz", "The Old Pirate Hat", "The Palaces of Baiea", "The Portal to Hyperborea", "The Pulltoddle Freedom of Assembly Act", "The Rings Of The Kings", "The Sceptre of Capon", "The Subjection of Women", "The Treasure of Ben Sahid", "The TurbiN8r", "The Uncanny Pocket Cannery", "The Valley of Death: A Treatise on the Upper Kingdoms.", "The Von Malching Family Pennant", "The Von Malching Family Seal", "The Watchmaker's Loupe", "The Withdrawal Amendment", "Thielemann's Tube", "Thomasina Langton, Promoter Extraordinaire!", "Thundering Loudspeaker Network", "Tiger-Spotted Stanhopea", "Tiger", "Timber", "Time Bomb", "Timothy's Blurry Law of Utter Depravity", "Tinned Fish", "Titan Arum", "Tlayolotl Savor, King of the Corn", "Tobacco Blender", "Tobacco Seeds", "Tobacco", "Toklo the Trapper", "Toll and Loan Rates Increase", "Tools", "Topiary Avenue", "Topiary Avenue", "Topiary Avenue", "Topiary Garden", "Topiary Garden", "Topiary Garden", "Torcedor Lucia", "Torpedo", "Tortillas", "Tortillera", "Tower Of Jewels", "Toy Horse", "Toy Qamutiik", "Toys", "Trading Charter", "Transcript of Oracle's Etchings", "Trap", "Trapper", "Trash Filter", "Travel Agent", "Treasure Seeker", "Treasures of Sile'Amidos", "Treatise on Freedom of Speech", "Tree Surgeon", "Trees", "TrepanN8r", "Tropical Pedologist", "Trunnion Mortar", "Tub of Tasty Tubeworms", "Tugboatman", "Tulsi", "Tuned-In Radio Operator", "Twenty-Thousand Days Around The Centre Of The Earth", "Two-Horned Chameleon", "Two-Man Saw", "Two-Turn Screw Propeller", "Typewriter", "UltiN8 Power Matrix", "Ulu", "Umiak", "Unaaq", "Unflattering Portrait of Artur", "Unknown Luminescent Fish", "Ursula Green, Guardian of the Forests", "Uummannaq Mummy", "Valentina �lvarez", "Valkyrie's Helmet", "Valojoulx Cave Painting", "Vandalised Vanity Screen Advertisement", "Vaquita", "Vasco's Honourable Agreement", "Vase of Sile'Amidos", "Vegetable Grower", "Velocipedalist", "Ventilator", "Very Senior Lecturer", "Veteran Firefighter", "Veteran Whaler", "Veterinary Antibiotics", "Vice-Admiral Adams", "Vice-Admiral Romanov", "Vice-Almirante Gon�alves", "Vice-Almirante Paulista", "Vicente's Informant", "Victor Perfecto, Cigar Daddy", "Vincent Drag Saw", "Vintner", "Violins", "Viridescent Billiard Table", "Vitamin Supplements", "Volunteer Fireman", "Von Malching's Labour Law Proposal", "Von Malching's Minimum Working Age 4 Proposal", "Waha Desher's Workers", "Wahenoor, the Paper Mill Pro", "Walrus", "Walter Waterlogged's Wine Wanderings Leaflet", "Wanza Timber", "Waste Treatment Act", "Waste Treatment Tank", "Waste Water", "Watchmaker", "Water Cooler", "Water Distiller", "Water Hyacinth", "Water Lily", "Water Purifier Filters (Limited Use)", "Water Purifier Filters (Persistent)", "Water-Carrier", "Water", "Weapons", "Weaver", "Welder", "Whale Oil", "Wheelwright", "White Flag", "White Peacock", "White Tiger", "White Tooth, Sword of Rhydderch", "Wibble Soc. Sorcery Association Membership and Tarot Set", "Wild Abyssal Dredge", "Wild Anarchist Sacchetti", "Wild Anarchist Vacco", "Wild Dog", "Wild Frontiersman Steen", "Wildebeest", "Willa Cochran, Ace Pilot", "Willie's Autobiography", "Willie's Bar of Gold", "Willie's Completely Ordinary Wooden Box", "Willie's Sausage Ring", "Wilma the Wild, Bearer of Barracudas.", "Window-Dresser", "Windows", "Wine Grower", "Wise Enbesan Homesteader", "Wolf Pup Mummy", "Wood Ash", "Wood Veneers", "Wood", "Wooden Adze", "Wooden Crane", "Wooden Moulds", "Wooden Repair Crane", "Wooden Ring", "Wooden Shield", "Wool", "Work Clothes", "Work Clothes", "Working Hours Adjustments", "Writing Machine", "Wrought Ironsmith", "Yebeba's Sturdy Greenhouse", "Yellow Daisy Garden", "Yellow Daisy Garden", "Yellow Daisy Garden", "Yellow Lotus", "Yvonne the Yeowoman", "Zappy Battery #2205", "Zinc", "Jewellery" };
static const char* guids[] = { "191853", "134715", "134705", "192213", "192240", "133321", "104896", "104933", "104934", "104935", "191761", "192207", "133322", "192362", "192336", "191821", "192483", "125122", "190711", "120016", "191867", "190728", "125066", "191610", "112825", "24151", "24107", "24023", "24163", "125052", "24014", "24044", "112556", "1010223", "125132", "111175", "190687", "2833", "4133", "4132", "4277", "2232", "4117", "124374", "191507", "191106", "193192", "191922", "193187", "24065", "113907", "192198", "192196", "192199", "120036", "191113", "190516", "112374", "838", "121004", "129022", "4134", "5399", "190483", "191788", "111039", "111033", "192312", "110965", "190482", "130777", "111108", "190237", "190868", "190615", "24061", "124869", "1964", "192465", "191568", "192236", "192237", "113361", "110994", "110986", "110995", "111176", "190478", "191907", "116097", "190504", "24655", "24372", "118137", "24068", "190690", "190717", "191719", "115469", "1772", "112706", "4272", "191086", "192440", "191470", "124875", "192028", "116133", "111127", "191709", "116149", "191752", "191433", "192215", "192216", "116159", "112387", "110950", "190888", "125142", "116143", "112824", "112478", "1010257", "1010258", "25131", "113354", "190511", "190536", "131223", "116183", "191889", "191381", "191925", "191108", "7225", "190628", "190860", "192223", "112554", "112548", "190464", "191800", "191576", "192228", "125121", "192006", "190476", "190669", "24114", "24100", "191085", "836", "191367", "112695", "101897", "124060", "190716", "190832", "1010193", "1010214", "114370", "111179", "136885", "191802", "192190", "192193", "125050", "191725", "192206", "192358", "192204", "192205", "125137", "192033", "191923", "110966", "191926", "192016", "112562", "114540", "135232", "125053", "191093", "125058", "135229", "191077", "191072", "191091", "192173", "193903", "190004", "191969", "124164", "112812", "8155", "112813", "125067", "191868", "137797", "137799", "137798", "192214", "190699", "191999", "120037", "116101", "125044", "191075", "191447", "24077", "190449", "124867", "116080", "190850", "191706", "1010204", "190673", "1010213", "191382", "191461", "1010205", "191971", "125072", "190523", "137288", "190526", "191383", "191052", "190551", "190664", "191422", "190515", "191980", "125139", "110943", "190740", "190844", "191384", "190454", "191915", "119217", "119216", "119215", "191429", "191703", "116079", "191705", "5380", "190830", "191071", "125116", "114857", "114869", "114870", "134616", "8154", "190931", "191964", "1010217", "191394", "191434", "132847", "112555", "190943", "1010255", "24018", "191755", "191451", "190766", "191450", "190622", "125057", "191452", "191453", "191600", "111026", "111027", "111028", "124157", "112576", "125126", "112694", "191979", "190694", "191425", "192211", "129663", "115471", "190892", "192165", "1010193", "191058", "192031", "191370", "190645", "135150", "1010231", "191958", "191462", "191771", "118724", "191676", "191675", "192005", "190647", "120016", "114388", "191315", "191401", "191403", "191333", "1010211", "124160", "191406", "190863", "135087", "135186", "24824", "191059", "190658", "191009", "191751", "191073", "1010258", "191331", "130937", "130938", "130939", "130945", "191323", "191742", "190641", "1010259", "133093", "190909", "190908", "133097", "191691", "116081", "114414", "1010201", "129238", "191321", "191754", "191684", "1010226", "112567", "191110", "125068", "190940", "1010254", "133095", "111121", "113469", "120031", "190946", "191369", "120032", "135234", "1010017", "24821", "116185", "114637", "191723", "191435", "191970", "190528", "958", "190727", "191611", "113535", "111112", "24054", "136699", "191069", "191330", "111162", "191852", "8417", "191816", "191831", "190887", "190894", "190553", "1010230", "110937", "190949", "120034", "190752", "191348", "5389", "1010240", "190937", "1010253", "112484", "129236", "116182", "112560", "191707", "104639", "191347", "190731", "191506", "190745", "190461", "192355", "24852", "190525", "114539", "190620", "191424", "125143", "190472", "112574", "191781", "191780", "117303", "132401", "112816", "191882", "191397", "191623", "192029", "111177", "191760", "192441", "192226", "190547", "124464", "24160", "191586", "190513", "191107", "191380", "190616", "125144", "191881", "191879", "191880", "191078", "116142", "191057", "191060", "191065", "112370", "191061", "191965", "190819", "136825", "190693", "190410", "111020", "110955", "190723", "8347", "193188", "190518", "191419", "191587", "191337", "192444", "114359", "190903", "116041", "116096", "190879", "191585", "120032", "124075", "190857", "125065", "132844", "113678", "113679", "191963", "191095", "191890", "1010222", "192013", "24248", "190827", "191695", "112248", "191053", "191694", "191112", "124041", "193190", "112551", "111169", "191578", "101638", "125130", "114541", "1010207", "6280", "124163", "134623", "2226", "191083", "111130", "192468", "190893", "190457", "132310", "132219", "1966", "125124", "125043", "8908", "131387", "124147", "128852", "192326", "191596", "125120", "136649", "191624", "191567", "125146", "114383", "111032", "135130", "191791", "191718", "112388", "191736", "191792", "191856", "24152", "125112", "190737", "190749", "191620", "191766", "112369", "112883", "112887", "112884", "192305", "125069", "190871", "24155", "24153", "8156", "191100", "5395", "116162", "120037", "190869", "190675", "120044", "190455", "192450", "191464", "113800", "24808", "191436", "1010243", "5392", "190630", "191327", "125049", "190870", "190902", "190881", "191838", "191849", "191848", "114401", "190656", "5393", "191682", "191681", "113905", "190759", "120042", "120033", "1010200", "191683", "116173", "192430", "192433", "191505", "1010235", "125115", "191913", "24109", "132092", "190520", "190726", "191570", "191825", "24656", "24368", "190735", "191955", "112365", "112366", "112367", "191601", "191598", "191377", "114538", "190674", "190627", "191465", "191769", "111018", "191756", "191768", "190876", "120033", "114794", "1010208", "1010234", "24837", "270042", "1010247", "190859", "1010209", "191895", "191884", "192360", "190456", "124159", "191313", "191442", "191463", "192030", "190672", "191334", "114861", "114877", "114878", "191811", "192230", "192232", "192233", "191609", "191310", "192208", "136821", "136823", "136819", "136827", "136831", "136835", "136838", "137631", "136833", "124884", "191105", "112612", "192457", "125133", "124161", "190905", "191428", "1010241", "191426", "124870", "191081", "116164", "1010193", "114371", "191062", "112811", "190514", "190519", "1010233", "137281", "1010249", "116190", "190548", "190626", "191733", "112697", "191469", "190451", "1010215", "191564", "190915", "1010192", "1010248", "191374", "192008", "190896", "190925", "120014", "192166", "192197", "191744", "115470", "111107", "191991", "191099", "112381", "192001", "190466", "191689", "124151", "190446", "191590", "116167", "191466", "190746", "112380", "111119", "190680", "114667", "191432", "191597", "112880", "192186", "114795", "113715", "102179", "110942", "110944", "191919", "136712", "191414", "191616", "191626", "191854", "191324", "190748", "190910", "192405", "192222", "191708", "190685", "191342", "191344", "191566", "191727", "191921", "191857", "116166", "191685", "24286", "114865", "114885", "114886", "190540", "190840", "2223", "840", "112815", "114543", "190705", "191317", "24320", "5383", "191581", "191319", "111120", "114860", "114875", "114876", "114364", "114390", "116087", "191743", "191724", "191839", "116186", "124158", "191753", "125046", "113359", "113792", "125063", "114678", "190919", "1010194", "124878", "191063", "190692", "25506", "190725", "191569", "191924", "191927", "112373", "112698", "112703", "190933", "190945", "190942", "190948", "190951", "190939", "190917", "190927", "190921", "191902", "191899", "190924", "190930", "190936", "192036", "191886", "112383", "192185", "5382", "116180", "111019", "104828", "114798", "191092", "190532", "117698", "190625", "124156", "190512", "113472", "124149", "112371", "191732", "1010221", "192002", "111126", "114368", "112368", "125045", "24078", "1414", "190856", "24019", "125127", "110998", "1010190", "191710", "191007", "136739", "111161", "124882", "116089", "116146", "116130", "114796", "114816", "114867", "114868", "190825", "190701", "190818", "190529", "190891", "190533", "190535", "190820", "1010227", "2038", "191621", "191082", "116098", "116083", "190683", "190489", "191090", "191579", "5381", "133183", "112558", "192241", "190453", "114669", "112378", "112379", "112377", "190623", "1010250", "111128", "191354", "191427", "192195", "191573", "191720", "191721", "190473", "116179", "190761", "113194", "125114", "191387", "116088", "131014", "125055", "121020", "124372", "124885", "190741", "124624", "190459", "112390", "191396", "191341", "191104", "111178", "119987", "191698", "111003", "135129", "191615", "190668", "191731", "191728", "191823", "191773", "191329", "192449", "191111", "191625", "113363", "24079", "117699", "190624", "24048", "112566", "191013", "191748", "111002", "191376", "114428", "190639", "190676", "190854", "133185", "191575", "192224", "191308", "191986", "191987", "1010208", "114862", "114879", "114880", "191328", "190617", "125140", "191373", "114391", "114365", "124871", "112818", "124162", "190462", "112561", "191582", "118728", "125136", "535", "2832", "190904", "191782", "191686", "191608", "191737", "191785", "115980", "190724", "190845", "125113", "191793", "104537", "190733", "190493", "191416", "1948", "192356", "136697", "191814", "125128", "191375", "190899", "190898", "113364", "190855", "111047", "111046", "191795", "191813", "191805", "1010236", "191739", "190463", "129237", "129249", "129248", "112933", "113204", "115483", "118634", "113205", "113203", "113192", "113190", "113197", "112937", "115482", "115476", "113188", "129239", "112934", "113198", "112936", "113189", "115478", "112939", "129243", "113202", "113201", "113200", "113199", "115475", "113193", "129222", "129240", "115479", "115481", "113191", "112938", "191408", "191371", "8351", "192460", "191346", "190632", "136647", "114863", "114881", "114882", "113356", "24064", "191584", "112733", "191460", "112563", "191356", "192039", "191430", "190704", "124876", "124877", "191445", "24087", "192331", "191388", "192438", "114662", "192212", "125048", "191413", "190880", "190883", "112879", "190906", "190751", "5397", "112565", "115480", "191888", "101363", "191962", "190848", "190517", "191617", "111190", "111189", "111187", "191790", "190847", "190501", "190500", "190498", "190497", "190499", "112731", "6600", "114673", "190760", "190913", "24081", "191717", "191446", "191572", "1895", "5385", "192484", "191349", "190843", "192231", "190755", "2224", "5398", "191765", "191763", "191762", "111044", "111045", "191794", "191812", "192299", "191796", "191767", "190738", "191395", "190650", "191784", "191778", "191978", "191345", "191386", "190282", "114665", "112549", "191379", "111163", "114657", "191481", "192947", "190505", "125059", "124873", "190621", "114671", "5390", "191459", "124152", "136668", "111167", "191746", "190697", "191749", "190691", "191407", "191799", "191779", "191692", "114402", "125134", "191869", "192168", "191834", "190471", "116160", "191076", "112389", "112553", "116153", "112241", "112242", "112243", "113473", "113360", "5401", "5384", "115273", "116169", "112392", "112393", "190696", "190496", "190475", "125056", "4270", "112520", "191687", "191688", "192229", "191693", "191103", "190720", "116069", "121023", "112568", "112702", "1010566", "112885", "112886", "190824", "190508", "111038", "191822", "191696", "191830", "191307", "192319", "136741", "191309", "191101", "190450", "5386", "112882", "112485", "190907", "111115", "192219", "114666", "136203", "117701", "113358", "124153", "191503", "116148", "116161", "191064", "190826", "191900", "124868", "190481", "133095", "191404", "191398", "191817", "117702", "112735", "191741", "190742", "112700", "190007", "116174", "190629", "191312", "190861", "125123", "191740", "125125", "111034", "125138", "191079", "190618", "1010256", "191467", "190689", "8356", "191080", "112705", "191908", "1010245", "110948", "114542", "5388", "191318", "112611", "190829", "1010017", "113355", "192458", "118594", "110999", "191352", "191697", "190686", "111180", "191054", "5400", "1010199", "112732", "191449", "190962", "114668", "192172", "114799", "116078", "190839", "191897", "120041", "191858", "190744", "190734", "1010246", "104518", "190448", "5394", "191759", "118103", "112247", "120043", "190719", "192155", "114661", "110949", "191619", "190889", "191577", "112144", "191399", "190922", "1010195", "191690", "125054", "190884", "116132", "192361", "191322", "190465", "114674", "190712", "190469", "110938", "111024", "190679", "191355", "190678", "112881", "190756", "102491", "190549", "192184", "24159", "190671", "191089", "190722", "114381", "111116", "124074", "191097", "190487", "24162", "192434", "24164", "190631", "112946", "112951", "112952", "112954", "112955", "112956", "112957", "112958", "112959", "113097", "113098", "113099", "113100", "113101", "113102", "113103", "113104", "113105", "113106", "113109", "113112", "116312", "116313", "116314", "116315", "116316", "116317", "116318", "116319", "116320", "129402", "129403", "129404", "129406", "129407", "129408", "129410", "129411", "129412", "129413", "116042", "192220", "192221", "190932", "190944", "191332", "190941", "190947", "190950", "190938", "190916", "190926", "190920", "191901", "191898", "190923", "190929", "190935", "191589", "191588", "190522", "1010228", "114385", "191801", "125047", "6055", "191909", "112385", "116158", "191896", "191885", "191702", "190467", "136746", "121022", "191400", "24086", "24082", "190447", "191068", "190928", "1010198", "111109", "114859", "114873", "114874", "24108", "24113", "24033", "24036", "190758", "116178", "190550", "536", "119989", "104173", "104175", "104174", "191850", "1010202", "191729", "113353", "191417", "103977", "135086", "190648", "190831", "111123", "112255", "191757", "191084", "191809", "191810", "191368", "1517", "1516", "112245", "191583", "190698", "116175", "111188", "191992", "191993", "102803", "111122", "192012", "190492", "116151", "190646", "190644", "1010257", "190521", "1010017", "191715", "111106", "191750", "190877", "191444", "1010210", "190193", "116071", "191468", "191622", "114358", "1010232", "8355", "190510", "116154", "114357", "190506", "191747", "190732", "1010238", "190666", "190665", "113357", "1010216", "191726", "191565", "191353", "5391", "112518", "112857", "114658", "110983", "114670", "114656", "114410", "190006", "190458", "112696", "191343", "125135", "191789", "191431", "112391", "191006", "191599", "1010206", "192034", "190269", "133181", "116150", "125119", "191066", "114152", "112487", "114155", "114153", "114154", "191580", "192459", "192194", "190695", "191833", "192152", "192153", "192151", "191977", "191832", "191602", "191618", "129251", "190546", "190537", "192227", "24846", "24850", "24851", "190538", "190530", "1010233", "137286", "190541", "190542", "190544", "191102", "190878", "104827", "191851", "191734", "191010", "192443", "192464", "192404", "116147", "112704", "112701", "192463", "125062", "190874", "190873", "191783", "112564", "116177", "112734", "191316", "1010203", "116082", "5803", "191914", "125117", "24012", "125070", "190649", "190484", "190485", "190875", "136648", "191070", "190681", "133532", "125061", "191351", "191730", "124124", "124694", "112523", "191306", "191094", "120030", "191098", "125131", "114408", "114369", "190460", "112550", "117302", "191096", "124154", "191824", "111113", "112384", "192235", "114387", "124879", "190543", "192217", "191803", "191804", "1010225", "191418", "1010224", "190895", "190828", "1010218", "190912", "1010219", "190703", "190503", "191591", "191571", "112382", "192461", "190534", "125051", "136887", "191056", "192225", "192238", "124874", "191855", "111118", "112552", "112372", "1010251", "1010239", "112821", "191738", "192032", "191008", "190864", "113799", "191420", "191920", "192462", "191067", "191055", "191087", "1897", "190480", "190502", "192000", "191772", "191326", "114430", "190474", "116144", "1010234", "124881", "191336", "114404", "190539", "190527", "191405", "192239", "191797", "191798", "190667", "125118", "191372", "191777", "114367", "191840", "125071", "114431", "1956", "190509", "124880", "112483", "125064", "190858", "124883", "190468", "111014", "112728", "112394", "116189", "116189", "112730", "111012", "116187", "190841", "116184", "114677", "132348", "132350", "132351", "132352", "111013", "111004", "112940", "114679", "112941", "111040", "118148", "190885", "111048", "111117", "191722", "113196", "112476", "191714", "116188", "112578", "113195", "192234", "112935", "115477", "191758", "192949", "112272", "192482", "190545", "112375", "116165", "191704", "192359", "192209", "190900", "191815", "190849", "190684", "192177", "114672", "191088", "1010196", "110982", "191716", "192035", "114675", "191402", "190640", "190934", "1010252", "116152", "191735", "798", "114864", "114883", "114884", "114866", "114887", "114888", "190642", "191474", "120035", "191385", "114676", "192364", "115472", "135231", "192007", "128985", "190853", "190736", "24043", "190682", "113362", "118122", "191770", "190688", "24187", "112386", "1961", "192164", "112559", "191448", "114389", "125141", "192948", "124148", "190851", "191829", "135230", "112376", "116099", "116043", "116070", "192415", "112817", "190739", "115473", "8348", "190470", "190507", "136202", "191109", "112280", "129442", "190747", "191415", "190757", "190677", "190653", "190619", "190867", "191603", "191604", "191605", "191606", "192363", "190643", "190852", "190753", "135233", "116181", "190866", "190652", "191677", "191764", "128690", "125129", "116040", "132840", "114356", "191745", "24016", "25073", "191320", "116176", "24034", "112736", "111111", "24654", "24373", "190651", "24305", "1010221", "191325", "190700", "112699", "191412", "191878", "193191", "190452", "190552", "192357", "112569", "111131", "111129", "124150", "190743", "124155", "4135", "192200", "192201", "192203", "192202", "191607", "136886", "1010207", "190754", "125145", "115474", "190862", "1010242", "120008", "116100", "191894", "190911", "191883", "190494", "190524", "1010197", "1010237", "120043", "24154", "110936", "190702", "125060", "114858", "114871", "114872", "111110", "190750", "116163", "1010229", "1010250" };

struct ResourceOption
{
	const char* name;
	const char* guid;
	bool islandStorageOnly;
};

static const ResourceOption resourceOptions[] = {
	{ "Beer", "1010214" }, { "Bread", "1010213" }, { "Bricks", "1010205" },
	{ "Canned Food", "1010217" }, { "Cattle", "1010193" }, { "Caoutchouc", "1010255" },
	{ "Cement", "1010231" }, { "Champagne", "120016" }, { "Chocolate", "1010258" },
	{ "Cigars", "1010259" }, { "Clay", "1010201" }, { "Coal", "1010226" }, { "Coins", "1010017", true },
	{ "Coffee", "120032" }, { "Coffee Beans", "120031" }, { "Cotton", "1010253" },
	{ "Cotton Fabric", "1010240" }, { "Flour", "1010235" }, { "Fish", "1010200" },
	{ "Fur Coats", "1010247" }, { "Glass", "1010241" }, { "Grain", "1010192" },
	{ "Iron", "1010227" }, { "Jewellery", "1010250" }, { "Oil", "1010566" },
	{ "Pearls", "1010256" }, { "Pigs", "1010199" }, { "Plantains", "120041" },
	{ "Ponchos", "120043" }, { "Potatoes", "1010195" }, { "Quartz Sand", "1010228" },
	{ "Reinforced Concrete", "1010202" }, { "Rum", "1010257" }, { "Saltpetre", "1010232" },
	{ "Sausages", "1010238" }, { "Schnapps", "1010216" }, { "Sewing Machines", "1010206" },
	{ "Soap", "1010203" }, { "Steel", "1010219" }, { "Steel Beams", "1010218" },
	{ "Steam Carriages", "1010225" }, { "Tallow", "1010234" }, { "Timber", "1010196" },
	{ "Tobacco", "1010252" }, { "Tortillas", "120035" }, { "Windows", "1010207" },
	{ "Work Clothes", "1010237" }, { "Wool", "1010197" }
};

#include "IslandManager.h"

struct ShipUpgradeOption
{
	const char* name;
	const char* guid;
	const char* effect;
};

static const ShipUpgradeOption shipSpeedItems[] = {
	{ "UMM Propulsion I", "9900001", "+50% movement speed" },
	{ "UMM Propulsion II", "9900002", "+100% movement speed" },
	{ "UMM Propulsion III", "9900003", "+150% movement speed" },
	{ "UMM Propulsion IV", "9900004", "+200% movement speed" }
};

static const ShipUpgradeOption shipHitpointItems[] = {
	{ "UMM Reinforced Hull I", "9900005", "+50% maximum hit points" },
	{ "UMM Reinforced Hull II", "9900006", "+100% maximum hit points" },
	{ "UMM Reinforced Hull III", "9900007", "+150% maximum hit points" },
	{ "UMM Reinforced Hull IV", "9900008", "+200% maximum hit points" }
};

static const ShipUpgradeOption shipHealthItems[] = {
	{ "UMM Recovery System I", "9900009", "+50% health regeneration" },
	{ "UMM Recovery System II", "9900010", "+100% health regeneration" },
	{ "UMM Recovery System III", "9900011", "+150% health regeneration" },
	{ "UMM Recovery System IV", "9900012", "+200% health regeneration" }
};

void Menu::Render(bool* p_open, const char* renderer)
{
	// Render the menu
	static bool no_titlebar = false;
	static bool no_scrollbar = false;
	static bool no_menu = true;
	static bool no_move = false;
	static bool no_resize = false;
	static bool no_collapse = true;
	static bool no_close = false;
	static bool no_nav = false;
	static bool no_background = false;
	static bool no_bring_to_front = false;
	static bool unsaved_document = false;
	static bool auto_resize = false;

	ImGuiWindowFlags window_flags = 0;
	if (no_titlebar)        window_flags |= ImGuiWindowFlags_NoTitleBar;
	if (no_scrollbar)       window_flags |= ImGuiWindowFlags_NoScrollbar;
	if (!no_menu)           window_flags |= ImGuiWindowFlags_MenuBar;
	if (no_move)            window_flags |= ImGuiWindowFlags_NoMove;
	if (no_resize)          window_flags |= ImGuiWindowFlags_NoResize;
	if (no_collapse)        window_flags |= ImGuiWindowFlags_NoCollapse;
	if (no_nav)             window_flags |= ImGuiWindowFlags_NoNav;
	if (no_background)      window_flags |= ImGuiWindowFlags_NoBackground;
	if (no_bring_to_front)  window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus;
	if (unsaved_document)   window_flags |= ImGuiWindowFlags_UnsavedDocument;
	if (auto_resize)		window_flags |= ImGuiWindowFlags_AlwaysAutoResize;
	if (no_close)           p_open = NULL; // Don't pass our bool* to Begin

	ImGuiStyle& style = ImGui::GetStyle();

	ImGui::GetIO().FontGlobalScale = uiScale;
	style.Alpha = menuOpacity / 100.0f;
	style.DisabledAlpha = 0.6000000238418579f;
	style.WindowPadding = ImVec2(8.0f, 8.0f);
	style.WindowRounding = 4.0f;
	style.WindowBorderSize = 1.0f;
	style.WindowMinSize = ImVec2(32.0f, 32.0f);
	style.WindowTitleAlign = ImVec2(0.5f, 0.5f);
	style.WindowMenuButtonPosition = ImGuiDir_Right;
	style.ChildRounding = 0.0f;
	style.ChildBorderSize = 1.0f;
	style.PopupRounding = 4.0f;
	style.PopupBorderSize = 1.0f;
	style.FramePadding = ImVec2(6.0f, 4.0f);
	style.FrameRounding = 4.0f;
	style.FrameBorderSize = 0.0f;
	style.ItemSpacing = ImVec2(12.0f, 6.0f);
	style.ItemInnerSpacing = ImVec2(4.0f, 4.0f);
	style.CellPadding = ImVec2(4.0f, 2.0f);
	style.IndentSpacing = 12.0f;
	style.ColumnsMinSpacing = 6.0f;
	style.ScrollbarSize = 10.0f;
	style.ScrollbarRounding = 6.0f;
	style.GrabMinSize = 10.0f;
	style.GrabRounding = 4.0f;
	style.TabRounding = 4.0f;
	style.TabBorderSize = 0.0f;
	style.TabMinWidthForCloseButton = 0.0f;
	style.ColorButtonPosition = ImGuiDir_Right;
	style.ButtonTextAlign = ImVec2(0.5f, 0.5f);
	style.SelectableTextAlign = ImVec2(0.0f, 0.0f);

	style.Colors[ImGuiCol_Text] = ImVec4(0.9176470637321472f, 0.9176470637321472f, 0.9176470637321472f, 1.0f);
	style.Colors[ImGuiCol_TextDisabled] = ImVec4(0.4392156898975372f, 0.4392156898975372f, 0.4392156898975372f, 1.0f);
	style.Colors[ImGuiCol_WindowBg] = ImVec4(0.0941f, 0.1412f, 0.1647f, 0.98f);
	style.Colors[ImGuiCol_ChildBg] = ImVec4(0.0627f, 0.0902f, 0.1059f, 0.96f);
	style.Colors[ImGuiCol_PopupBg] = ImVec4(0.1255f, 0.1765f, 0.2000f, 0.98f);
	style.Colors[ImGuiCol_Border] = ImVec4(0.3216f, 0.3804f, 0.4157f, 1.0f);
	style.Colors[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
	style.Colors[ImGuiCol_FrameBg] = ImVec4(0.1255f, 0.1765f, 0.2000f, 1.0f);
	style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.2706f, 0.3176f, 0.3412f, 1.0f);
	style.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.7059f, 0.4784f, 0.2078f, 1.0f);
	style.Colors[ImGuiCol_TitleBg] = ImVec4(0.1255f, 0.1765f, 0.2000f, 1.0f);
	style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.1255f, 0.1765f, 0.2000f, 1.0f);
	style.Colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.0f, 0.0f, 0.0f, 0.5099999904632568f);
	style.Colors[ImGuiCol_MenuBarBg] = ImVec4(0.0824f, 0.1216f, 0.1412f, 1.0f);
	style.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0.05882352963089943f, 0.05882352963089943f, 0.05882352963089943f, 0.5299999713897705f);
	style.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.2078431397676468f, 0.2078431397676468f, 0.2078431397676468f, 1.0f);
	style.Colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.4666666686534882f, 0.4666666686534882f, 0.4666666686534882f, 1.0f);
	style.Colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.8078431487083435f, 0.8274509906768799f, 0.8078431487083435f, 1.0f);
	style.Colors[ImGuiCol_CheckMark] = ImVec4(0.7764706015586853f, 0.5490196347236633f, 0.2078431397676468f, 1.0f);
	style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.9098039269447327f, 0.6392157077789307f, 0.1294117718935013f, 1.0f);
	style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.9098039269447327f, 0.6392157077789307f, 0.1294117718935013f, 1.0f);
	style.Colors[ImGuiCol_Button] = ImVec4(0.7059f, 0.4784f, 0.2078f, 1.0f);
	style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.8824f, 0.6784f, 0.3451f, 1.0f);
	style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.7765f, 0.5490f, 0.2078f, 1.0f);
	style.Colors[ImGuiCol_Header] = ImVec4(0.5098039507865906f, 0.3568627536296844f, 0.1490196138620377f, 1.0f);
	style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.9098039269447327f, 0.6392157077789307f, 0.1294117718935013f, 1.0f);
	style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.929411768913269f, 0.6470588445663452f, 0.1372549086809158f, 1.0f);
	style.Colors[ImGuiCol_Separator] = ImVec4(0.2078431397676468f, 0.2078431397676468f, 0.2078431397676468f, 1.0f);
	style.Colors[ImGuiCol_SeparatorHovered] = ImVec4(0.9098039269447327f, 0.6392157077789307f, 0.1294117718935013f, 1.0f);
	style.Colors[ImGuiCol_SeparatorActive] = ImVec4(0.7764706015586853f, 0.5490196347236633f, 0.2078431397676468f, 1.0f);
	style.Colors[ImGuiCol_ResizeGrip] = ImVec4(0.2078431397676468f, 0.2078431397676468f, 0.2078431397676468f, 1.0f);
	style.Colors[ImGuiCol_ResizeGripHovered] = ImVec4(0.9098039269447327f, 0.6392157077789307f, 0.1294117718935013f, 1.0f);
	style.Colors[ImGuiCol_ResizeGripActive] = ImVec4(0.7764706015586853f, 0.5490196347236633f, 0.2078431397676468f, 1.0f);
	style.Colors[ImGuiCol_Tab] = ImVec4(0.5098039507865906f, 0.3568627536296844f, 0.1490196138620377f, 1.0f);
	style.Colors[ImGuiCol_TabHovered] = ImVec4(0.9098039269447327f, 0.6392157077789307f, 0.1294117718935013f, 1.0f);
	style.Colors[ImGuiCol_TabActive] = ImVec4(0.7764706015586853f, 0.5490196347236633f, 0.2078431397676468f, 1.0f);
	style.Colors[ImGuiCol_TabUnfocused] = ImVec4(0.06666667014360428f, 0.09803921729326248f, 0.1490196138620377f, 0.9700000286102295f);
	style.Colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.1372549086809158f, 0.2588235437870026f, 0.4196078479290009f, 1.0f);
	style.Colors[ImGuiCol_PlotLines] = ImVec4(0.6078431606292725f, 0.6078431606292725f, 0.6078431606292725f, 1.0f);
	style.Colors[ImGuiCol_PlotLinesHovered] = ImVec4(1.0f, 0.4274509847164154f, 0.3490196168422699f, 1.0f);
	style.Colors[ImGuiCol_PlotHistogram] = ImVec4(0.8980392217636108f, 0.6980392336845398f, 0.0f, 1.0f);
	style.Colors[ImGuiCol_PlotHistogramHovered] = ImVec4(1.0f, 0.6000000238418579f, 0.0f, 1.0f);
	style.Colors[ImGuiCol_TableHeaderBg] = ImVec4(0.1882352977991104f, 0.1882352977991104f, 0.2000000029802322f, 1.0f);
	style.Colors[ImGuiCol_TableBorderStrong] = ImVec4(0.3098039329051971f, 0.3098039329051971f, 0.3490196168422699f, 1.0f);
	style.Colors[ImGuiCol_TableBorderLight] = ImVec4(0.2274509817361832f, 0.2274509817361832f, 0.2470588237047195f, 1.0f);
	style.Colors[ImGuiCol_TableRowBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
	style.Colors[ImGuiCol_TableRowBgAlt] = ImVec4(1.0f, 1.0f, 1.0f, 0.05999999865889549f);
	style.Colors[ImGuiCol_TextSelectedBg] = ImVec4(0.2588235437870026f, 0.5882353186607361f, 0.9764705896377563f, 0.3499999940395355f);
	style.Colors[ImGuiCol_DragDropTarget] = ImVec4(1.0f, 1.0f, 0.0f, 0.8999999761581421f);
	style.Colors[ImGuiCol_NavHighlight] = ImVec4(0.2588235437870026f, 0.5882353186607361f, 0.9764705896377563f, 1.0f);
	style.Colors[ImGuiCol_NavWindowingHighlight] = ImVec4(1.0f, 1.0f, 1.0f, 0.699999988079071f);
	style.Colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.800000011920929f, 0.800000011920929f, 0.800000011920929f, 0.2000000029802322f);
	style.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.800000011920929f, 0.800000011920929f, 0.800000011920929f, 0.3499999940395355f);

	// We specify a default position/size in case there's no data in the .ini file.
	// We only do it to make the demo applications a little more welcoming, but typically this isn't required.
	const ImVec4 palette[] = { { .91f,.64f,.24f,1 }, { .34f,.75f,1,1 }, { .32f,.85f,.66f,1 } };
    const auto highlight = palette[accent];
    style.Colors[ImGuiCol_CheckMark] = highlight;
    style.Colors[ImGuiCol_SliderGrab] = highlight;
    style.Colors[ImGuiCol_SliderGrabActive] = highlight;
    for (auto color : { ImGuiCol_TabActive, ImGuiCol_ButtonHovered, ImGuiCol_HeaderHovered, ImGuiCol_TabHovered })
        style.Colors[color] = ImVec4(highlight.x * .55f, highlight.y * .55f, highlight.z * .55f, 1);
    const ImGuiViewport* main_viewport = ImGui::GetMainViewport();
	// Migrate the old saved 260px window without overwriting later manual resizes.
    style.Colors[ImGuiCol_TextDisabled]=ImVec4(.69f,.75f,.77f,1);
    style.Colors[ImGuiCol_Button]=ImVec4(.19f,.30f,.34f,1);
    style.Colors[ImGuiCol_Header]=ImVec4(highlight.x*.47f,highlight.y*.47f,highlight.z*.47f,1);
    style.ChildRounding=6;
    style.FramePadding=ImVec2(9,6);
    style.CellPadding=ImVec2(6,5);
    const float workHeight = main_viewport->WorkSize.y;
    const float height = (std::min)(1080.f, workHeight * .88f);
    const float width = (std::min)(1110.f, main_viewport->WorkSize.x * .96f);
    ImGui::SetNextWindowSizeConstraints(ImVec2((std::min)(390.f, width), (std::min)(520.f, height)),
        ImVec2(main_viewport->WorkSize.x, workHeight));
    ImGui::SetNextWindowPos(ImVec2(main_viewport->WorkPos.x + 12, main_viewport->WorkPos.y + (workHeight-height)*.5f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin("Anno 1800 Ultimate Mod Menu###UMM_Sidebar", p_open, window_flags))
	{
		// Early out if the window is collapsed, as an optimization.
		ImGui::End();
		return;
	}

		navigation.init(prefsPath);
        const auto font = ImGui::GetFontSize();
        const float sideWidth = (std::max)(211.f,font*15.f);
        bool compact = ImGui::GetContentRegionAvail().x < sideWidth + 530;
        if (compact) {
            if (ImGui::Button("Menu")) ImGui::OpenPopup("##smallnav");
            ImGui::SetNextWindowSize(ImVec2(sideWidth+20, (std::min)(600.f, workHeight*.78f)));
            if (ImGui::BeginPopup("##smallnav")) {
                navigation.list(highlight,true);
                ImGui::EndPopup();
            }
            ImGui::SameLine();
        }
        ImGui::TextColored(highlight,"ANNO 1800   /   " MENU_VERSION);
        if (ImGui::GetContentRegionAvail().x > 420) ImGui::SameLine();
        ImGui::TextDisabled("%s   |   F%d   |   %.0f FPS",renderer,toggleKey,ImGui::GetIO().Framerate);
        ImGui::Separator();
        const float contentHeight = (std::max)(100.f,ImGui::GetContentRegionAvail().y-ImGui::GetFrameHeightWithSpacing()-8);
        if (!compact) {
            ImGui::BeginChild("##sidebar",ImVec2(sideWidth,contentHeight),true);
            navigation.list(highlight,false);
            ImGui::EndChild();
            ImGui::SameLine();
        }
        const std::string current=navigation.page;
        auto openPanel = [&](const char* name) { return current==name; };
        ImGui::BeginChild(("##view_"+current).c_str(),ImVec2(0,contentHeight),true,ImGuiWindowFlags_HorizontalScrollbar);
        if (navigation.changed) {
            navigation.changed=false;
            ImGui::SetScrollY(0);
            ImGui::SetScrollX(0);
        }
        ImGui::PushItemWidth(-160);
        ImGui::TextColored(highlight,"%s", current.c_str());
        if (current!="Dashboard") {
            ImGui::SameLine();
            if (ImGui::SmallButton("Shortcuts")) ImGui::OpenPopup("##pins");
            if (ImGui::BeginPopup("##pins")) {
                ImGui::TextDisabled("Pin to dashboard");
                for (int i=0; i<IM_ARRAYSIZE(Navigation::links); ++i)
                    if (Navigation::links[i].page==current &&
                        ImGui::Selectable(Navigation::links[i].title,navigation.pinned[i],
                            ImGuiSelectableFlags_DontClosePopups)) navigation.pin(i);
                ImGui::EndPopup();
            }
        }
        ImGui::Separator();
        ImGui::Spacing();
        if (openPanel("Dashboard")) {
            ImGui::TextColored(highlight,"Last readings");
            ImGui::TextDisabled("Refresh after loading a save or switching regions.");
            const int columns=ImGui::GetContentRegionAvail().x > font*38 ? 2 : 1;
            if (ImGui::BeginTable("readings",columns,ImGuiTableFlags_PadOuterX)) {
                for (int i=0;i<2;++i) {
                    ImGui::TableNextColumn();
                    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(.10f,.17f,.20f,1));
                    ImGui::BeginChild(i?"##ships":"##residents",ImVec2(0, font*5+58),true);
                    ImGui::TextDisabled("%s",i?"REGIONAL FLEET":"ISLAND POPULATION");
                    ImGui::SetWindowFontScale(1.4f);
                    if (!i && hasIslandPopulationTotal) ImGui::Text("%d residents",islandPopulationTotal);
                    else if (i && !shipViewRows.empty()) ImGui::Text("%d ships listed",int(shipViewRows.size()));
                    else ImGui::TextUnformatted("No reading");
                    ImGui::SetWindowFontScale(1);
                    ImGui::Spacing();
                    ImGui::BeginDisabled(!commands.idle());
                    if (ImGui::Button(i?"Refresh fleet":"Refresh population")) {
                        if (i) requestShipViewSnapshot(); else requestPopulationSnapshot();
                    }
                    ImGui::EndDisabled();
                    ImGui::EndChild();
                    ImGui::PopStyleColor();
                }
                ImGui::EndTable();
            }
            ImGui::Spacing();
            ImGui::TextColored(highlight,"Pinned controls");
            ImGui::Separator();
            navigation.shortcuts(false,false);
            ImGui::Dummy(ImVec2(0,8));
            ImGui::TextColored(highlight,"Session");
            ImGui::Separator();
            ImGui::Text("Command errors   %d     Timeouts   %d", commands.failures(),commands.timeouts());
            if (ImGui::Button("View commands")) navigation.go("Commands");
            ImGui::SameLine();
            if (ImGui::Button("Diagnostics")) navigation.go("Diagnostics");
        }
        if (openPanel("Islands")) Islands::manager.panel(commands,navigation,prefsPath,highlight);
        else Islands::manager.maintain=false;
        if (openPanel("Fleet")) Fleet::panel(navigation,highlight);
        if (openPanel("Resources"))
		{
			static int resourceTarget = 0;
			static int selectedResource = 0;
			static int resourceAmount = 100;
			static ImGuiTextFilter resourceFilter;
			const char* targets[] = { "Current Island Storage", "Selected Ship Cargo" };

			navigation.focus("Resource Manager", false);
            ImGui::Text("Resource Manager");
			ImGui::TextDisabled("Choose a good, amount, and destination.");
			ImGui::Dummy(ImVec2(0, 4));

			ImGui::SetNextItemWidth(260.0f);
			if (ImGui::Combo("Target", &resourceTarget, targets, IM_ARRAYSIZE(targets)) &&
				resourceTarget == 1 && resourceOptions[selectedResource].islandStorageOnly)
				selectedResource = 0;
			if (resourceTarget == 0)
				ImGui::TextDisabled("Adds the selected good to the current island storage.");
			else
				ImGui::TextDisabled("Select a ship first. Cargo needs an available slot.");

			ImGui::Dummy(ImVec2(0, 4));
			ImGui::SetNextItemWidth(260.0f);
			static bool favourites[IM_ARRAYSIZE(resourceOptions)] = {};
            static bool loadedFavourites = false, onlyFavourites = false;
            static bool saveError = false;
            if (!loadedFavourites) {
                for (int i = 0; i < IM_ARRAYSIZE(resourceOptions); ++i) {
                    std::wstring key(resourceOptions[i].guid, resourceOptions[i].guid + strlen(resourceOptions[i].guid));
                    favourites[i] = GetPrivateProfileIntW(L"Favourites", key.c_str(), 0, prefsPath.c_str()) != 0;
                }
                loadedFavourites = true;
            }
            ImGui::Checkbox("Favourites only", &onlyFavourites);
            ImGui::SameLine();
            if (ImGui::Button(favourites[selectedResource] ? "Remove favourite" : "Add favourite")) {
                const auto id = resourceOptions[selectedResource].guid;
                std::wstring key(id, id + strlen(id));
                bool& saved = favourites[selectedResource];
                saveError = prefsPath.empty() || !WritePrivateProfileStringW(L"Favourites", key.c_str(), saved ? L"0" : L"1", prefsPath.c_str());
                if (!saveError) saved = !saved;
            }
            if (saveError) ImGui::TextDisabled("Could not save favourite.");
            resourceFilter.Draw("Find resource", 240.0f);
			ImGui::SetNextItemWidth(360.0f);
			if (ImGui::BeginCombo("Resource", resourceOptions[selectedResource].name))
			{
				for (int i = 0; i < IM_ARRAYSIZE(resourceOptions); ++i)
				{
					if (onlyFavourites && !favourites[i]) continue;
                    if (resourceTarget == 1 && resourceOptions[i].islandStorageOnly)
						continue;
					if (!resourceFilter.PassFilter(resourceOptions[i].name))
						continue;

					const bool isSelected = selectedResource == i;
					if (ImGui::Selectable(resourceOptions[i].name, isSelected))
						selectedResource = i;
					if (isSelected)
						ImGui::SetItemDefaultFocus();
				}
				ImGui::EndCombo();
			}

			ImGui::SetNextItemWidth(180.0f);
			ImGui::InputInt("Quantity", &resourceAmount, 1, 100);
			if (resourceAmount < 1)
				resourceAmount = 1;
            for (int amount : { 10, 25, 50, 100, 250, 500 }) {
                if (amount != 10) ImGui::SameLine();
                if (ImGui::Button(std::to_string(amount).c_str())) resourceAmount = amount;
            }

			ImGui::Dummy(ImVec2(0, 4));
			if (ImGui::Button(resourceTarget == 0 ? "Add to Island Storage" : "Add to Ship Cargo", ImVec2(220.0f, 38.0f)))
			{
				const ResourceOption& resource = resourceOptions[selectedResource];
				if (resourceTarget == 0)
				{
					sendCommand("ts.Area.Current.Economy.AddAmount(" + std::string(resource.guid) + ", " + std::to_string(resourceAmount) + ")");
				}
				else
				{
					addCargo(resource.guid, resourceAmount);
				}
			}
			ImGui::SameLine();
			ImGui::TextDisabled("Selected: %s", resourceOptions[selectedResource].name);
			ImGui::Separator();
			ImGui::TextDisabled("Resource list covers common Old World and New World goods. More goods can be added as GUIDs are verified.");
		}

		if (openPanel("Ships"))
		{
			static int upgradeType = 0;
			static int speedItemIndex = 0;
			static int hitpointItemIndex = 0;
			static int healthItemIndex = 0;

			static int shipItemSocket = 0;
			static const char* upgradeTypes[] = { "Movement speed", "Maximum hit points", "Health regeneration" };
			navigation.focus("Fleet Controls", false);
            ImGui::Text("Fleet Controls");
			ImGui::Separator();
			if (ImGui::Checkbox("Super speed for all ships", &bES_active1))
				sendCommand("ts.Cheat.GlobalCheats.ToggleSuperShipSpeed()");
			ImGui::TextDisabled("Global effect: adds 100 movement speed to ships.");
            ImGui::Dummy(ImVec2(0, 6));
            ImGui::Separator();
            navigation.focus("Fleet buff", false);
            ImGui::Text("Fleet buff");
            ImGui::TextWrapped("Enable or disable the fleet bonuses loaded when Anno started.");
            if (ImGui::Button("Configure fleet bonuses")) navigation.go("Fleet");
            if (Fleet::settings.restart)
                ImGui::TextColored(highlight,"Restart to load the new settings.");
            ImGui::TextDisabled("Requires Ship Upgrades 0.2.1");
            ImGui::BeginDisabled(fleetCheckAt || !commands.idle());
            if (ImGui::Button("Enable fleet buff")) setFleetBuff(true);
            ImGui::SameLine();
            if (ImGui::Button("Disable fleet buff")) setFleetBuff(false);
            ImGui::EndDisabled();
            ImGui::TextWrapped("%s", fleetBuffStatus.c_str());

			ImGui::Dummy(ImVec2(0, 4));
			navigation.focus("Selected Ship Survival", true);
            if (ImGui::CollapsingHeader("Selected Ship Survival"))
			{
				if (ImGui::Button("Enable invulnerability", ImVec2(190.0f, 34.0f)))
					sendCommand("ts.Selection.Object.Attackable.SetDebugInvincible(true)");
				ImGui::SameLine();
				if (ImGui::Button("Disable invulnerability", ImVec2(190.0f, 34.0f)))
					sendCommand("ts.Selection.Object.Attackable.SetDebugInvincible(false)");
				ImGui::SameLine();
				if (ImGui::Button("Heal selected ship to full", ImVec2(220.0f, 34.0f)))
					sendCommand("session.getSelectedFactory():addHealPercent(100)");
				ImGui::TextDisabled("Select one ship before using these controls.");
			}

			ImGui::Dummy(ImVec2(0, 4));
			ImGui::Dummy(ImVec2(0, 4));
            navigation.focus("Equipment presets", true);
            if (ImGui::CollapsingHeader("Equipment presets"))
                Fleet::equipment(commands,prefsPath);
            ImGui::Spacing();
            navigation.focus("Ship Equipment Items", true);
            if (ImGui::CollapsingHeader("Ship Equipment Items"))
			{
			ImGui::TextWrapped("Select your ship and choose an upgrade. Use an empty cargo slot or socket.");
			ImGui::SetNextItemWidth(220.0f);
			ImGui::Combo("Stat bonus", &upgradeType, upgradeTypes, IM_ARRAYSIZE(upgradeTypes));

			const ShipUpgradeOption* upgradeItems = upgradeType == 0 ? shipSpeedItems : (upgradeType == 1 ? shipHitpointItems : shipHealthItems);
			const int upgradeItemCount = upgradeType == 0 ? IM_ARRAYSIZE(shipSpeedItems) : (upgradeType == 1 ? IM_ARRAYSIZE(shipHitpointItems) : IM_ARRAYSIZE(shipHealthItems));
			int& selectedUpgrade = upgradeType == 0 ? speedItemIndex : (upgradeType == 1 ? hitpointItemIndex : healthItemIndex);
			if (selectedUpgrade < 0 || selectedUpgrade >= upgradeItemCount)
				selectedUpgrade = 0;
			ImGui::SetNextItemWidth(400.0f);
			if (ImGui::BeginCombo("Equipment item", upgradeItems[selectedUpgrade].name))
			{
				for (int i = 0; i < upgradeItemCount; ++i)
				{
					const bool isSelected = selectedUpgrade == i;
					if (ImGui::Selectable(upgradeItems[i].name, isSelected))
						selectedUpgrade = i;
					if (isSelected)
						ImGui::SetItemDefaultFocus();
				}
				ImGui::EndCombo();
			}
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(0.85f, 0.72f, 0.45f, 1.0f), "%s", upgradeItems[selectedUpgrade].effect);

				ImGui::BeginDisabled(!commands.idle());
				ImGui::SetNextItemWidth(180.0f);
				if (ImGui::Button("Add upgrade to cargo", ImVec2(220.0f, 36.0f)))
                    giveUpgrade(upgradeItems[selectedUpgrade].guid, "cargo", 0);
                ImGui::TextDisabled("Select a ship with space for one item.");
                ImGui::SetNextItemWidth(180.0f);
                ImGui::InputInt("Item socket index", &shipItemSocket, 1, 1);
			if (shipItemSocket < 0)
				shipItemSocket = 0;
			if (ImGui::Button("Equip item in socket", ImVec2(220.0f, 36.0f)))
			{
				giveUpgrade(upgradeItems[selectedUpgrade].guid, "socket", shipItemSocket);
			}
			ImGui::TextDisabled("Replaces the selected socket item. Socket index starts at 0.");
			if (ImGui::Button("Add item to island storage", ImVec2(220.0f, 36.0f)))
			{
				giveUpgrade(upgradeItems[selectedUpgrade].guid, "island", 0);
			}
			ImGui::EndDisabled();
			ImGui::TextWrapped("Adds to the current island's storage (shown at the top of the screen).");
            ImGui::TextWrapped("%s", equipmentStatus.c_str());
			if (upgradeType == 1)
				ImGui::TextDisabled("Maximum hit points increase when the item is equipped; current HP may update with the ship's new maximum.");
			if (upgradeType == 2)
				ImGui::TextDisabled("Health regeneration improves the ship's repair over time; it does not prevent damage.");

			ImGui::Dummy(ImVec2(0, 4));
			ImGui::Separator();
			ImGui::TextDisabled("Item bonuses use the item's listed percentage; compatible equipped items can stack according to game rules.");
			ImGui::TextDisabled("Cargo slot count and base ship stats remain ship asset settings.");
			}
			ImGui::Dummy(ImVec2(0, 4));
		}

		if (openPanel("Production"))
		{
			loadProductionOutputSetting();
			navigation.focus("Production Controls", false);
            ImGui::Text("Production Controls");
			ImGui::Separator();
			ImGui::TextWrapped("Adjust factory output, speed, efficiency and storage.");
			ImGui::Dummy(ImVec2(0, 4));
			ImGui::TextDisabled("Presets change the controls. Save below to apply on restart.");
            if (ImGui::Button("Game defaults")) {
                productionOutputMultiplier = 1;
                productionOptions = {};
                factoryInputStorageMinimum = factoryOutputStorageMinimum = 0;
            }
            ImGui::SameLine();
            if (ImGui::Button("Double output")) {
                productionOutputMultiplier = 2;
                productionOptions = {};
                factoryInputStorageMinimum = factoryOutputStorageMinimum = 0;
            }
            ImGui::SameLine();
            if (ImGui::Button("Revert edits")) {
                productionOutputMultiplier = savedProductionOutputMultiplier;
                productionOptions = savedProductionOptions;
                factoryInputStorageMinimum = savedFactoryInputStorageMinimum;
                factoryOutputStorageMinimum = savedFactoryOutputStorageMinimum;
            }
            navigation.focus("Saved production profiles", true);
            if (ImGui::CollapsingHeader("Saved production profiles")) {
                static int slot = 0;
                static std::string note;
                const char* slots[] = {"Profile 1", "Profile 2", "Profile 3"};
                if (ImGui::Combo("Slot", &slot, slots, 3)) note.clear();
                const auto key = std::to_wstring(slot + 1);
                if (ImGui::Button("Store current controls")) {
                    std::wstring data = L"v2 " + std::to_wstring(productionOutputMultiplier) + L" " +
                        std::to_wstring(factoryInputStorageMinimum) + L" " + std::to_wstring(factoryOutputStorageMinimum) +
                        L" " + productionOptions.encode();
                    note = !prefsPath.empty() && WritePrivateProfileStringW(L"Production", key.c_str(), data.c_str(), prefsPath.c_str())
                        ? "Profile stored locally." : "Could not store profile.";
                }
                ImGui::SameLine();
                if (ImGui::Button("Load into controls")) {
                    wchar_t text[128] = {};
                    if (!prefsPath.empty()) GetPrivateProfileStringW(L"Production", key.c_str(), L"", text, 128, prefsPath.c_str());
                    if (Production::parseProfile(text, productionOutputMultiplier, factoryInputStorageMinimum,
                                                 factoryOutputStorageMinimum, productionOptions)) {
                        note = "Loaded. Save production settings below to apply after restart.";
                    } else note = "Empty or invalid profile.";
                }
                ImGui::TextWrapped("%s", note.c_str());
            }
            ImGui::Text("Output Amount Per Cycle");
			RestartRequiredMarker("##restart_production_output");
			ImGui::SetNextItemWidth(420.0f);
			ImGui::SliderInt("Goods per cycle##production_output", &productionOutputMultiplier, 1, 20, "%d", ImGuiSliderFlags_AlwaysClamp);
			ImGui::TextDisabled("Applies to outputs that normally produce one unit per cycle.");

			ImGui::Dummy(ImVec2(0, 4));
			ImGui::Separator();
			navigation.focus("Production speed", false);
            ImGui::Text("Production speed");
            RestartRequiredMarker("##restart_production_speed");
            ImGui::SetNextItemWidth(260);
            ImGui::SliderInt("Cycle speed", &productionOptions.speed, 1, 5, "%dx", ImGuiSliderFlags_AlwaysClamp);
            ImGui::TextDisabled("91 supported factories. Cycle times round to whole seconds.");

            ImGui::Dummy(ImVec2(0, 6));
            ImGui::Separator();
            navigation.focus("Factory efficiency", false);
            ImGui::Text("Factory efficiency");
            RestartRequiredMarker("##restart_efficiency");
            auto chooseCut = [](const char* label, int& cut) {
                const char* choices[] = {"Normal", "25% less", "50% less", "75% less"};
                int index = cut / 25;
                ImGui::SetNextItemWidth(260);
                if (ImGui::Combo(label, &index, choices, 4)) cut = index * 25;
            };
            chooseCut("Inputs per cycle", productionOptions.inputCut);
            chooseCut("Workforce required", productionOptions.labourCut);
            ImGui::TextDisabled("Supported quantities round up. Single units stay at one.");
            ImGui::Dummy(ImVec2(0, 6));
            ImGui::Separator();
            navigation.focus("Factory Storage Capacity", false);
            ImGui::Text("Factory and warehouse storage");
            ImGui::SetNextItemWidth(260);
            ImGui::SliderInt("Minimum per warehouse", &productionOptions.warehouse, 0, 2000,
                             productionOptions.warehouse ? "%d goods" : "Off", ImGuiSliderFlags_AlwaysClamp);
			RestartRequiredMarker("##restart_factory_storage");
			ImGui::SetNextItemWidth(260.0f);
			ImGui::SliderInt("Minimum factory input buffer##factory_input_storage", &factoryInputStorageMinimum, 0, 500, factoryInputStorageMinimum == 0 ? "Off" : "%d goods", ImGuiSliderFlags_AlwaysClamp);
			ImGui::SetNextItemWidth(260.0f);
			ImGui::SliderInt("Minimum factory output buffer##factory_output_storage", &factoryOutputStorageMinimum, 0, 1000, factoryOutputStorageMinimum == 0 ? "Off" : "%d goods", ImGuiSliderFlags_AlwaysClamp);
			ImGui::TextDisabled("Larger capacities stay unchanged. Set a minimum to zero to disable it.");

			navigation.focus("Production planner", true);
            if (ImGui::CollapsingHeader("Production planner")) {
                static int factories = 1, seconds = 60, inputs = 1, supply = 10;
                if (ImGui::BeginTable("plannerInputs", ImGui::GetContentRegionAvail().x > 460 ? 2 : 1)) {
                    auto field = [](const char* label, int& value, int low, int high) {
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(label);
                        ImGui::SetNextItemWidth(-1);
                        ImGui::PushID(label);
                        ImGui::SliderInt("##value", &value, low, high, "%d", ImGuiSliderFlags_AlwaysClamp);
                        ImGui::PopID();
                    };
                    field("Factories", factories, 1, 100);
                    field("Cycle (seconds)", seconds, 1, 600);
                    field("Inputs per cycle", inputs, 0, 20);
                    field("Supply per minute", supply, 0, 2000);
                    ImGui::EndTable();
                }
                auto plan = Planning::estimate(factories, seconds, productionOutputMultiplier,
                    productionOptions.speed, inputs, supply, productionOptions.inputCut);
                ImGui::Text("Effective cycle    %d seconds", Planning::cycleSeconds(seconds, productionOptions.speed));
                ImGui::TextWrapped("Per minute    Demand %.2f    Output %.2f", plan.demand, plan.output);
                if (plan.shortfall > 0)
                    ImGui::TextColored(ImVec4(1,.55f,.35f,1), "Short by %.2f inputs per minute", plan.shortfall);
                else ImGui::TextColored(highlight, "Supply covers input demand");
            }
            const bool productionSettingsDirty = productionOutputMultiplier != savedProductionOutputMultiplier
				|| productionOptions != savedProductionOptions
				|| factoryInputStorageMinimum != savedFactoryInputStorageMinimum
				|| factoryOutputStorageMinimum != savedFactoryOutputStorageMinimum;
			if (ImGui::Button("Save production settings for next launch", ImVec2(300.0f, 36.0f)))
				saveProductionSettings();
			if (productionSettingsDirty)
				ImGui::TextColored(ImVec4(0.95f, 0.72f, 0.25f, 1.0f), "Unsaved change: save it, then restart Anno 1800 to apply.");
			ImGui::TextWrapped("%s", productionSettingsStatus.c_str());

			ImGui::Dummy(ImVec2(0, 4));
			ImGui::Separator();
			navigation.focus("Selected Building Pause", false);
            ImGui::Text("Selected Building Pause");
			if (ImGui::Button("Toggle production pause", ImVec2(220.0f, 36.0f)))
				sendCommand("if ts.Selection.Object ~= nil and ts.Selection.Object.Pausable ~= nil then ts.Selection.Object.Pausable.TogglePause() end");
			ImGui::TextDisabled("Toggles pause for the currently selected pausable object. Check the building in-game to confirm its new state.");
		}

		if (openPanel("Population"))
		{
			loadResidenceDensitySetting();

            static ULONGLONG nextRefresh = 0;
            ImGui::Checkbox("Refresh every 10 seconds while visible", &autoPopulation);
            if (autoPopulation && GetTickCount64() >= nextRefresh && commands.idle()) {
                nextRefresh = GetTickCount64() + 10000;
                requestPopulationSnapshot();
            }

			navigation.focus("Workforce planner", true);
            if (ImGui::CollapsingHeader("Workforce planner")) {
                static int available[IM_ARRAYSIZE(populationTiers)] = {};
                static int needed[IM_ARRAYSIZE(populationTiers)] = {};
                static bool shortages = false;
                ImGui::TextWrapped("Enter workforce from the island statistics. Entries last for this session and do not follow island changes.");
                ImGui::Checkbox("Show shortages only", &shortages);
                ImGui::SameLine();
                if (ImGui::Button("Clear estimates")) {
                    for (auto& n : available) n = 0;
                    for (auto& n : needed) n = 0;
                    shortages = false;
                }
                if (ImGui::BeginTable("workforce", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders)) {
                    for (auto label : {"Tier", "Available", "Required", "Balance"}) ImGui::TableSetupColumn(label);
                    ImGui::TableHeadersRow();
                    for (int i = 0; i < IM_ARRAYSIZE(populationTiers); ++i) {
                        if (shortages && available[i] >= needed[i]) continue;
                        ImGui::PushID(i);
                        ImGui::TableNextColumn(); ImGui::TextUnformatted(populationTiers[i].name);
                        ImGui::TableNextColumn(); ImGui::SetNextItemWidth(-1);
                        ImGui::InputInt("##available", &available[i], 0, 0);
                        ImGui::TableNextColumn(); ImGui::SetNextItemWidth(-1);
                        ImGui::InputInt("##required", &needed[i], 0, 0);
                        available[i] = (std::max)(0, available[i]);
                        needed[i] = (std::max)(0, needed[i]);
                        int balance = available[i] - needed[i];
                        ImGui::TableNextColumn();
                        ImGui::TextColored(balance < 0 ? ImVec4(1,.55f,.35f,1) : highlight, "%+d", balance);
                        ImGui::PopID();
                    }
                    ImGui::EndTable();
                }
            }
            navigation.focus("Population Density & Workforce", false);
            ImGui::Text("Population Density & Workforce");
			RestartRequiredMarker("##restart_residence_density");
			ImGui::Separator();
			ImGui::TextWrapped("Scale the maximum residents in supported homes. More residents provide more workforce and also increase goods demand.");
			ImGui::SetNextItemWidth(420.0f);
			ImGui::SliderInt("Residents per home##residence_density", &residenceDensityPercent, 100, 500, "%d%%");
			ImGui::TextDisabled("100%% is the game default. This changes residence capacity; residents move in through the normal game process.");
			ImGui::TextDisabled("The Production output setting only affects factories whose original output amount is 1, so some goods may still need separate production changes.");
			const bool residenceDensityDirty = residenceDensityPercent != savedResidenceDensityPercent;
			if (ImGui::Button("Save density setting for next launch", ImVec2(280.0f, 36.0f)))
				saveResidenceDensitySetting();
			if (residenceDensityDirty)
				ImGui::TextColored(ImVec4(0.95f, 0.72f, 0.25f, 1.0f), "Unsaved change: save it, then restart Anno 1800 to apply.");
			else
				ImGui::TextDisabled("%s", residenceDensitySettingsStatus.c_str());
			ImGui::Dummy(ImVec2(0, 4));
			ImGui::Separator();
			navigation.focus("Island Population Overview", false);
            ImGui::Text("Island Population Overview");
			ImGui::TextWrapped("Select a residence on your island, then refresh to see population and household details.");
			ImGui::BeginDisabled(populationPending || !commands.idle());
            if (ImGui::Button("Refresh population snapshot", ImVec2(230.0f, 36.0f))) {
                nextRefresh = GetTickCount64() + 10000;
                requestPopulationSnapshot();
            }
            ImGui::EndDisabled();
			ImGui::SameLine();
			if (hasIslandPopulationTotal)
				ImGui::Text("Island population: %d", islandPopulationTotal);
			else
				ImGui::TextDisabled("Island population: N/A");
			if (!populationPending && hasIslandPopulationTotal) {
                long long sum = 0;
                int known = 0;
                for (const auto& tier : populationTiers) if (tier.hasResidents) {
                    sum += tier.residents;
                    ++known;
                }
                if (!known) ImGui::TextDisabled("Tier breakdown unavailable. Total has not been cross-checked.");
                else if (sum == islandPopulationTotal)
                    ImGui::TextColored(highlight, "Reported tiers add up to %d residents.", islandPopulationTotal);
                else ImGui::TextWrapped("Reported tiers total %lld. Island total is %d. Some tiers may be missing or inconsistent.", sum, islandPopulationTotal);
            }
            if (ImGui::BeginTable("population_tiers", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchSame))
			{
				ImGui::TableSetupColumn("Resident tier");
				ImGui::TableSetupColumn("Residents");
				ImGui::TableSetupColumn("Need satisfaction");
				ImGui::TableHeadersRow();
				for (int i = 0; i < IM_ARRAYSIZE(populationTiers); ++i)
				{
					ImGui::TableNextRow();
					ImGui::TableNextColumn(); ImGui::TextUnformatted(populationTiers[i].name);
					ImGui::TableNextColumn();
					if (populationTiers[i].hasResidents) ImGui::Text("%d", populationTiers[i].residents); else ImGui::TextDisabled("N/A");
					ImGui::TableNextColumn();
					if (populationTiers[i].hasSatisfaction) ImGui::Text("%.1f", populationTiers[i].satisfaction); else ImGui::TextDisabled("N/A");
				}
				ImGui::EndTable();
			}
			ImGui::Dummy(ImVec2(0, 4));
			ImGui::Separator();
			ImGui::Text("Selected Residence");
			if (hasResidenceCount || hasResidenceMaximum || hasResidenceWorkforce || hasResidenceHappiness)
			{
				auto metric = [](const char* name, bool present, double value, const char* format) {
                    ImGui::TextUnformatted(name);
                    ImGui::SameLine();
                    if (present) ImGui::Text(format, value);
                    else ImGui::TextDisabled("N/A");
                };
                metric("Residents", hasResidenceCount, selectedResidenceCount, "%.0f");
                metric("Capacity", hasResidenceMaximum, selectedResidenceMaximum, "%.0f");
                metric("Workforce", hasResidenceWorkforce, selectedResidenceWorkforce, "%.1f");
                metric("Happiness", hasResidenceHappiness, selectedResidenceHappiness, "%.1f");
			}
			else
				ImGui::TextDisabled("Select a residence and refresh to read its details.");
			ImGui::TextWrapped("%s", populationSnapshotStatus.c_str());
			ImGui::TextDisabled("N/A means that value was not returned by the current game API query. Refresh after changing islands.");
		}

		if (openPanel("World"))
		{
			loadInfluenceSetting();
			navigation.focus("Influence Management", false);
            ImGui::Text("Influence Management");
			RestartRequiredMarker("##restart_influence");
			ImGui::Separator();
			ImGui::TextWrapped("Set the influence generated by supported residences. The game adds it through its normal influence system; this does not set the current balance directly.");
			ImGui::SetNextItemWidth(420.0f);
			ImGui::SliderInt("Influence per residence##influence_per_residence", &influencePerResidence, 0, 50, "%d points");
			ImGui::TextDisabled("0 uses the game or another mod's residence values. Values above 0 override supported residence influence amounts.");
			const bool influenceSettingsDirty = influencePerResidence != savedInfluencePerResidence;
			if (ImGui::Button("Save influence setting for next launch", ImVec2(300.0f, 36.0f)))
				saveInfluenceSetting();
			if (influenceSettingsDirty)
				ImGui::TextColored(ImVec4(0.95f, 0.72f, 0.25f, 1.0f), "Unsaved change: save it, then restart Anno 1800 to apply.");
			else
				ImGui::TextDisabled("%s", influenceSettingsStatus.c_str());
			ImGui::Dummy(ImVec2(0, 4));
			ImGui::Separator();
			ImGui::TextDisabled("Influence is generated by supported base-game, regional, Hacienda, and High Life residences. Other mods that edit the same residence influence values may conflict.");
		}

		if (openPanel("Buildings"))
		{
			loadBuildingRangeSettings();
			navigation.focus("Building Controls", false);
            ImGui::Text("Building Controls");
			ImGui::Separator();
			ImGui::TextWrapped("Coverage settings change global service ranges through XML and apply after restarting Anno 1800.");
			ImGui::Dummy(ImVec2(0, 4));
			ImGui::Text("Coverage & Services");
			ImGui::Separator();
			ImGui::Text("Marketplace coverage");
			RestartRequiredMarker("##restart_market_range");
			ImGui::Checkbox("Double Marketplace, Bazaar, and Canteen range##marketplace_range", &marketplaceRangeBoostEnabled);
			ImGui::TextDisabled("Doubles both the full-satisfaction and no-satisfaction distances for supported Market buildings.");
			ImGui::Dummy(ImVec2(0, 4));
			ImGui::Text("Electricity coverage");
			RestartRequiredMarker("##restart_electricity_range");
			ImGui::Checkbox("Double power plant network radius##electricity_range", &electricityRangeBoostEnabled);
			ImGui::TextDisabled("Applies to supported oil, gas, fuel, colony, and dam power plants.");
			ImGui::Dummy(ImVec2(0, 4));
			ImGui::Text("Emergency services");
			RestartRequiredMarker("##restart_emergency_ranges");
			ImGui::Checkbox("Double fire station coverage##fire_range", &fireRangeBoostEnabled);
			ImGui::SameLine();
			ImGui::Checkbox("Double police coverage##police_range", &policeRangeBoostEnabled);
			ImGui::Checkbox("Double hospital coverage##hospital_range", &hospitalRangeBoostEnabled);
			ImGui::TextDisabled("Includes supported Old World, New World, and Enbesa institutions; incident protection and service coverage both increase where defined.");
			ImGui::Dummy(ImVec2(0, 4));
			ImGui::Text("Education");
			RestartRequiredMarker("##restart_education_range");
			ImGui::Checkbox("Double school, university, and Samba School range##education_range", &educationRangeBoostEnabled);
			ImGui::Dummy(ImVec2(0, 4));
			ImGui::Text("Other resident services");
			RestartRequiredMarker("##restart_resident_services_range");
			ImGui::Checkbox("Double pub, church, cabaret, and regional service ranges##resident_services_range", &residentServicesRangeBoostEnabled);
			ImGui::Dummy(ImVec2(0, 4));
			ImGui::Text("Item building influence radius");
			RestartRequiredMarker("##restart_item_building_radius");
			ImGui::Checkbox("Double Trade Union, Town Hall, Harbourmaster's Office, and Docklands Main Wharf item radius##item_building_radius", &itemBuildingRadiusBoostEnabled);
			ImGui::TextDisabled("Increases the reach of items equipped in these buildings, including Trade Union and Town Hall specialists.");
			const bool buildingRangeSettingsDirty = marketplaceRangeBoostEnabled != savedMarketplaceRangeBoostEnabled
				|| electricityRangeBoostEnabled != savedElectricityRangeBoostEnabled
				|| fireRangeBoostEnabled != savedFireRangeBoostEnabled
				|| policeRangeBoostEnabled != savedPoliceRangeBoostEnabled
				|| hospitalRangeBoostEnabled != savedHospitalRangeBoostEnabled
				|| educationRangeBoostEnabled != savedEducationRangeBoostEnabled
				|| residentServicesRangeBoostEnabled != savedResidentServicesRangeBoostEnabled
				|| itemBuildingRadiusBoostEnabled != savedItemBuildingRadiusBoostEnabled;
			if (ImGui::Button("Save building coverage for next launch", ImVec2(300.0f, 36.0f)))
				saveBuildingRangeSettings();
			if (buildingRangeSettingsDirty)
				ImGui::TextColored(ImVec4(0.95f, 0.72f, 0.25f, 1.0f), "Unsaved change: save it, then restart Anno 1800 to apply.");
			else
				ImGui::TextDisabled("%s", buildingRangeSettingsStatus.c_str());
			ImGui::Dummy(ImVec2(0, 4));
			ImGui::Separator();
			ImGui::TextDisabled("More service ranges can be added after their asset fields are confirmed.");
		}

		if (openPanel("Trade"))
		{
			navigation.focus("Ship View", false);
            ImGui::Text("Ship View");
			ImGui::Separator();
			ImGui::TextWrapped("Your ships and their current trade route assignments. Select Refresh after loading a save or changing routes.");

            static int interval = 30;
            static ULONGLONG lastQuery = 0;
            ImGui::Checkbox("Refresh fleet while Trade is open", &monitorFleet);
            if (monitorFleet) ImGui::SliderInt("Interval", &interval, 10, 120, "%d seconds", ImGuiSliderFlags_AlwaysClamp);
            const auto now = GetTickCount64();
            ImGui::BeginDisabled(shipViewQueryPending || !commands.idle());
            bool refreshFleet = ImGui::Button("Refresh ship view", ImVec2(180.0f, 32.0f));
            ImGui::EndDisabled();
            if (refreshFleet || (monitorFleet && !shipViewQueryPending && commands.idle() &&
                (!lastQuery || now - lastQuery >= ULONGLONG(interval) * 1000))) {
                lastQuery = now;
                requestShipViewSnapshot();
            }
            ImGui::TextWrapped("%s", fleetCount.c_str());
            ImGui::TextWrapped("%s", shipViewStatus.c_str());
			ImGui::Dummy(ImVec2(0, 4));
			static ImGuiTextFilter fleetFilter;
            static int routeFilter = 0;
            int idle = 0, paused = 0;
            for (const auto& ship : shipViewRows) {
                if (ship.route.empty()) ++idle;
                else if (ship.paused) ++paused;
            }
            if (!fleetLoaded || shipViewRows.empty()) ImGui::TextDisabled("Ship count unavailable");
            else ImGui::Text("%d listed   |   %d unassigned   |   %d on paused routes", int(shipViewRows.size()), idle, paused);
            fleetFilter.Draw("Ship or route", 240);
            const char* filters[] = {"All ships", "Unassigned", "Active routes", "Paused routes"};
            ImGui::Combo("Route filter", &routeFilter, filters, 4);
            int matches = 0;
            const bool showShipViewContents = ImGui::BeginChild("TradeShipView", ImVec2(0.0f, 330.0f), true);
			if (showShipViewContents)
			{
				ImGui::Text("Ship"); ImGui::SameLine(250.0f); ImGui::Text("GUID"); ImGui::SameLine(340.0f); ImGui::Text("Trade route / state");
				ImGui::Separator();
				for (const ShipViewRow& ship : shipViewRows)
				{
					const int state = ship.route == "Unknown" ? 4 : ship.route.empty() ? 1 : ship.paused ? 3 : 2;
                    if (routeFilter && routeFilter != state) continue;
                    if (!fleetFilter.PassFilter((ship.name + " " + ship.route).c_str())) continue;
                    ++matches;
                    ImGui::TextUnformatted(ship.name.c_str());
					ImGui::SameLine(250.0f); if (ship.guid) ImGui::Text("%d", ship.guid); else ImGui::TextDisabled("-");
					ImGui::SameLine(340.0f);
					if (ship.route.empty()) ImGui::TextDisabled("No route assigned");
					else ImGui::Text("%s%s", ship.route.c_str(), ship.paused ? " (paused)" : "");
				}
				if (!matches && !shipViewRows.empty()) ImGui::TextDisabled("No matching ships.");
                if (!fleetLoaded)
					ImGui::TextDisabled("No ship snapshot yet. Refresh to query the current session.");
			}
			ImGui::EndChild();
			ImGui::TextDisabled("Cargo contents and route editing will follow once their game interfaces are verified.");
		}

		if (openPanel("Diplomacy"))
		{
			navigation.focus("Diplomacy", false);
            ImGui::Text("Diplomacy");
			ImGui::Separator();
			ImGui::TextWrapped("Select an AI-owned island, ship, or building in the game, then refresh to target that opponent.");
			static ULONGLONG requested = 0;
            static int adjustment = 10;
            static std::string lastRequest;
            ImGui::BeginDisabled(!commands.idle());
            if (ImGui::Button("Refresh selected opponent", ImVec2(210.0f, 32.0f))) {
                requested = GetTickCount64();
                requestDiplomacySnapshot();
            }
            ImGui::EndDisabled();
            if (requested && diplomacyTargetId < 0) readDiplomacySnapshot();
            if (requested && GetTickCount64() - requested > 30000) {
                requested = 0;
                diplomacyTargetId = -1;
                diplomacyStatus = "Selection expired. Refresh before sending.";
            }
            if (diplomacyTargetId >= 0)
                ImGui::Text("Target: %s  (ID %d)", diplomacyTargetName.c_str(), diplomacyTargetId);
            ImGui::TextWrapped("%s", diplomacyStatus.c_str());
            ImGui::BeginDisabled(diplomacyTargetId < 0 || !commands.idle());
            for (int amount : {10, -10}) {
                if (amount < 0) ImGui::SameLine();
                if (ImGui::Button(amount > 0 ? "+10 opinion" : "-10 opinion")) {
                    adjustment = amount;
                    ImGui::OpenPopup("Confirm opinion request");
                }
            }
            ImGui::EndDisabled();
            if (ImGui::BeginPopupModal("Confirm opinion request", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                if (diplomacyTargetId < 0) ImGui::CloseCurrentPopup();
                else {
                    ImGui::Text("%s (ID %d)    Opinion %+d", diplomacyTargetName.c_str(), diplomacyTargetId, adjustment);
                    if (ImGui::Button("Send request")) {
                        sendCommand("ts.Participants.SetChangeParticipantReputationTo(" + std::to_string(diplomacyTargetId)
                            + ", ts.Participants.GetGetCurrentParticipantID(), " + std::to_string(adjustment) + ")");
                        lastRequest = diplomacyTargetName + "  " + (adjustment > 0 ? "+10" : "-10");
                        requested = 0;
                        diplomacyTargetId = -1;
                        diplomacyStatus = "Refresh to select a target again.";
                        ImGui::CloseCurrentPopup();
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
            if (!lastRequest.empty()) ImGui::Text("Last requested: %s", lastRequest.c_str());
            ImGui::TextDisabled("Actions use the opponent captured by the last refresh. Multiplayer behavior is not verified.");
		}

		if (openPanel("Expeditions"))
		{
			navigation.focus("Expeditions", false);
            ImGui::Text("Expeditions");
			ImGui::Separator();
			ImGui::TextWrapped("Open the expedition in the game overview, then use the first button.");
            ImGui::BeginDisabled(checksLeft || !commands.idle());
            if (ImGui::Button("Complete expedition in overview")) expeditionRequest("overview");
            if (ImGui::Button("Complete expedition on selected ship")) expeditionRequest("ship");
            if (ImGui::Button("Complete all active expeditions")) expeditionRequest("all");
            if (ImGui::Button("Refresh expedition count")) expeditionRequest("check");
            ImGui::EndDisabled();
            ImGui::TextWrapped("%s", expeditionStatus.c_str());
		}

		if (openPanel("Research"))
		{
			navigation.focus("Research", false);
            ImGui::Text("Research");
			ImGui::Separator();
			ImGui::TextWrapped("Finish the research project currently in progress.");
			if (ImGui::Button("Complete current research", ImVec2(230.0f, 36.0f)))
				sendCommand("ts.Research.SetSkipCraftingTimeCheat()");
			ImGui::TextDisabled("This uses the same game cheat command as the Research completion control in Cheats.");
		}

		if (openPanel("Cheats"))
		{
		if (!navigation.target.empty()) ImGui::SetNextItemOpen(true);
        if (ImGui::CollapsingHeader("CHEATS", ImGuiTreeNodeFlags_DefaultOpen))
		{
			navigation.focus("Common", true);
            if (ImGui::TreeNode("Common"))
			{
				if (ImGui::Checkbox("Ignore fertility requirements##cheat_fertilities", &bES_active0))
					sendCommand("ts.Cheat.GlobalCheats.ToggleIgnoreFertilities()");

				if (ImGui::Checkbox("Ignore electricity requirements##cheat_electricity", &bES_active2))
					sendCommand("ts.Cheat.GlobalCheats.ToggleElectricity()");

				if (ImGui::Checkbox("Ignore upgrade requirements##cheat_upgrade_check", &bES_active3))
					sendCommand("ts.Cheat.GlobalCheats.ToggleUpgradeCheck()");

				//if (ImGui::Checkbox("##4", &bES_active3)) { sendCommand("ts.Cheat.GlobalCheats.ToggleIgnoreBuildingCosts()"); }
				//ImGui::SameLine(90);
				//ImGui::Text("Toggle ignore building costs");

				//if (ImGui::Checkbox("##5", &bES_active4)) { sendCommand("ts.Cheat.GlobalCheats.ToggleProductivity()"); }
				//ImGui::SameLine(90);
				//ImGui::Text("Toggle productivity");

				if (ImGui::Button("Set##6")) { sendCommand("ts.Participants.CheatTotalTrade()"); }
				ImGui::SameLine(90);
				ImGui::Text("Total trade");

				if (ImGui::Button("Set##7")) { sendCommand("ts.Participants.CheatTotalWar()"); }
				ImGui::SameLine(90);
				ImGui::Text("Total war");

				ImGui::TreePop();
			}
			navigation.focus("Items", true);
            if (ImGui::TreeNode("Items"))
			{
				static int i0 = 100000;
				if (ImGui::Button("Add##1")) { sendCommand("ts.Area.Current.Economy.AddAmount(1010017, " + std::to_string(i0) + ")"); }
				ImGui::SameLine(90);
				ImGui::SetNextItemWidth(125);
				ImGui::InputInt(" coins to current economy##inputi0", &i0);

				static int i2 = 0;
				static bool i2_scroll = false;
				if (ImGui::Button("Add##3")) { std::string guid = (guids[i2]); sendCommand("ts.Selection.Object.ItemContainer.SetEquipSlot(0, -1)\r\nts.Selection.Object.ItemContainer.SetClearSlot(0)\r\nts.Selection.Object.ItemContainer.SetCheatItemInSlot(" + guid + ", 1)"); }
				ImGui::SameLine(90);
				ImGui::SetNextItemWidth(125);
				if (ImGui::BeginCombo(" (GUID) to current selected ship##inputi2", items[i2])) {
					// Scroll to selected item on popup open or after keyboard navigation.
					// Proportional scroll based on GetScrollMaxY() avoids coordinate-system
					// confusion (GetCursorPosY is scroll-relative inside a popup window).
					// SetScrollHereY then fine-tunes to exact center once the item is in range.
					if (ImGui::IsWindowAppearing()) i2_scroll = true;
					if (i2_scroll) {
						float max_scroll = ImGui::GetScrollMaxY();
						ImGui::SetScrollY(max_scroll > 0.0f
							? ((float)i2 / IM_ARRAYSIZE(items)) * max_scroll
							: i2 * ImGui::GetTextLineHeightWithSpacing());
					}
					ImGuiListClipper clipper;
					clipper.Begin(IM_ARRAYSIZE(items));
					while (clipper.Step()) {
						for (int j = clipper.DisplayStart; j < clipper.DisplayEnd; j++) {
							bool selected = (j == i2);
							if (ImGui::Selectable(items[j], selected))
								i2 = j;
							if (selected && i2_scroll) {
								ImGui::SetScrollHereY(0.5f);
								i2_scroll = false;
							}
						}
					}
					clipper.End();
					ImGui::EndCombo();
				}

				// First-letter keyboard navigation: press a letter to jump to the first item
				// starting with that letter; press the same letter again to cycle to the next.
				// WantTextInput is true only when an InputInt/InputText field is being edited.
				if (!ImGui::GetIO().WantTextInput) {
					ImGuiIO& io = ImGui::GetIO();
					for (int k = 0; k < io.InputQueueCharacters.Size; k++) {
						ImWchar wc = io.InputQueueCharacters[k];
						if (wc < 32 || wc > 126) continue;
						char lower = (char)tolower((unsigned char)wc);
						if (lower < 'a' || lower > 'z') continue;
						int i2_before = i2;
						// If already on a match, start from the next index to cycle
						int start = (items[i2][0] && tolower((unsigned char)items[i2][0]) == lower)
							? i2 + 1 : 0;
						bool found = false;
						for (int j = start; j < IM_ARRAYSIZE(items); j++) {
							if (items[j][0] && tolower((unsigned char)items[j][0]) == lower) {
								i2 = j; found = true; break;
							}
						}
						if (!found && start > 0) {
							// Wrap: no more matches after current, restart from beginning
							for (int j = 0; j < start; j++) {
								if (items[j][0] && tolower((unsigned char)items[j][0]) == lower) {
									i2 = j; break;
								}
							}
						}
						if (i2 != i2_before) i2_scroll = true;
					}
				}

				if (ImGui::Button("Add##4")) { sendCommand("ts.Selection.Object.ItemContainer.SetEquipSlot(0, 0)\r\nts.Selection.Object.ItemContainer.SetClearSlot(0)\r\nts.Selection.Object.ItemContainer.SetClearSlot(1)\r\nts.Selection.Object.ItemContainer.SetCheatItemInSlot(1010196, 50)\r\nts.Selection.Object.ItemContainer.SetCheatItemInSlot(1010218, 50)"); }
				ImGui::SameLine(90);
				ImGui::Text("Add building materials to current selected ship");

				ImGui::TreePop();
			}
			navigation.focus("Discovery", true);
            if (ImGui::TreeNode("Discovery"))
			{
				if (ImGui::Button("Set##9")) { sendCommand("TextSources.TextSourceRoots.Discovery.ShowAll()"); }
				ImGui::SameLine(90);
				ImGui::Text("Discover whole map");

				if (ImGui::Button("Set##10")) { sendCommand("TextSources.TextSourceRoots.Discovery.HideAll()"); }
				ImGui::SameLine(90);
				ImGui::Text("Hide whole map");

				ImGui::TreePop();
			}
			navigation.focus("Completion", true);
            if (ImGui::TreeNode("Completion"))
			{
				ImGui::TextWrapped("These actions use the game's cheat commands. Select the relevant shipyard or monument before using its button.");
				if (ImGui::Button("Complete ship in selected shipyard##complete_ship", ImVec2(300.0f, 30.0f)))
					sendCommand("if ts.Selection.Object ~= nil and ts.Selection.Object.Shipyard ~= nil then ts.Selection.Object.Shipyard.SetCheatSkipRemainingTime() end");
				if (ImGui::Button("Advance selected monument phase##complete_monument", ImVec2(300.0f, 30.0f)))
					sendCommand("if ts.Selection.Object ~= nil and ts.Selection.Object.Monument ~= nil then ts.Selection.Object.Monument.SetCheatUpgradeMicro() end");
				ImGui::TextDisabled("Monument phases may need multiple presses.");
				if (ImGui::Button("Complete current research##complete_research", ImVec2(300.0f, 30.0f)))
					sendCommand("ts.Research.SetSkipCraftingTimeCheat()");
				ImGui::TreePop();
			}
			navigation.focus("Weather", true);
            if (ImGui::TreeNode("Weather"))
			{
				if (ImGui::Button("Change##11")) { sendCommand("ts.Weather.SetChangeWind()"); }
				ImGui::SameLine(90);
				ImGui::Text("Toggle wind direction");

				ImGui::TreePop();
			}
			//if (ImGui::TreeNode("Incidents"))
			//{
			//	if (ImGui::Button("Toggle##12")) { sendCommand("ts.Cheat.GlobalCheats.ToggleIncidents()"); }
			//	ImGui::SameLine(90);
			//	ImGui::Text("Toggle incidents");
			//
			//	if (ImGui::Button("Toggle##13")) { sendCommand("ts.Incidents.ToggleSpreading()"); }
			//	ImGui::SameLine(90);
			//	ImGui::Text("Toggle incident spreading");
			//
			//	if (ImGui::Button("Toggle##14")) { sendCommand("ts.Incidents.CheatUnlockAllIncidents()"); }
			//	ImGui::SameLine(90);
			//	ImGui::Text("Unlock all incidents");
			//
			//	ImGui::TreePop();
			//}
			navigation.focus("Infection", true);
            if (ImGui::TreeNode("Infection"))
			{
				if (ImGui::Button("Burn##15")) { sendCommand("ts.Selection.Object.ShipIncident.CheatInfect(0)"); }
				ImGui::SameLine(90);
				ImGui::Text("Burn selected ship");

				if (ImGui::Button("Riot##16")) { sendCommand("ts.Selection.Object.ShipIncident.CheatInfect(1)"); }
				ImGui::SameLine(90);
				ImGui::Text("Riot selected ship");

				if (ImGui::Button("Disease##17")) { sendCommand("ts.Selection.Object.ShipIncident.CheatInfect(2)"); }
				ImGui::SameLine(90);
				ImGui::Text("Disease selected ship");

				if (ImGui::Button("Freeze##18")) { sendCommand("ts.Selection.Object.ShipIncident.CheatInfect(4)"); }
				ImGui::SameLine(90);
				ImGui::Text("Freeze selected ship");

				if (ImGui::Button("Random##19")) { sendCommand("ts.Selection.Object.ShipIncident.CheatInfectRandom()"); }
				ImGui::SameLine(90);
				ImGui::Text("Random infect selected ship");

				if (ImGui::Button("Uninfect##20")) { sendCommand("ts.Selection.Object.ShipIncident.CheatEndAnyInfection()"); }
				ImGui::SameLine(90);
				ImGui::Text("Uninfect selected ship");

				ImGui::TreePop();
			}
			//if (ImGui::TreeNode("UI"))
			//{
			//	if (ImGui::Button("Set##21")) { sendCommand("ts.Interface.SetUiScreenScaling(0.7)"); }
			//	ImGui::SameLine(90);
			//	ImGui::Text("Set UI screen scaling to 70%");
			//
			//	if (ImGui::Button("Set##22")) { sendCommand("ts.Interface.SetUiScreenScaling(1.0)"); }
			//	ImGui::SameLine(90);
			//	ImGui::Text("Set UI screen scaling to 100%");
			//
			//	if (ImGui::Button("Set##23")) { sendCommand("ts.Interface.SetUiScreenScaling(1.2)"); }
			//	ImGui::SameLine(90);
			//	ImGui::Text("Set UI screen scaling to 120%");
			//
			//	ImGui::TreePop();
			//}

		}

		}

		if (openPanel("Tools"))
		{
		navigation.focus("MODDING TOOLS", true);
            if (ImGui::CollapsingHeader("MODDING TOOLS", 32))
		{

			if (ImGui::Button("Show/Hide Console")) { sendCommand("console.toggleVisibility()"); }

			if (ImGui::Button("Show/Hide File Editor")) {
				if (showModEditor) {
					showModEditor = false;
				}
				else {
					showModEditor = true;
				}
			}
		}
		}

		if (openPanel("Commands")) commands.panel();
        if (openPanel("Diagnostics")) Diagnostics::panel(commands,MENU_VERSION,renderer,highlight);
		if (openPanel("About"))
		{
			ImGui::SetNextItemWidth(220);
            ImGui::SliderFloat("Opacity", &menuOpacity, 45, 100, "%.0f%%", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SetNextItemWidth(220);
            ImGui::SliderFloat("UI scale", &uiScale, .75f, 2, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
            ImGui::Text("Anno 1800 Ultimate Mod Menu " MENU_VERSION);
			ImGui::TextDisabled("Built on the original Anno 1800 ImGui menu");
			ImGui::Separator();
			ImGui::Text("Menu development: NanuShark");
			ImGui::Text("Original work: ChrisAnd1998");
			ImGui::Text("Compatibility updates: Nikolay Gekht");
			ImGui::TextWrapped("Production XML reference: thanks to Codex101 for Production-Boosts-Updated and Slvrmane for the original Production Boosts mod. Their work helped inform this mod's FactoryBase cycle-time XML.");
			ImGui::TextWrapped("Influence XML reference: thanks to Taludas for the Combined Influence Mod for Residences, which helped us identify the residence InfluenceSource setting. This mod uses its own implementation.");
			ImGui::Dummy(ImVec2(0, 4));
			ImGui::Text("Press F%d to show or hide the menu.", toggleKey);
            ImGui::SliderInt("Toggle key", &toggleKey, 1, 12, "F%d", ImGuiSliderFlags_AlwaysClamp);
            const char* accents[] = {"Gold", "Ocean", "Jade"};
            ImGui::Combo("Accent", &accent, accents, 3);
            if (ImGui::Button("Reset controls")) {
                accent = 0;
                toggleKey = 7;
                menuOpacity = 92;
                uiScale = 1;
            }
            ImGui::SameLine();
            if (ImGui::Button("Save preferences")) {
                auto save = [](const wchar_t* name, int value) {
                    return !prefsPath.empty() && WritePrivateProfileStringW(L"Menu", name,
                        std::to_wstring(value).c_str(), prefsPath.c_str());
                };
                prefsStatus = save(L"Accent", accent) && save(L"FunctionKey", toggleKey) && save(L"Opacity", int(menuOpacity + .5f))
                    && save(L"Scale", int(uiScale * 100 + .5f)) ? "Saved to Anno1800Menu.ini" : "Could not save all preferences.";
            }
            ImGui::TextUnformatted(prefsStatus.c_str());
			ImGui::Text("Application average %.3f ms/frame (%.1f FPS)", 1000.0f / ImGui::GetIO().Framerate, ImGui::GetIO().Framerate);
		}
		ImGui::PopItemWidth();
        ImGui::EndChild();
        if (navigation.failed) ImGui::TextColored(ImVec4(1,.56f,.4f,1),"Could not save navigation preferences.");
        else if (GetTickCount64()<navigation.noticeUntil) ImGui::TextColored(highlight,"%s",navigation.notice);
        else commands.summary();
        isWindowHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
        isItemHovered = ImGui::IsAnyItemHovered();

		ImGui::End();


		///////////////////////////////////////////////////////////////////////////////// Start Mod Editor
		if (showModEditor) {

			ImGui::Begin("File Editor", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_MenuBar);
			ImGui::SetWindowSize(ImVec2(800, 600), ImGuiCond_FirstUseEver);
			if (ImGui::BeginMenuBar())
			{
				if (ImGui::BeginMenu("File"))
				{
					if (ImGui::MenuItem("Open")) {
						//openfile = true;
						fileDialog.Open();
					}

					if (ImGui::MenuItem("Save", nullptr, false, !currentFile.empty()))
					{
						savefile = true;
					}

					if (ImGui::MenuItem("Quit", "Alt-F4"))
						showModEditor = false;

					ImGui::EndMenu();

				}
				if (ImGui::BeginMenu("Edit"))
				{
					bool ro = editor.IsReadOnly();
					if (ImGui::MenuItem("Read-only mode", nullptr, &ro))
						editor.SetReadOnly(ro);
					ImGui::Separator();

					if (ImGui::MenuItem("Undo", "ALT-Backspace", nullptr, !ro && editor.CanUndo()))
						editor.Undo();
					if (ImGui::MenuItem("Redo", "Ctrl-Y", nullptr, !ro && editor.CanRedo()))
						editor.Redo();

					ImGui::Separator();

					if (ImGui::MenuItem("Copy", "Ctrl-C", nullptr, editor.HasSelection()))
						editor.Copy();
					if (ImGui::MenuItem("Cut", "Ctrl-X", nullptr, !ro && editor.HasSelection()))
						editor.Cut();
					if (ImGui::MenuItem("Delete", "Del", nullptr, !ro && editor.HasSelection()))
						editor.Delete();
					if (ImGui::MenuItem("Paste", "Ctrl-V", nullptr, !ro && ImGui::GetClipboardText() != nullptr))
						editor.Paste();

					ImGui::Separator();

					if (ImGui::MenuItem("Select all", nullptr, nullptr))
						editor.SetSelection(TextEditor::Coordinates(), TextEditor::Coordinates(editor.GetTotalLines(), 0));

					ImGui::EndMenu();
				}

				if (ImGui::BeginMenu("Palette"))
				{
					if (ImGui::MenuItem("Dark palette"))
						editor.SetPalette(TextEditor::GetDarkPalette());
					if (ImGui::MenuItem("Dark palette"))
						editor.SetPalette(TextEditor::GetMarianaPalette());
					if (ImGui::MenuItem("Light palette"))
						editor.SetPalette(TextEditor::GetLightPalette());
					if (ImGui::MenuItem("Retro blue palette"))
						editor.SetPalette(TextEditor::GetRetroBluePalette());
					ImGui::EndMenu();
				}

				if (ImGui::BeginMenu("Language"))
				{
					//if (ImGui::MenuItem("XML"))
						//editor.SetLanguageDefinition(TextEditor::LanguageDefinition::XML());
					if (ImGui::MenuItem("C++"))
						editor.SetLanguageDefinition(TextEditor::LanguageDefinition::CPlusPlus());
					if (ImGui::MenuItem("HLSL"))
						editor.SetLanguageDefinition(TextEditor::LanguageDefinition::HLSL());
					if (ImGui::MenuItem("GLSL"))
						editor.SetLanguageDefinition(TextEditor::LanguageDefinition::GLSL());
					if (ImGui::MenuItem("Python"))
						editor.SetLanguageDefinition(TextEditor::LanguageDefinition::Python());
					if (ImGui::MenuItem("C"))
						editor.SetLanguageDefinition(TextEditor::LanguageDefinition::C());
					if (ImGui::MenuItem("SQL"))
						editor.SetLanguageDefinition(TextEditor::LanguageDefinition::SQL());
					if (ImGui::MenuItem("Angel Script"))
						editor.SetLanguageDefinition(TextEditor::LanguageDefinition::AngelScript());
					if (ImGui::MenuItem("Lua"))
						editor.SetLanguageDefinition(TextEditor::LanguageDefinition::Lua());
					ImGui::EndMenu();





				}

				ImGui::EndMenuBar();
			}


			if (currentFile == "") {
				ImGui::Text("No file selected. [File] -> [Open]");
			}
			else {
				ImGui::TextUnformatted(currentFile.c_str());
			}

			//ImGui::TextUnformatted(currentFile.c_str());

			//editor.GetLanguageDefinitionName();


			ImGui::TextUnformatted(editorStatus.c_str());
			editor.Render("TextEditor");



			ImGui::End();


		}
		//////////////////////////////////////////////////////////////////////////////////// End Mod Editor

		///////////////////////////////////////////////////////////////////////////////// Start Open File
		fileDialog.SetTitle("Open File");
		fileDialog.SetTypeFilters({ ".xml", ".lua", ".py" });

		fileDialog.Display();

		if (fileDialog.HasSelected())
		{
			//MessageBox(NULL, fileDialog.GetSelected().string().c_str(), "", MB_OK);
			//fileEdit(fileDialog.GetSelected().string());
			fileEdit(fileDialog.GetSelected().string());
			editor.SetLanguageDefinition(TextEditor::LanguageDefinition::CPlusPlus());
			fileDialog.ClearSelected();
		}

		if (savefile) {
			//MessageBox(NULL, currentFile.c_str(), "", MB_OK);
			const auto temp = currentFile + ".anno-" + std::to_string(GetTickCount64()) + ".tmp";
            std::ofstream out(temp);
            out << editor.GetText();
            out.close();
            if (out && MoveFileExA(temp.c_str(), currentFile.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                editorStatus = "Saved";
            else {
                DeleteFileA(temp.c_str());
                editorStatus = "Save failed. Original preserved.";
            }
            savefile = false;
		}
		///////////////////////////////////////////////////////////////////////////////// End Open File

}
