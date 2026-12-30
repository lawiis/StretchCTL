#include "stretchctl/cli_parser.hpp"

#include <algorithm>
#include <cctype>
#include <limits>
#include <vector>

namespace stretchctl {

namespace {

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::size_t edit_distance(const std::string& a, const std::string& b) {
    std::vector<std::size_t> prev(b.size() + 1), curr(b.size() + 1);
    for (std::size_t j = 0; j <= b.size(); ++j) prev[j] = j;
    for (std::size_t i = 1; i <= a.size(); ++i) {
        curr[0] = i;
        for (std::size_t j = 1; j <= b.size(); ++j) {
            std::size_t cost = (a[i - 1] == b[j - 1]) ? 0 : 1;
            curr[j] = std::min({prev[j] + 1, curr[j - 1] + 1, prev[j - 1] + cost});
        }
        prev.swap(curr);
    }
    return prev[b.size()];
}

bool parse_positive_int(const std::string& s, int& out) {
    if (s.empty()) return false;
    for (unsigned char c : s) {
        if (!std::isdigit(c)) return false;
    }
    try {
        long val = std::stol(s);
        if (val < 0 || val > 86400) return false;
        out = static_cast<int>(val);
        return true;
    } catch (...) {
        return false;
    }
}

} // namespace

std::string CliParser::suggest_command(const std::string& unknown, const std::vector<std::string>& candidates) {
    std::string low = to_lower(unknown);
    std::size_t best_dist = std::numeric_limits<std::size_t>::max();
    std::string best;
    for (const auto& c : candidates) {
        std::size_t d = edit_distance(low, c);
        if (d < best_dist) {
            best_dist = d;
            best = c;
        }
    }
    if (!best.empty() && best_dist <= 3) {
        return best;
    }
    return {};
}

ParseResult CliParser::parse(int argc, const char* const* argv) {
    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) {
        if (argv[i]) args.emplace_back(argv[i]);
    }
    return parse(args);
}

ParseResult CliParser::parse(const std::vector<std::string>& args) {
    ParseResult res;
    ParsedCommand cmd;

    std::vector<std::string> pos;

    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "--help" || a == "-h") {
            cmd.help_requested = true;
        } else if (a == "--version" || a == "-v") {
            cmd.version_requested = true;
        } else if (a == "--verbose") {
            cmd.verbose = true;
        } else if (a == "--json") {
            cmd.json_output = true;
        } else if (a == "--yes" || a == "-y" || a == "--no-confirm") {
            cmd.non_interactive_yes = true;
        } else if (a == "--overwrite" || a == "-f" || a == "--force") {
            cmd.overwrite = true;
        } else if (a == "--all") {
            cmd.modes_all = true;
        } else if (a == "--latest") {
            cmd.restore_latest = true;
        } else if (a == "--list") {
            cmd.restore_list = true;
        } else if (a == "--monitor" || a == "-m") {
            if (i + 1 >= args.size()) {
                res.error_message = "Option '" + a + "' requires a monitor selector argument.";
                return res;
            }
            cmd.monitor_selector = args[++i];
        } else if (a == "--timeout") {
            if (i + 1 >= args.size()) {
                res.error_message = "Option '--timeout' requires seconds (e.g. --timeout 15).";
                return res;
            }
            int sec = 0;
            if (!parse_positive_int(args[++i], sec) || sec < 1 || sec > 300) {
                res.error_message = "Invalid --timeout value. Must be between 1 and 300 seconds.";
                return res;
            }
            cmd.timeout_sec = sec;
        } else if (a == "--hz" || a == "--refresh") {
            if (i + 1 >= args.size()) {
                res.error_message = "Option '" + a + "' requires a refresh rate in Hz.";
                return res;
            }
            int hz = 0;
            std::string hz_err;
            if (!parse_positive_int(args[++i], hz) || !validate_refresh_rate(static_cast<std::uint32_t>(hz), hz_err)) {
                res.error_message = hz_err.empty() ? "Invalid refresh rate." : hz_err;
                return res;
            }
            cmd.refresh_hz = static_cast<std::uint32_t>(hz);
        } else if (a == "--scaling") {
            if (i + 1 >= args.size()) {
                res.error_message = "Option '--scaling' requires one of: full, aspect, center, identity.";
                return res;
            }
            std::string val = args[++i];
            auto parsed = parse_scaling_mode(val);
            if (!parsed.has_value()) {
                res.error_message = "Invalid scaling mode '" + val + "'. Valid options: full, aspect, center, identity.";
                return res;
            }
            cmd.scaling_override = *parsed;
        } else if (a == "--gpu-scaling") {
            if (i + 1 >= args.size()) {
                res.error_message = "Option '--gpu-scaling' requires 'on' or 'off'.";
                return res;
            }
            std::string val = to_lower(args[++i]);
            if (val == "on" || val == "true" || val == "1" || val == "enable") {
                cmd.gpu_scaling_requested = true;
            } else if (val == "off" || val == "false" || val == "0" || val == "disable") {
                cmd.gpu_scaling_requested = false;
            } else {
                res.error_message = "Invalid --gpu-scaling value '" + val + "'. Expected 'on' or 'off'.";
                return res;
            }
        } else if (a == "--aspect") {
            if (i + 1 >= args.size()) {
                res.error_message = "Option '--aspect' requires a ratio (e.g. 4:3, 16:9).";
                return res;
            }
            cmd.modes_aspect_filter = args[++i];
        } else if (a == "--description" || a == "--desc") {
            if (i + 1 >= args.size()) {
                res.error_message = "Option '" + a + "' requires text.";
                return res;
            }
            cmd.profile_description = args[++i];
        } else if (a == "--note") {
            if (i + 1 >= args.size()) {
                res.error_message = "Option '--note' requires text.";
                return res;
            }
            cmd.backup_note = args[++i];
        } else if (a == "--port") {
            if (i + 1 >= args.size()) {
                res.error_message = "Option '--port' requires a TCP port number.";
                return res;
            }
            int port = 0;
            if (!parse_positive_int(args[++i], port) || port < 1 || port > 65535) {
                res.error_message = "Invalid --port value. Must be between 1 and 65535.";
                return res;
            }
            cmd.gui_port = port;
        } else if (a == "--no-browser") {
            cmd.gui_no_browser = true;
        } else if (!a.empty() && a[0] == '-') {
            res.error_message = "Unknown option '" + a + "'. Run 'stretchctl --help' for usage.";
            return res;
        } else {
            pos.push_back(a);
        }
    }

    if (cmd.version_requested && pos.empty()) {
        cmd.kind = CommandKind::Version;
        res.ok = true;
        res.command = std::move(cmd);
        return res;
    }

    if (cmd.help_requested) {
        cmd.kind = CommandKind::Help;
        if (!pos.empty()) cmd.help_topic = to_lower(pos[0]);
        res.ok = true;
        res.command = std::move(cmd);
        return res;
    }

    if (pos.empty()) {
        cmd.kind = CommandKind::Modes;
        res.ok = true;
        res.command = std::move(cmd);
        return res;
    }

    std::string top = to_lower(pos[0]);
    if (top == "help") {
        cmd.kind = CommandKind::Help;
        if (pos.size() >= 2) cmd.help_topic = to_lower(pos[1]);
        res.ok = true;
        res.command = std::move(cmd);
        return res;
    }
    if (top == "version") {
        cmd.kind = CommandKind::Version;
        res.ok = true;
        res.command = std::move(cmd);
        return res;
    }
    if (top == "info") {
        if (pos.size() > 1) {
            res.error_message = "'info' takes no positional arguments.";
            return res;
        }
        cmd.kind = CommandKind::Info;
        res.ok = true;
        res.command = std::move(cmd);
        return res;
    }
    if (top == "modes") {
        if (pos.size() > 1) {
            res.error_message = "'modes' takes no positional arguments. Use --monitor or --aspect.";
            return res;
        }
        cmd.kind = CommandKind::Modes;
        res.ok = true;
        res.command = std::move(cmd);
        return res;
    }
    if (top == "native") {
        if (pos.size() > 1) {
            res.error_message = "'native' takes no positional arguments. Use --monitor.";
            return res;
        }
        cmd.kind = CommandKind::Native;
        res.ok = true;
        res.command = std::move(cmd);
        return res;
    }
    if (top == "set") {
        if (pos.size() < 2) {
            res.error_message = "'set' requires a resolution (e.g. 'stretchctl set 1280x960') "
                                "or a mode number from 'stretchctl modes' (e.g. 'stretchctl set 2').";
            return res;
        }
        cmd.kind = CommandKind::Set;
        cmd.resolution_arg = pos[1];
        if (pos.size() >= 3) {
            int hz = 0;
            std::string hz_err;
            std::string hz_str = pos[2];
            if (hz_str.size() > 2 && to_lower(hz_str.substr(hz_str.size() - 2)) == "hz") {
                hz_str = hz_str.substr(0, hz_str.size() - 2);
            }
            if (!parse_positive_int(hz_str, hz) || !validate_refresh_rate(static_cast<std::uint32_t>(hz), hz_err)) {
                res.error_message = "Unexpected argument '" + pos[2] + "' for 'set'. Expected refresh rate in Hz.";
                return res;
            }
            cmd.refresh_hz = static_cast<std::uint32_t>(hz);
        }
        if (pos.size() > 3) {
            res.error_message = "Too many arguments for 'set'.";
            return res;
        }
        res.ok = true;
        res.command = std::move(cmd);
        return res;
    }
    if (top == "scaling") {
        if (pos.size() < 2) {
            res.error_message = "'scaling' requires an action: full, aspect, center, identity, or status.";
            return res;
        }
        if (pos.size() > 2) {
            res.error_message = "Too many arguments for 'scaling'.";
            return res;
        }
        std::string sub = to_lower(pos[1]);
        if (sub != "full" && sub != "aspect" && sub != "center" && sub != "identity" && sub != "status") {
            std::string sug = suggest_command(sub, {"full", "aspect", "center", "identity", "status"});
            res.error_message = "Unknown scaling action '" + pos[1] + "'. Expected: full, aspect, center, identity, or status.";
            res.suggestion = sug;
            return res;
        }
        cmd.kind = CommandKind::Scaling;
        cmd.scaling_action = sub;
        res.ok = true;
        res.command = std::move(cmd);
        return res;
    }
    if (top == "profile") {
        if (pos.size() < 2) {
            res.error_message = "'profile' requires a subcommand: list, save, apply, delete, export, or import.";
            return res;
        }
        std::string sub = to_lower(pos[1]);
        if (sub == "list") {
            if (pos.size() > 2) {
                res.error_message = "'profile list' takes no extra arguments.";
                return res;
            }
            cmd.kind = CommandKind::ProfileList;
        } else if (sub == "save") {
            if (pos.size() != 3) {
                res.error_message = "'profile save' requires <name>.";
                return res;
            }
            cmd.kind = CommandKind::ProfileSave;
            cmd.profile_name = pos[2];
        } else if (sub == "apply") {
            if (pos.size() != 3) {
                res.error_message = "'profile apply' requires <name>.";
                return res;
            }
            cmd.kind = CommandKind::ProfileApply;
            cmd.profile_name = pos[2];
        } else if (sub == "delete" || sub == "rm" || sub == "remove") {
            if (pos.size() != 3) {
                res.error_message = "'profile delete' requires <name>.";
                return res;
            }
            cmd.kind = CommandKind::ProfileDelete;
            cmd.profile_name = pos[2];
        } else if (sub == "export") {
            if (pos.size() < 3 || pos.size() > 4) {
                res.error_message = "'profile export' requires <name> [output_path].";
                return res;
            }
            cmd.kind = CommandKind::ProfileExport;
            cmd.profile_name = pos[2];
            if (pos.size() == 4) cmd.profile_path = pos[3];
        } else if (sub == "import") {
            if (pos.size() < 3 || pos.size() > 4) {
                res.error_message = "'profile import' requires <file_path|name> [profile_name].";
                return res;
            }
            cmd.kind = CommandKind::ProfileImport;
            cmd.profile_path = pos[2];
            if (pos.size() == 4) cmd.profile_name = pos[3];
        } else {
            std::string sug = suggest_command(sub, {"list", "save", "apply", "delete", "export", "import"});
            res.error_message = "Unknown profile subcommand '" + pos[1] + "'.";
            res.suggestion = sug;
            return res;
        }
        res.ok = true;
        res.command = std::move(cmd);
        return res;
    }
    if (top == "backup") {
        if (pos.size() > 1) {
            res.error_message = "'backup' takes no positional arguments. Use --note \"...\".";
            return res;
        }
        cmd.kind = CommandKind::Backup;
        res.ok = true;
        res.command = std::move(cmd);
        return res;
    }
    if (top == "restore") {
        if (pos.size() > 2) {
            res.error_message = "'restore' takes at most one backup ID or --latest.";
            return res;
        }
        cmd.kind = CommandKind::Restore;
        if (pos.size() == 2) {
            cmd.restore_id = pos[1];
        } else if (!cmd.restore_list) {
            cmd.restore_latest = true;
        }
        res.ok = true;
        res.command = std::move(cmd);
        return res;
    }
    if (top == "monitor") {
        if (pos.size() < 2) {
            res.error_message = "'monitor' requires a subcommand: list, select, or status.";
            return res;
        }
        std::string sub = to_lower(pos[1]);
        if (sub == "list") {
            if (pos.size() > 2) {
                res.error_message = "'monitor list' takes no extra arguments.";
                return res;
            }
            cmd.kind = CommandKind::MonitorList;
        } else if (sub == "select") {
            if (pos.size() != 3) {
                res.error_message = "'monitor select' requires <index|device|name>.";
                return res;
            }
            cmd.kind = CommandKind::MonitorSelect;
            cmd.monitor_arg = pos[2];
        } else if (sub == "status") {
            if (pos.size() > 3) {
                res.error_message = "'monitor status' takes at most one monitor selector.";
                return res;
            }
            cmd.kind = CommandKind::MonitorStatus;
            if (pos.size() == 3) cmd.monitor_arg = pos[2];
        } else {
            std::string sug = suggest_command(sub, {"list", "select", "status"});
            res.error_message = "Unknown monitor subcommand '" + pos[1] + "'.";
            res.suggestion = sug;
            return res;
        }
        res.ok = true;
        res.command = std::move(cmd);
        return res;
    }

    if (top == "gui") {
        if (pos.size() > 1) {
            res.error_message = "'gui' takes no positional arguments. Use --port or --no-browser.";
            return res;
        }
        cmd.kind = CommandKind::Gui;
        res.ok = true;
        res.command = std::move(cmd);
        return res;
    }

    std::string sug = suggest_command(top, {"info", "modes", "set", "native", "scaling", "profile", "backup", "restore", "monitor", "gui", "help", "version"});
    res.error_message = "Unknown command '" + pos[0] + "'.";
    res.suggestion = sug;
    return res;
}

} // namespace stretchctl
