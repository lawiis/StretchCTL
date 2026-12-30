#pragma once

#include "stretchctl/json.hpp"
#include "stretchctl/types.hpp"

#include <string>
#include <vector>

namespace stretchctl {

class Formatter {
public:
    explicit Formatter(bool json_mode);

    void print_banner() const;
    void print_help(const std::string& topic = "") const;
    void print_version() const;

    void print_info(const std::vector<MonitorInfo>& monitors, const MonitorInfo& active_target) const;
    void print_modes(const MonitorInfo& monitor, bool show_all, const std::string& aspect_filter) const;
    void print_scaling_status(const MonitorInfo& monitor) const;
    void print_monitors(const std::vector<MonitorInfo>& monitors, const std::string& selected_id) const;
    void print_monitor_status(const MonitorInfo& monitor, bool is_selected) const;
    void print_profiles(const std::vector<DisplayProfile>& profiles) const;
    void print_backups(const std::vector<BackupSnapshot>& backups) const;

    void print_operation_result(const OperationResult& result) const;
    void print_error(const std::string& message, const std::string& suggestion = "") const;
    void print_note(const std::string& message) const;

private:
    bool json_mode_ = false;
    bool use_ansi_ = false;

    std::string dim(const std::string& s) const;
    std::string bold(const std::string& s) const;
    std::string accent(const std::string& s) const;
    std::string ok_text(const std::string& s) const;
    std::string warn_text(const std::string& s) const;
    std::string err_text(const std::string& s) const;
    std::string glyph(const std::string& ansi, const std::string& plain) const;
    std::string header_row(const std::string& cols) const;

    static JsonValue monitor_to_json(const MonitorInfo& m);
    void print_section(const std::string& title) const;
    void print_kv(const std::string& key, const std::string& value) const;
};

} // namespace stretchctl
