#pragma once

#include <filesystem>
#include <string>

namespace stretchctl {

class AppPaths {
public:
    AppPaths();
    explicit AppPaths(std::filesystem::path root);

    const std::filesystem::path& root_dir() const noexcept { return root_; }
    std::filesystem::path config_dir() const { return root_ / "config"; }
    std::filesystem::path profiles_dir() const { return root_ / "profiles"; }
    std::filesystem::path backups_dir() const { return root_ / "backups"; }
    std::filesystem::path logs_dir() const { return root_ / "logs"; }
    std::filesystem::path cache_dir() const { return root_ / "cache"; }

    std::filesystem::path config_file() const { return config_dir() / "config.json"; }
    std::filesystem::path log_file() const { return logs_dir() / "stretchctl.log"; }
    std::filesystem::path last_probe_cache_file() const { return cache_dir() / "display_probe.json"; }

    bool ensure_directories(std::string& out_error) const;

    static std::filesystem::path default_root_dir();

private:
    std::filesystem::path root_;
};

} // namespace stretchctl
