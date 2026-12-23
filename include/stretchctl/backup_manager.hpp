#pragma once

#include "stretchctl/app_paths.hpp"
#include "stretchctl/types.hpp"

#include <functional>
#include <string>
#include <vector>

namespace stretchctl {

class BackupManager {
public:
    static constexpr int kCurrentSchemaVersion = 1;

    explicit BackupManager(const AppPaths& paths);

    static BackupSnapshot capture_snapshot(const std::vector<MonitorInfo>& monitors,
                                           const std::string& note = "");

    bool save(const BackupSnapshot& snapshot, std::string& out_error) const;
    bool load(const std::string& id, BackupSnapshot& out_snapshot, std::string& out_error) const;
    bool load_latest(BackupSnapshot& out_snapshot, std::string& out_error) const;
    bool list(std::vector<BackupSnapshot>& out_snapshots, std::string& out_error) const;

    static bool wait_for_user_confirmation(int timeout_sec,
                                           bool non_interactive_yes,
                                           const std::function<void(int remaining_sec)>& on_tick = nullptr);

    static std::string to_json_text(const BackupSnapshot& snapshot);
    static bool from_json_text(const std::string& json_text, BackupSnapshot& out_snapshot, std::string& out_error);

private:
    const AppPaths& paths_;
    std::filesystem::path backup_path(const std::string& id) const;
};

} // namespace stretchctl
