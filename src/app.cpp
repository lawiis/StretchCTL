#include "stretchctl/app.hpp"
#include "stretchctl/gui_server.hpp"
#include "stretchctl/scaling_advisor.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <csignal>
#include <iostream>

namespace stretchctl {

namespace {

std::atomic<GuiServer*> g_gui_server{nullptr};

void on_sigint(int) {
    if (auto* srv = g_gui_server.load()) {
        srv->stop();
    }
}

int to_int(ExitCode code) {
    return static_cast<int>(code);
}

} // namespace

Application::Application(AppPaths paths,
                         IDisplayBackend& backend,
                         ConfirmCallback confirm_cb)
    : paths_(std::move(paths)),
      backend_(backend),
      confirm_cb_(std::move(confirm_cb)),
      config_mgr_(paths_),
      profile_mgr_(paths_),
      backup_mgr_(paths_) {}

int Application::run(int argc, const char* const* argv) {
    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) {
        if (argv[i]) args.emplace_back(argv[i]);
    }
    return run(args);
}

int Application::run(const std::vector<std::string>& args) {
    ParseResult parsed = CliParser::parse(args);
    Formatter fmt(parsed.command.json_output);

    if (!parsed.ok) {
        fmt.print_error(parsed.error_message, parsed.suggestion);
        return to_int(ExitCode::InvalidUsage);
    }

    const ParsedCommand& cmd = parsed.command;
    if (cmd.kind == CommandKind::Help) {
        fmt.print_help(cmd.help_topic);
        return to_int(ExitCode::Success);
    }
    if (cmd.kind == CommandKind::Version) {
        fmt.print_version();
        return to_int(ExitCode::Success);
    }

    std::string dir_err;
    if (!paths_.ensure_directories(dir_err)) {
        fmt.print_error(dir_err);
        return to_int(ExitCode::GeneralError);
    }

    bool migrated = false;
    std::string cfg_err;
    if (!config_mgr_.load_or_create(config_, migrated, cfg_err)) {
        fmt.print_error(cfg_err);
        return to_int(ExitCode::GeneralError);
    }

    logger_.configure(paths_.log_file(), config_.log_max_bytes, config_.log_max_files, cmd.verbose);
    if (migrated) {
        logger_.info("Migrated or normalized configuration schema to v" + std::to_string(ConfigManager::kCurrentSchemaVersion));
    }

    switch (cmd.kind) {
        case CommandKind::Info:          return handle_info(cmd, fmt);
        case CommandKind::Modes:         return handle_modes(cmd, fmt);
        case CommandKind::Set:           return handle_set(cmd, fmt);
        case CommandKind::Native:        return handle_native(cmd, fmt);
        case CommandKind::Scaling:       return handle_scaling(cmd, fmt);
        case CommandKind::ProfileList:
        case CommandKind::ProfileSave:
        case CommandKind::ProfileApply:
        case CommandKind::ProfileDelete:
        case CommandKind::ProfileExport:
        case CommandKind::ProfileImport: return handle_profile(cmd, fmt);
        case CommandKind::Backup:        return handle_backup(cmd, fmt);
        case CommandKind::Restore:       return handle_restore(cmd, fmt);
        case CommandKind::MonitorList:
        case CommandKind::MonitorSelect:
        case CommandKind::MonitorStatus: return handle_monitor(cmd, fmt);
        case CommandKind::Gui:           return handle_gui(cmd, fmt);
        default:
            fmt.print_help();
            return to_int(ExitCode::Success);
    }
}

std::optional<MonitorInfo> Application::pick_target_monitor(const std::vector<MonitorInfo>& monitors,
                                                            const ParsedCommand& cmd,
                                                            const Formatter& fmt,
                                                            int& out_exit_code) {
    std::string selector = cmd.monitor_selector;
    bool from_config = false;
    if (selector.empty() && !config_.selected_monitor_id.empty()) {
        selector = config_.selected_monitor_id;
        from_config = true;
    }

    std::string err;
    auto target = resolve_monitor_selector(monitors, selector, err);
    if (!target.has_value() && from_config) {
        logger_.warn("Previously selected monitor '" + selector + "' is disconnected; falling back to primary display.");
        if (!cmd.json_output) {
            std::cerr << "  [WARN] Selected monitor '" << selector
                      << "' is disconnected. Falling back to primary monitor.\n";
        }
        target = resolve_monitor_selector(monitors, "", err);
    }

    if (!target.has_value()) {
        fmt.print_error(err);
        out_exit_code = to_int(ExitCode::NotFound);
        return std::nullopt;
    }
    return target;
}

bool Application::confirm_or_rollback(const BackupSnapshot& backup,
                                      int timeout_sec,
                                      bool non_interactive_yes,
                                      const std::string& prompt_subject,
                                      OperationResult& out_rollback_result) {
    if (non_interactive_yes) {
        return true;
    }

    bool confirmed = false;
    std::string subject = prompt_subject;
    if (confirm_cb_) {
        confirmed = confirm_cb_(timeout_sec, non_interactive_yes);
    } else {
        std::cout << "\n";
        confirmed = BackupManager::wait_for_user_confirmation(timeout_sec, false, [&subject](int remaining) {
            std::cout << "\r  Keep " << subject << "? [Y/Enter] confirm, [N/Esc] revert ("
                      << remaining << "s)...   " << std::flush;
        });
        std::cout << "\n";
    }

    if (confirmed) {
        logger_.info("Display change confirmed by user.");
        return true;
    }

    logger_.warn("Display change not confirmed; reverting to backup " + backup.id);
    out_rollback_result = backend_.restore_snapshot(backup.monitors);
    return false;
}

int Application::handle_info(const ParsedCommand& cmd, const Formatter& fmt) {
    std::vector<MonitorInfo> monitors;
    std::string err;
    if (!backend_.enumerate_monitors(monitors, err)) {
        fmt.print_error(err);
        return to_int(ExitCode::GeneralError);
    }
    int ec = 0;
    auto target = pick_target_monitor(monitors, cmd, fmt, ec);
    if (!target.has_value()) return ec;

    logger_.info("Queried display info for " + target->device_name);
    fmt.print_info(monitors, *target);
    return to_int(ExitCode::Success);
}

int Application::handle_modes(const ParsedCommand& cmd, const Formatter& fmt) {
    std::vector<MonitorInfo> monitors;
    std::string err;
    if (!backend_.enumerate_monitors(monitors, err)) {
        fmt.print_error(err);
        return to_int(ExitCode::GeneralError);
    }
    int ec = 0;
    auto target = pick_target_monitor(monitors, cmd, fmt, ec);
    if (!target.has_value()) return ec;

    fmt.print_modes(*target, cmd.modes_all, cmd.modes_aspect_filter);
    return to_int(ExitCode::Success);
}

int Application::handle_set(const ParsedCommand& cmd, const Formatter& fmt) {
    std::vector<MonitorInfo> monitors;
    std::string err;
    if (!backend_.enumerate_monitors(monitors, err)) {
        fmt.print_error(err);
        return to_int(ExitCode::GeneralError);
    }

    int ec = 0;
    auto target = pick_target_monitor(monitors, cmd, fmt, ec);
    if (!target.has_value()) return ec;

    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::optional<std::uint32_t> inline_hz;
    std::string parse_err;

    const std::string& res_arg = cmd.resolution_arg;
    bool is_index = !res_arg.empty() &&
                    std::all_of(res_arg.begin(), res_arg.end(),
                                [](unsigned char c) { return std::isdigit(c) != 0; });

    if (is_index) {
        // Numbers must match the visible 'ctl modes' list (same grouping + aspect filter)
        auto groups = group_resolutions(*target, cmd.modes_aspect_filter);

        std::size_t idx = 0;
        try {
            idx = std::stoul(res_arg);
        } catch (...) {
            idx = 0;
        }
        if (idx < 1 || idx > groups.size()) {
            fmt.print_error("Mode index " + res_arg + " is out of range. This monitor lists " +
                            std::to_string(groups.size()) +
                            " resolutions. Run 'ctl modes' to see the numbered list.");
            return to_int(ExitCode::InvalidUsage);
        }
        width = groups[idx - 1].width;
        height = groups[idx - 1].height;
        if (!cmd.json_output) {
            fmt.print_note("Mode #" + std::to_string(idx) + "  ->  " +
                           std::to_string(width) + "x" + std::to_string(height));
        }
    } else if (!parse_resolution_string(res_arg, width, height, inline_hz, parse_err)) {
        fmt.print_error(parse_err);
        return to_int(ExitCode::InvalidUsage);
    }

    std::optional<std::uint32_t> target_hz = cmd.refresh_hz.has_value() ? cmd.refresh_hz : inline_hz;

    // Validate before backing up or changing anything
    OperationResult val = backend_.validate_mode(*target, width, height, target_hz);
    if (!val.success) {
        logger_.warn("Mode validation failed: " + val.message);
        fmt.print_operation_result(val);
        return to_int(val.exit_code);
    }

    // Automatic backup before applying changes
    BackupSnapshot snap = BackupManager::capture_snapshot(
        monitors, "Auto-backup before set " + std::to_string(width) + "x" + std::to_string(height));
    if (config_.auto_backup) {
        std::string bkp_err;
        if (!backup_mgr_.save(snap, bkp_err)) {
            logger_.warn("Failed to persist auto-backup: " + bkp_err);
        } else {
            logger_.info("Saved auto-backup " + snap.id);
        }
    }

    OperationResult res = backend_.apply_mode(*target, width, height, target_hz, cmd.scaling_override);
    if (!res.success) {
        logger_.error("Apply mode failed: " + res.message);
        fmt.print_operation_result(res);
        return to_int(res.exit_code);
    }

    logger_.info("Applied mode: " + res.message);

    int timeout_sec = cmd.timeout_sec.value_or(config_.confirm_timeout_sec);
    if (!cmd.non_interactive_yes) {
        if (!cmd.json_output) {
            fmt.print_operation_result(res);
        }
        OperationResult rb_res;
        if (!confirm_or_rollback(snap, timeout_sec, false, "this display configuration", rb_res)) {
            OperationResult final_res;
            final_res.success = false;
            final_res.verified = rb_res.verified;
            final_res.exit_code = ExitCode::RolledBack;
            final_res.message = "Display change was not confirmed and was automatically reverted.";
            final_res.details = rb_res.success ? ("Restored previous configuration (" + snap.id + ").")
                                               : ("Rollback warning: " + rb_res.message);
            fmt.print_operation_result(final_res);
            return to_int(ExitCode::RolledBack);
        }
    } else {
        fmt.print_operation_result(res);
    }

    return to_int(ExitCode::Success);
}

int Application::handle_native(const ParsedCommand& cmd, const Formatter& fmt) {
    std::vector<MonitorInfo> monitors;
    std::string err;
    if (!backend_.enumerate_monitors(monitors, err)) {
        fmt.print_error(err);
        return to_int(ExitCode::GeneralError);
    }
    int ec = 0;
    auto target = pick_target_monitor(monitors, cmd, fmt, ec);
    if (!target.has_value()) return ec;

    if (target->native_width == 0 || target->native_height == 0) {
        fmt.print_error("Unable to determine native resolution for " + target->device_name + ".");
        return to_int(ExitCode::GeneralError);
    }

    BackupSnapshot snap = BackupManager::capture_snapshot(monitors, "Auto-backup before native restore");
    if (config_.auto_backup) {
        std::string bkp_err;
        backup_mgr_.save(snap, bkp_err);
    }

    std::optional<std::uint32_t> hz = cmd.refresh_hz;
    if (!hz.has_value() && target->native_refresh_hz > 0) {
        hz = std::optional<std::uint32_t>(target->native_refresh_hz);
    }
    OperationResult res = backend_.apply_mode(*target, target->native_width, target->native_height, hz, std::nullopt);
    if (!res.success && hz.has_value()) {
        // Retry without forcing native_refresh_hz in case EDID vs driver Hz differs slightly
        res = backend_.apply_mode(*target, target->native_width, target->native_height, std::nullopt, std::nullopt);
    }
    if (!res.success) {
        logger_.error("Native restore failed: " + res.message);
        fmt.print_operation_result(res);
        return to_int(res.exit_code);
    }

    if (!cmd.non_interactive_yes) {
        if (!cmd.json_output) fmt.print_operation_result(res);
        int timeout_sec = cmd.timeout_sec.value_or(config_.confirm_timeout_sec);
        OperationResult rb;
        if (!confirm_or_rollback(snap, timeout_sec, false, "native resolution", rb)) {
            OperationResult final_res;
            final_res.exit_code = ExitCode::RolledBack;
            final_res.message = "Native resolution change reverted.";
            final_res.details = rb.message;
            fmt.print_operation_result(final_res);
            return to_int(ExitCode::RolledBack);
        }
    } else {
        fmt.print_operation_result(res);
    }

    return to_int(ExitCode::Success);
}

int Application::handle_scaling(const ParsedCommand& cmd, const Formatter& fmt) {
    std::vector<MonitorInfo> monitors;
    std::string err;
    if (!backend_.enumerate_monitors(monitors, err)) {
        fmt.print_error(err);
        return to_int(ExitCode::GeneralError);
    }
    int ec = 0;
    auto target = pick_target_monitor(monitors, cmd, fmt, ec);
    if (!target.has_value()) return ec;

    if (cmd.gpu_scaling_requested.has_value()) {
        OperationResult res;
        res.success = false;
        res.unsupported = true;
        res.exit_code = ExitCode::UnsupportedOperation;
        res.message = "Windows Display APIs (QueryDisplayConfig/SetDisplayConfig) do not expose a universal GPU-vs-Display scaling toggle.";
        res.details = "StretchCTL refuses to claim GPU scaling was toggled when no documented vendor-neutral API permits it.";
        res.guidance = ScalingAdvisor::vendor_scaling_instructions(target->gpu.vendor, ScalingMode::Full);
        logger_.warn(res.message);
        fmt.print_operation_result(res);
        return to_int(ExitCode::UnsupportedOperation);
    }

    if (cmd.scaling_action == "status") {
        fmt.print_scaling_status(*target);
        return to_int(ExitCode::Success);
    }

    auto mode = parse_scaling_mode(cmd.scaling_action);
    if (!mode.has_value()) {
        fmt.print_error("Unsupported scaling action '" + cmd.scaling_action + "'.");
        return to_int(ExitCode::InvalidUsage);
    }

    BackupSnapshot snap = BackupManager::capture_snapshot(monitors, "Auto-backup before scaling " + cmd.scaling_action);
    if (config_.auto_backup) {
        std::string bkp_err;
        backup_mgr_.save(snap, bkp_err);
    }

    OperationResult res = backend_.set_scaling(*target, *mode);
    if (res.success) {
        logger_.info("Scaling updated: " + res.message);
    } else {
        logger_.warn("Scaling change did not take effect: " + res.message);
    }
    fmt.print_operation_result(res);
    return to_int(res.exit_code);
}

int Application::handle_profile(const ParsedCommand& cmd, const Formatter& fmt) {
    std::string err;
    if (cmd.kind == CommandKind::ProfileList) {
        std::vector<DisplayProfile> list;
        if (!profile_mgr_.list(list, err)) {
            fmt.print_error(err);
            return to_int(ExitCode::GeneralError);
        }
        fmt.print_profiles(list);
        return to_int(ExitCode::Success);
    }

    if (cmd.kind == CommandKind::ProfileSave) {
        std::vector<MonitorInfo> monitors;
        if (!backend_.enumerate_monitors(monitors, err)) {
            fmt.print_error(err);
            return to_int(ExitCode::GeneralError);
        }
        std::vector<MonitorInfo> to_save;
        if (!cmd.monitor_selector.empty()) {
            int ec = 0;
            auto target = pick_target_monitor(monitors, cmd, fmt, ec);
            if (!target.has_value()) return ec;
            to_save.push_back(*target);
        } else {
            to_save = monitors;
        }

        DisplayProfile p = ProfileManager::build_from_monitors(cmd.profile_name, cmd.profile_description, to_save);
        if (!profile_mgr_.save(p, cmd.overwrite, err)) {
            fmt.print_error(err);
            return to_int(ExitCode::GeneralError);
        }
        OperationResult res;
        res.success = true;
        res.exit_code = ExitCode::Success;
        res.message = "Saved profile '" + cmd.profile_name + "' (" + std::to_string(p.monitors.size()) + " monitor(s)).";
        res.details = "Stored in " + (paths_.profiles_dir() / (cmd.profile_name + ".json")).string();
        logger_.info(res.message);
        fmt.print_operation_result(res);
        return to_int(ExitCode::Success);
    }

    if (cmd.kind == CommandKind::ProfileDelete) {
        if (!profile_mgr_.remove(cmd.profile_name, err)) {
            fmt.print_error(err);
            return to_int(ExitCode::NotFound);
        }
        OperationResult res;
        res.success = true;
        res.exit_code = ExitCode::Success;
        res.message = "Deleted profile '" + cmd.profile_name + "'.";
        logger_.info(res.message);
        fmt.print_operation_result(res);
        return to_int(ExitCode::Success);
    }

    if (cmd.kind == CommandKind::ProfileExport) {
        std::filesystem::path dst = cmd.profile_path.empty()
                                        ? (std::filesystem::current_path() / (cmd.profile_name + ".json"))
                                        : std::filesystem::path(cmd.profile_path);
        if (!profile_mgr_.export_profile(cmd.profile_name, dst, err)) {
            fmt.print_error(err);
            return to_int(ExitCode::NotFound);
        }
        OperationResult res;
        res.success = true;
        res.exit_code = ExitCode::Success;
        res.message = "Exported profile '" + cmd.profile_name + "' to '" + dst.string() + "'.";
        fmt.print_operation_result(res);
        return to_int(ExitCode::Success);
    }

    if (cmd.kind == CommandKind::ProfileImport) {
        DisplayProfile imported;
        std::optional<std::string> override_name = cmd.profile_name.empty()
                                                       ? std::nullopt
                                                       : std::optional<std::string>(cmd.profile_name);
        if (!profile_mgr_.import_profile(cmd.profile_path, override_name, cmd.overwrite, imported, err)) {
            fmt.print_error(err);
            return to_int(ExitCode::GeneralError);
        }
        OperationResult res;
        res.success = true;
        res.exit_code = ExitCode::Success;
        res.message = "Imported profile '" + imported.name + "'.";
        fmt.print_operation_result(res);
        return to_int(ExitCode::Success);
    }

    if (cmd.kind == CommandKind::ProfileApply) {
        DisplayProfile profile;
        if (!profile_mgr_.load(cmd.profile_name, profile, err)) {
            fmt.print_error(err);
            return to_int(ExitCode::NotFound);
        }

        std::vector<MonitorInfo> monitors;
        if (!backend_.enumerate_monitors(monitors, err)) {
            fmt.print_error(err);
            return to_int(ExitCode::GeneralError);
        }

        BackupSnapshot snap = BackupManager::capture_snapshot(monitors, "Auto-backup before profile apply " + cmd.profile_name);
        if (config_.auto_backup) {
            std::string bkp_err;
            backup_mgr_.save(snap, bkp_err);
        }

        OperationResult res = backend_.restore_snapshot(profile.monitors);
        if (!res.success) {
            logger_.error("Profile apply failed: " + res.message);
            fmt.print_operation_result(res);
            return to_int(res.exit_code);
        }
        res.message = "Applied profile '" + profile.name + "'. " + res.message;

        if (!cmd.non_interactive_yes) {
            if (!cmd.json_output) fmt.print_operation_result(res);
            int timeout_sec = cmd.timeout_sec.value_or(config_.confirm_timeout_sec);
            bool confirmed = confirm_cb_
                                 ? confirm_cb_(timeout_sec, false)
                                 : BackupManager::wait_for_user_confirmation(timeout_sec, false, [](int rem) {
                                       std::cout << "\r  Keep profile configuration? [Y/Enter] confirm, [N/Esc] revert ("
                                                 << rem << "s)...   " << std::flush;
                                   });
            if (!confirm_cb_) std::cout << "\n";
            if (!confirmed) {
                OperationResult rb = backend_.restore_snapshot(snap.monitors);
                OperationResult final_res;
                final_res.exit_code = ExitCode::RolledBack;
                final_res.message = "Profile application reverted.";
                final_res.details = rb.message;
                fmt.print_operation_result(final_res);
                return to_int(ExitCode::RolledBack);
            }
        } else {
            fmt.print_operation_result(res);
        }
        return to_int(ExitCode::Success);
    }

    return to_int(ExitCode::InvalidUsage);
}

int Application::handle_backup(const ParsedCommand& cmd, const Formatter& fmt) {
    std::vector<MonitorInfo> monitors;
    std::string err;
    if (!backend_.enumerate_monitors(monitors, err)) {
        fmt.print_error(err);
        return to_int(ExitCode::GeneralError);
    }
    BackupSnapshot snap = BackupManager::capture_snapshot(monitors, cmd.backup_note);
    if (!backup_mgr_.save(snap, err)) {
        fmt.print_error(err);
        return to_int(ExitCode::GeneralError);
    }

    OperationResult res;
    res.success = true;
    res.verified = true;
    res.exit_code = ExitCode::Success;
    res.message = "Created display backup '" + snap.id + "' (" + std::to_string(snap.monitors.size()) + " monitor(s)).";
    res.details = "Stored in " + (paths_.backups_dir() / (snap.id + ".json")).string();
    logger_.info(res.message);
    fmt.print_operation_result(res);
    return to_int(ExitCode::Success);
}

int Application::handle_restore(const ParsedCommand& cmd, const Formatter& fmt) {
    std::string err;
    if (cmd.restore_list) {
        std::vector<BackupSnapshot> all;
        if (!backup_mgr_.list(all, err)) {
            fmt.print_error(err);
            return to_int(ExitCode::GeneralError);
        }
        fmt.print_backups(all);
        return to_int(ExitCode::Success);
    }

    BackupSnapshot target_snap;
    bool loaded = cmd.restore_id.empty()
                      ? backup_mgr_.load_latest(target_snap, err)
                      : backup_mgr_.load(cmd.restore_id, target_snap, err);
    if (!loaded) {
        fmt.print_error(err);
        return to_int(ExitCode::NotFound);
    }

    // Safety net: snapshot current state first so a bad restore can itself be undone
    std::vector<MonitorInfo> monitors;
    if (!backend_.enumerate_monitors(monitors, err)) {
        fmt.print_error(err);
        return to_int(ExitCode::GeneralError);
    }
    BackupSnapshot pre = BackupManager::capture_snapshot(
        monitors, "Auto-backup before restore " + target_snap.id);
    std::string bkp_err;
    if (!backup_mgr_.save(pre, bkp_err)) {
        logger_.warn("Failed to persist pre-restore backup: " + bkp_err);
    } else {
        logger_.info("Saved pre-restore backup " + pre.id);
    }

    OperationResult res = backend_.restore_snapshot(target_snap.monitors);
    if (res.success) {
        res.message = "Restored backup '" + target_snap.id + "'. " + res.message;
        res.details = "Pre-restore snapshot: " + pre.id + " (undo with: stretchctl restore " + pre.id + ")";
        logger_.info(res.message);
    } else {
        logger_.error("Restore failed: " + res.message);
    }

    if (res.success && !cmd.non_interactive_yes) {
        if (!cmd.json_output) fmt.print_operation_result(res);
        int timeout_sec = cmd.timeout_sec.value_or(config_.confirm_timeout_sec);
        OperationResult rb;
        if (!confirm_or_rollback(pre, timeout_sec, false, "restored configuration", rb)) {
            OperationResult final_res;
            final_res.exit_code = ExitCode::RolledBack;
            final_res.message = "Restore reverted to previous configuration.";
            final_res.details = rb.success ? ("Re-applied pre-restore snapshot (" + pre.id + ").")
                                           : ("Revert warning: " + rb.message);
            fmt.print_operation_result(final_res);
            return to_int(ExitCode::RolledBack);
        }
    }
    fmt.print_operation_result(res);
    return to_int(res.exit_code);
}

int Application::handle_monitor(const ParsedCommand& cmd, const Formatter& fmt) {
    std::vector<MonitorInfo> monitors;
    std::string err;
    if (!backend_.enumerate_monitors(monitors, err)) {
        fmt.print_error(err);
        return to_int(ExitCode::GeneralError);
    }

    if (cmd.kind == CommandKind::MonitorList) {
        fmt.print_monitors(monitors, config_.selected_monitor_id);
        return to_int(ExitCode::Success);
    }

    if (cmd.kind == CommandKind::MonitorSelect) {
        auto target = resolve_monitor_selector(monitors, cmd.monitor_arg, err);
        if (!target.has_value()) {
            fmt.print_error(err);
            return to_int(ExitCode::NotFound);
        }
        config_.selected_monitor_id = target->device_name;
        if (!config_mgr_.save(config_, err)) {
            fmt.print_error(err);
            return to_int(ExitCode::GeneralError);
        }
        OperationResult res;
        res.success = true;
        res.exit_code = ExitCode::Success;
        res.message = "Selected monitor [" + std::to_string(target->index) + "] " +
                      target->friendly_name + " (" + target->device_name + ") as default target.";
        logger_.info(res.message);
        fmt.print_operation_result(res);
        return to_int(ExitCode::Success);
    }

    if (cmd.kind == CommandKind::MonitorStatus) {
        std::string sel = !cmd.monitor_arg.empty() ? cmd.monitor_arg : cmd.monitor_selector;
        if (sel.empty()) sel = config_.selected_monitor_id;
        auto target = resolve_monitor_selector(monitors, sel, err);
        if (!target.has_value()) {
            fmt.print_error(err);
            return to_int(ExitCode::NotFound);
        }
        bool is_sel = (!config_.selected_monitor_id.empty() &&
                       config_.selected_monitor_id == target->device_name);
        fmt.print_monitor_status(*target, is_sel);
        return to_int(ExitCode::Success);
    }

    return to_int(ExitCode::InvalidUsage);
}

int Application::handle_gui(const ParsedCommand& cmd, const Formatter& fmt) {
    if (cmd.json_output) {
        fmt.print_error("'gui' does not support --json output.");
        return to_int(ExitCode::InvalidUsage);
    }

    GuiServer server(paths_, backend_, config_mgr_, profile_mgr_, backup_mgr_, config_, logger_);
    g_gui_server.store(&server);
    std::signal(SIGINT, on_sigint);

    int rc = server.serve(cmd.gui_port, !cmd.gui_no_browser);

    g_gui_server.store(nullptr);
    std::signal(SIGINT, SIG_DFL);

    if (rc != 0) {
        fmt.print_error("Failed to start the GUI server (port busy or socket error). Try: stretchctl gui --port 9000");
        return to_int(ExitCode::GeneralError);
    }
    return to_int(ExitCode::Success);
}

} // namespace stretchctl
