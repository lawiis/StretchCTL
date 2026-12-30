#pragma once

#include "stretchctl/app_paths.hpp"
#include "stretchctl/backup_manager.hpp"
#include "stretchctl/config_manager.hpp"
#include "stretchctl/display_backend.hpp"
#include "stretchctl/logger.hpp"
#include "stretchctl/profile_manager.hpp"
#include "stretchctl/types.hpp"

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>

namespace stretchctl {

class GuiServer {
public:
    GuiServer(AppPaths& paths,
              IDisplayBackend& backend,
              ConfigManager& config_mgr,
              ProfileManager& profile_mgr,
              BackupManager& backup_mgr,
              AppConfig& config,
              Logger& logger);

    int serve(int port, bool open_browser);
    void stop();

private:
    struct PendingChange {
        bool active = false;
        BackupSnapshot snapshot;
        std::chrono::steady_clock::time_point deadline{};
        int timeout_sec = 15;
        std::string description;
    };

    AppPaths& paths_;
    IDisplayBackend& backend_;
    ConfigManager& config_mgr_;
    ProfileManager& profile_mgr_;
    BackupManager& backup_mgr_;
    AppConfig& config_;
    Logger& logger_;

    std::atomic<bool> running_{false};
    std::mutex ops_mutex_;
    std::mutex pending_mutex_;
    PendingChange pending_;
    std::thread watchdog_;

    void watchdog_loop();
    bool revert_pending_locked();

    std::string handle_request(const std::string& method,
                               const std::string& path,
                               const std::string& query,
                               const std::string& body);
};

} // namespace stretchctl
