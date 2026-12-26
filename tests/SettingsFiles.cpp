#include "../ImGuiHook/Directories/Menu/SettingsFiles.h"
#include <filesystem>
#include <fstream>
#include <cassert>

int main() {
    namespace fs = std::filesystem;
    auto root = fs::temp_directory_path() / ("AnnoSettingsTest-" + std::to_string(GetCurrentProcessId()));
    if (!fs::create_directory(root)) return 1;
    const std::wstring paths[] = { (root/"output").wstring(), (root/"speed").wstring(), (root/"storage").wstring() };
    std::string status;
    for (int missing = 0; missing <= 3; ++missing) {
        for (int i = 0; i < 3; ++i) {
            std::ofstream{fs::path(paths[i])} << "old";
            if (i != missing) std::ofstream{fs::path(paths[i]+L".tmp")} << "new";
        }
        bool saved = commitProductionFiles(paths, status);
        assert(saved == (missing == 3));
        for (auto& path : paths) {
            std::string data;
            std::ifstream{fs::path(path)} >> data;
            assert(data == (saved ? "new" : "old"));
            fs::remove(path);
        }
        assert(fs::is_empty(root));
    }
    fs::remove(root);
}
