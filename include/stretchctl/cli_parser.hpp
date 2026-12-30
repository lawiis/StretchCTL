#pragma once

#include "stretchctl/types.hpp"

#include <optional>
#include <string>
#include <vector>

namespace stretchctl {

enum class CommandKind {
    Help,
    Version,
    Info,
    Modes,
    Set,
    Native,
    Scaling,
    ProfileList,
    ProfileSave,
    ProfileApply,
    ProfileDelete,
    ProfileExport,
    ProfileImport,
    Backup,
    Restore,
    MonitorList,
    MonitorSelect,
    MonitorStatus,
    Gui
};

struct ParsedCommand {
    CommandKind kind = CommandKind::Help;

    // Global flags
    bool help_requested = false;
    bool version_requested = false;
    bool verbose = false;
    bool json_output = false;
    bool non_interactive_yes = false;
    std::optional<int> timeout_sec;
    std::string monitor_selector;

    // Help target
    std::string help_topic;

    // Modes options
    bool modes_all = false;
    std::string modes_aspect_filter;

    // Set resolution options
    std::string resolution_arg;
    std::optional<std::uint32_t> refresh_hz;
    std::optional<ScalingMode> scaling_override;

    // Scaling subcommand
    std::string scaling_action; // full | aspect | center | identity | status
    std::optional<bool> gpu_scaling_requested;

    // Profile subcommand
    std::string profile_name;
    std::string profile_description;
    std::string profile_path;
    bool overwrite = false;

    // Backup / Restore subcommand
    std::string backup_note;
    std::string restore_id;
    bool restore_latest = false;
    bool restore_list = false;

    // Monitor subcommand
    std::string monitor_arg;

    // Gui subcommand
    int gui_port = 8765;
    bool gui_no_browser = false;
};

struct ParseResult {
    bool ok = false;
    ParsedCommand command;
    std::string error_message;
    std::string suggestion;
};

class CliParser {
public:
    static ParseResult parse(int argc, const char* const* argv);
    static ParseResult parse(const std::vector<std::string>& args);
    static std::string suggest_command(const std::string& unknown, const std::vector<std::string>& candidates);
};

} // namespace stretchctl
