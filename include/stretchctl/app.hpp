#pragma once

#include "stretchctl/app_paths.hpp"
#include "stretchctl/backup_manager.hpp"
#include "stretchctl/cli_parser.hpp"
#include "stretchctl/config_manager.hpp"
#include "stretchctl/display_backend.hpp"
#include "stretchctl/formatter.hpp"
#include "stretchctl/logger.hpp"
#include "stretchctl/profile_manager.hpp"

#include <functional>
#include <string>

namespace stretchctl {

using ConfirmCallback = std::function<bool(int timeout_sec, bool non_interactive_yes)>;

class Application {
public:
    Application(AppPaths paths,
                IDisplayBackend& backend,
                ConfirmCallback confirm_cb = nullptr);

    int run(int argc, const char* const* argv);
    int run(const std::vector<std::string>& args);

private:
    AppPaths paths_;
    IDisplayBackend& backend_;
    ConfirmCallback confirm_cb_;
    Logger logger_;
    ConfigManager config_mgr_;
    ProfileManager profile_mgr_;
    BackupManager backup_mgr_;
    AppConfig config_;

    std::optional<MonitorInfo> pick_target_monitor(const std::vector<MonitorInfo>& monitors,
                                                     const ParsedCommand& cmd,
                                                     const Formatter& fmt,
                                                     int& out_exit_code);

    bool confirm_or_rollback(const BackupSnapshot& backup,
                             int timeout_sec,
                             bool non_interactive_yes,
                             const std::string& prompt_subject,
                             OperationResult& out_rollback_result);

    int handle_info(const ParsedCommand& cmd, const Formatter& fmt);
    int handle_modes(const ParsedCommand& cmd, const Formatter& fmt);
    int handle_set(const ParsedCommand& cmd, const Formatter& fmt);
    int handle_native(const ParsedCommand& cmd, const Formatter& fmt);
    int handle_scaling(const ParsedCommand& cmd, const Formatter& fmt);
    int handle_profile(const ParsedCommand& cmd, const Formatter& fmt);
    int handle_backup(const ParsedCommand& cmd, const Formatter& fmt);
    int handle_restore(const ParsedCommand& cmd, const Formatter& fmt);
    int handle_monitor(const ParsedCommand& cmd, const Formatter& fmt);
    int handle_gui(const ParsedCommand& cmd, const Formatter& fmt);
};

} // namespace stretchctl
