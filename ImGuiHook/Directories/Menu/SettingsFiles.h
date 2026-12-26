#pragma once
#include <windows.h>
#include <string>

inline bool closeSettingsFile(FILE* stream) {
    const bool clean = !ferror(stream);
    return fclose(stream) == 0 && clean;
}

// Stage all backups before replacing anything. Preserve any backup that fails to restore.
inline bool commitProductionFiles(const std::wstring (&paths)[3], std::string& status) {
    const auto suffix = L".bak-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64());
    bool backedUp[3] = {};
    int applied = 0;
    bool ready = true;
    for (int i = 0; i < 3; ++i) {
        if (CopyFileW(paths[i].c_str(), (paths[i] + suffix).c_str(), TRUE))
            backedUp[i] = true;
        else if (GetLastError() != ERROR_FILE_NOT_FOUND) {
            ready = false;
            break;
        }
    }
    if (ready) {
        for (auto& path : paths) {
            if (!MoveFileExW((path + L".tmp").c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                break;
            ++applied;
        }
    }
    bool restored = true;
    for (int i = 2; i >= 0; --i) {
        const auto backup = paths[i] + suffix;
        if (applied < 3 && i < applied) {
            if (backedUp[i]) {
                if (!MoveFileExW(backup.c_str(), paths[i].c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                    restored = false;
            } else if (!DeleteFileW(paths[i].c_str())) restored = false;
        } else if (backedUp[i]) DeleteFileW(backup.c_str());
        if (applied < 3) DeleteFileW((paths[i] + L".tmp").c_str());
    }
    if (applied == 3) return true;
    status = restored ? "Save failed. Original settings preserved." :
        "Rollback incomplete. Check production XML and .bak-* files before restarting.";
    return false;
}
