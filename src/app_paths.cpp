#include "stretchctl/app_paths.hpp"

#include <cstdlib>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shlobj.h>
#endif

namespace stretchctl {

std::filesystem::path AppPaths::default_root_dir() {
#ifdef _WIN32
    PWSTR known_path = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &known_path)) && known_path) {
        std::filesystem::path p(known_path);
        CoTaskMemFree(known_path);
        return p / "StretchCTL";
    }
    if (const wchar_t* env_local = _wgetenv(L"LOCALAPPDATA")) {
        return std::filesystem::path(env_local) / "StretchCTL";
    }
    if (const wchar_t* env_profile = _wgetenv(L"USERPROFILE")) {
        return std::filesystem::path(env_profile) / "AppData" / "Local" / "StretchCTL";
    }
#else
    if (const char* home = std::getenv("HOME")) {
        return std::filesystem::path(home) / ".local" / "share" / "StretchCTL";
    }
#endif
    return std::filesystem::current_path() / "StretchCTL";
}

AppPaths::AppPaths() : root_(default_root_dir()) {}

AppPaths::AppPaths(std::filesystem::path root) : root_(std::move(root)) {}

bool AppPaths::ensure_directories(std::string& out_error) const {
    std::error_code ec;
    const std::filesystem::path dirs[] = {
        root_,
        config_dir(),
        profiles_dir(),
        backups_dir(),
        logs_dir(),
        cache_dir()
    };

    for (const auto& dir : dirs) {
        if (!std::filesystem::exists(dir, ec)) {
            if (!std::filesystem::create_directories(dir, ec) || ec) {
                out_error = "Failed to create directory '" + dir.string() + "': " + ec.message();
                return false;
            }
        } else if (!std::filesystem::is_directory(dir, ec)) {
            out_error = "Path exists and is not a directory: '" + dir.string() + "'";
            return false;
        }
    }
    return true;
}

} // namespace stretchctl
