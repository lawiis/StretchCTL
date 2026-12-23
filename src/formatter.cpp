#include "stretchctl/formatter.hpp"
#include "stretchctl/scaling_advisor.hpp"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <io.h>
#endif

namespace stretchctl {

namespace {

bool detect_ansi_support() {
#ifdef _WIN32
    HANDLE h_out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (h_out == INVALID_HANDLE_VALUE) return false;
    DWORD mode = 0;
    if (!GetConsoleMode(h_out, &mode)) return false; // redirected / piped
    if ((mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0) return true;
    return SetConsoleMode(h_out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
#else
    return false;
#endif
}

std::string format_vram(std::uint64_t bytes) {
    if (bytes == 0) return "Shared / N/A";
    double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
    if (mb >= 1024.0) {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(1) << (mb / 1024.0) << " GB";
        return oss.str();
    }
    return std::to_string(static_cast<std::uint64_t>(mb)) + " MB";
}

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

} // namespace

Formatter::Formatter(bool json_mode)
    : json_mode_(json_mode),
      use_ansi_(!json_mode && detect_ansi_support()) {}

std::string Formatter::dim(const std::string& s) const {
    return use_ansi_ ? ("\x1b[90m" + s + "\x1b[0m") : s;
}

std::string Formatter::accent(const std::string& s) const {
    return use_ansi_ ? ("\x1b[36m" + s + "\x1b[0m") : s;
}

std::string Formatter::ok_text(const std::string& s) const {
    return use_ansi_ ? ("\x1b[32m" + s + "\x1b[0m") : s;
}

std::string Formatter::warn_text(const std::string& s) const {
    return use_ansi_ ? ("\x1b[33m" + s + "\x1b[0m") : s;
}

std::string Formatter::err_text(const std::string& s) const {
    return use_ansi_ ? ("\x1b[31m" + s + "\x1b[0m") : s;
}

void Formatter::print_section(const std::string& title) {
    std::cout << "\n  " << title << "\n";
    std::cout << "  ----------------------------------------------------------------\n";
}

void Formatter::print_kv(const std::string& key, const std::string& value) {
    std::cout << "  " << std::left << std::setw(14) << key << value << "\n";
}

void Formatter::print_banner() const {
    if (json_mode_) return;
    std::cout << "\n  " << accent("STRETCHCTL v" STRETCHCTL_VERSION) << "\n";
    std::cout << "  " << dim("Windows Display & Stretch Resolution Utility") << "\n";
}

void Formatter::print_version() const {
    if (json_mode_) {
        JsonObject obj;
        obj["name"] = JsonValue("StretchCTL");
        obj["version"] = JsonValue(STRETCHCTL_VERSION);
        obj["platform"] = JsonValue("Windows x64");
        std::cout << JsonValue(std::move(obj)).dump(2) << "\n";
        return;
    }
    std::cout << "StretchCTL v" << STRETCHCTL_VERSION << " (Windows x64 Native CLI)\n";
}

void Formatter::print_help(const std::string& topic) const {
    if (json_mode_) {
        JsonObject obj;
        obj["name"] = JsonValue("StretchCTL");
        obj["version"] = JsonValue(STRETCHCTL_VERSION);
        obj["topic"] = JsonValue(topic.empty() ? "all" : topic);
        obj["commands"] = JsonValue(JsonArray{
            JsonValue("info"), JsonValue("modes"), JsonValue("set"), JsonValue("native"),
            JsonValue("scaling"), JsonValue("profile"), JsonValue("backup"),
            JsonValue("restore"), JsonValue("monitor")
        });
        std::cout << JsonValue(std::move(obj)).dump(2) << "\n";
        return;
    }

    print_banner();

    if (topic == "set") {
        print_section("USAGE: stretchctl set");
        std::cout << "  stretchctl set <WxH> [Hz] [options]\n"
                  << "  stretchctl set <WxH>@<Hz> [options]\n\n"
                  << "  Examples:\n"
                  << "    stretchctl set 1280x960\n"
                  << "    stretchctl set 1440x1080@60 --scaling full\n"
                  << "    stretchctl set 1024x768 --hz 75 --yes\n\n"
                  << "  Options:\n"
                  << "    --hz, --refresh <Hz>       Target refresh rate\n"
                  << "    --scaling <mode>           full | aspect | center | identity\n"
                  << "    --monitor, -m <selector>   Target monitor index, device, or name\n"
                  << "    --timeout <sec>            Rollback confirmation timeout (default: 15s)\n"
                  << "    --yes, -y                  Skip confirmation prompt (for scripts)\n";
        return;
    }
    if (topic == "scaling") {
        print_section("USAGE: stretchctl scaling");
        std::cout << "  stretchctl scaling <action> [options]\n\n"
                  << "  Actions:\n"
                  << "    status      Show current Windows CCD scaling & vendor guidance\n"
                  << "    full        Set Full-screen / stretched scaling\n"
                  << "    aspect      Set Aspect-ratio preserved scaling\n"
                  << "    center      Set Centered (no scaling / black bars)\n"
                  << "    identity    Set 1:1 Identity scaling\n\n"
                  << "  Options:\n"
                  << "    --monitor, -m <selector>   Target monitor\n"
                  << "    --gpu-scaling <on|off>     Reports GPU-vs-Display scaling control status\n";
        return;
    }
    if (topic == "profile") {
        print_section("USAGE: stretchctl profile");
        std::cout << "  stretchctl profile list\n"
                  << "  stretchctl profile save <name> [--description \"...\"] [--overwrite]\n"
                  << "  stretchctl profile apply <name> [--yes] [--timeout <sec>]\n"
                  << "  stretchctl profile delete <name>\n"
                  << "  stretchctl profile export <name> [output_path]\n"
                  << "  stretchctl profile import <file_path|name> [new_name] [--overwrite]\n";
        return;
    }

    print_section("USAGE");
    std::cout << "  stretchctl <command> [arguments] [options]\n";

    print_section("COMMANDS");
    print_kv("info", "Show GPU, monitor, resolution, scaling, and key modes");
    print_kv("modes", "List driver-supported display modes (--all, --aspect 4:3)");
    print_kv("set <WxH>", "Apply resolution (e.g. 1280x960, 1440x1080@60)");
    print_kv("native", "Restore monitor to its native resolution and refresh");
    print_kv("scaling", "Configure scaling: full | aspect | center | identity | status");
    print_kv("profile", "Manage profiles: list | save | apply | delete | export | import");
    print_kv("backup", "Capture display configuration snapshot");
    print_kv("restore", "Restore snapshot: restore [--latest | <id> | --list]");
    print_kv("monitor", "Manage monitors: list | select <target> | status [target]");

    print_section("GLOBAL OPTIONS");
    print_kv("-m, --monitor", "Select monitor by index, device (DISPLAY1), or name");
    print_kv("-y, --yes", "Non-interactive confirmation (skip rollback prompt)");
    print_kv("--timeout N", "Confirmation rollback timeout in seconds (1..300)");
    print_kv("--json", "Emit machine-readable JSON output");
    print_kv("--verbose", "Print detailed diagnostic logs to stderr");
    print_kv("-v, --version", "Print version information");
    print_kv("-h, --help", "Show this help or 'stretchctl help <command>'");
    std::cout << "\n";
}

JsonValue Formatter::monitor_to_json(const MonitorInfo& m) {
    JsonObject obj;
    obj["index"] = JsonValue(m.index);
    obj["device_name"] = JsonValue(m.device_name);
    obj["friendly_name"] = JsonValue(m.friendly_name);
    obj["device_id"] = JsonValue(m.device_id);
    obj["adapter_name"] = JsonValue(m.adapter_name);
    obj["is_primary"] = JsonValue(m.is_primary);
    obj["is_active"] = JsonValue(m.is_active);
    obj["is_connected"] = JsonValue(m.is_connected);
    obj["position"] = JsonValue(JsonObject{{"x", JsonValue(m.pos_x)}, {"y", JsonValue(m.pos_y)}});

    obj["current"] = JsonValue(JsonObject{
        {"width", JsonValue(m.current_width)},
        {"height", JsonValue(m.current_height)},
        {"refresh_hz", JsonValue(m.current_refresh_hz)},
        {"bpp", JsonValue(m.current_bpp)},
        {"aspect", JsonValue(format_aspect_ratio(m.current_width, m.current_height))}
    });
    obj["native"] = JsonValue(JsonObject{
        {"width", JsonValue(m.native_width)},
        {"height", JsonValue(m.native_height)},
        {"refresh_hz", JsonValue(m.native_refresh_hz)},
        {"aspect", JsonValue(format_aspect_ratio(m.native_width, m.native_height))}
    });
    obj["signal"] = JsonValue(JsonObject{
        {"width", JsonValue(m.signal_width)},
        {"height", JsonValue(m.signal_height)}
    });
    obj["orientation"] = JsonValue(to_string(m.orientation));
    obj["orientation_deg"] = JsonValue(static_cast<int>(m.orientation));
    obj["scaling"] = JsonValue(to_string(m.scaling));
    obj["scaling_query_supported"] = JsonValue(m.scaling_query_supported);

    obj["gpu"] = JsonValue(JsonObject{
        {"name", JsonValue(m.gpu.name)},
        {"vendor", JsonValue(to_string(m.gpu.vendor))},
        {"vendor_id", JsonValue(m.gpu.vendor_id)},
        {"device_id", JsonValue(m.gpu.device_id)},
        {"vram_bytes", JsonValue(m.gpu.dedicated_vram_bytes)}
    });

    JsonArray modes_arr;
    for (const auto& mode : m.supported_modes) {
        modes_arr.push_back(JsonValue(JsonObject{
            {"width", JsonValue(mode.width)},
            {"height", JsonValue(mode.height)},
            {"refresh_hz", JsonValue(mode.refresh_hz)},
            {"bpp", JsonValue(mode.bits_per_pixel)},
            {"interlaced", JsonValue(mode.interlaced)}
        }));
    }
    obj["supported_modes"] = JsonValue(std::move(modes_arr));
    return JsonValue(std::move(obj));
}

void Formatter::print_info(const std::vector<MonitorInfo>& monitors, const MonitorInfo& target) const {
    if (json_mode_) {
        JsonArray mons;
        for (const auto& m : monitors) mons.push_back(monitor_to_json(m));
        JsonObject root;
        root["version"] = JsonValue(STRETCHCTL_VERSION);
        root["active_target"] = JsonValue(target.device_name);
        root["monitors"] = JsonValue(std::move(mons));
        std::cout << JsonValue(std::move(root)).dump(2) << "\n";
        return;
    }

    print_banner();
    print_section("SYSTEM");

    std::string gpu_line = target.gpu.name.empty() ? target.adapter_name : target.gpu.name;
    if (target.gpu.dedicated_vram_bytes > 0) {
        gpu_line += " (" + format_vram(target.gpu.dedicated_vram_bytes) + ")";
    }
    print_kv("GPU", gpu_line);
    print_kv("VENDOR", to_string(target.gpu.vendor));

    std::string mon_label = target.friendly_name + " [" + target.device_name + "]";
    if (target.is_primary) mon_label += " (Primary)";
    print_kv("MONITOR", mon_label);
    if (!target.device_id.empty()) {
        print_kv("DEVICE ID", target.device_id);
    }

    std::string cur_res = std::to_string(target.current_width) + "x" + std::to_string(target.current_height) +
                          " (" + format_aspect_ratio(target.current_width, target.current_height) + ")";
    std::string nat_res = std::to_string(target.native_width) + "x" + std::to_string(target.native_height) +
                          "@" + std::to_string(target.native_refresh_hz) + "Hz";

    print_kv("RESOLUTION", cur_res);
    print_kv("NATIVE", nat_res);
    print_kv("REFRESH", std::to_string(target.current_refresh_hz) + "Hz");
    print_kv("ORIENTATION", to_string(target.orientation));
    print_kv("SCALING", target.scaling_query_supported ? to_string(target.scaling) : "Unavailable");
    print_kv("TOPOLOGY", "Position (" + std::to_string(target.pos_x) + ", " + std::to_string(target.pos_y) +
                         ") | Monitors: " + std::to_string(monitors.size()));

    // Summarize notable resolutions (Native + common stretched 4:3 / 16:10 + top modes)
    print_section("DISPLAY MODES (HIGHLIGHTS)");
    struct ResSummary {
        std::uint32_t w;
        std::uint32_t h;
        std::uint32_t max_hz;
    };
    std::vector<ResSummary> unique_res;
    for (const auto& m : target.supported_modes) {
        auto it = std::find_if(unique_res.begin(), unique_res.end(), [&](const ResSummary& r) {
            return r.w == m.width && r.h == m.height;
        });
        if (it == unique_res.end()) {
            unique_res.push_back({m.width, m.height, m.refresh_hz});
        } else if (m.refresh_hz > it->max_hz) {
            it->max_hz = m.refresh_hz;
        }
    }

    int shown = 0;
    for (const auto& r : unique_res) {
        if (shown >= 10) break;
        std::string res_str = std::to_string(r.w) + "x" + std::to_string(r.h);
        std::string tag = format_aspect_ratio(r.w, r.h);
        if (r.w == target.native_width && r.h == target.native_height) tag += "  Native";
        if (r.w == target.current_width && r.h == target.current_height) tag += "  [Current]";

        std::cout << "  [" << std::right << std::setw(2) << (shown + 1) << "] "
                  << std::left << std::setw(14) << res_str
                  << std::setw(10) << (std::to_string(r.max_hz) + "Hz")
                  << tag << "\n";
        ++shown;
    }

    if (unique_res.size() > static_cast<std::size_t>(shown)) {
        std::cout << "  " << dim("... " + std::to_string(unique_res.size() - shown) +
                  " more resolutions available (run 'stretchctl modes').") << "\n";
    }
    std::cout << "\n  Use: stretchctl set <resolution>\n\n";
}

void Formatter::print_modes(const MonitorInfo& monitor, bool show_all, const std::string& aspect_filter) const {
    if (json_mode_) {
        JsonObject root;
        root["monitor"] = JsonValue(monitor.device_name);
        root["friendly_name"] = JsonValue(monitor.friendly_name);
        JsonArray arr;
        for (const auto& m : monitor.supported_modes) {
            std::string ratio = format_aspect_ratio(m.width, m.height);
            if (!aspect_filter.empty() && to_lower(ratio) != to_lower(aspect_filter)) continue;
            arr.push_back(JsonValue(JsonObject{
                {"width", JsonValue(m.width)},
                {"height", JsonValue(m.height)},
                {"refresh_hz", JsonValue(m.refresh_hz)},
                {"bpp", JsonValue(m.bits_per_pixel)},
                {"aspect", JsonValue(ratio)},
                {"is_native", JsonValue(m.width == monitor.native_width && m.height == monitor.native_height)},
                {"is_current", JsonValue(m.width == monitor.current_width && m.height == monitor.current_height && m.refresh_hz == monitor.current_refresh_hz)}
            }));
        }
        root["modes"] = JsonValue(std::move(arr));
        std::cout << JsonValue(std::move(root)).dump(2) << "\n";
        return;
    }

    print_banner();
    print_section("DISPLAY MODES - " + monitor.friendly_name + " (" + monitor.device_name + ")");

    if (show_all) {
        int idx = 1;
        for (const auto& m : monitor.supported_modes) {
            std::string ratio = format_aspect_ratio(m.width, m.height);
            if (!aspect_filter.empty() && to_lower(ratio) != to_lower(aspect_filter)) continue;
            std::string res = std::to_string(m.width) + "x" + std::to_string(m.height);
            std::string tags = ratio;
            if (m.width == monitor.native_width && m.height == monitor.native_height) tags += " Native";
            if (m.width == monitor.current_width && m.height == monitor.current_height &&
                m.refresh_hz == monitor.current_refresh_hz) {
                tags += " [Current]";
            }
            std::cout << "  [" << std::right << std::setw(3) << idx++ << "] "
                      << std::left << std::setw(14) << res
                      << std::setw(8) << (std::to_string(m.refresh_hz) + "Hz")
                      << std::setw(8) << (std::to_string(m.bits_per_pixel) + "bpp")
                      << tags << "\n";
        }
    } else {
        struct GroupedMode {
            std::uint32_t w;
            std::uint32_t h;
            std::vector<std::uint32_t> hz_list;
        };
        std::vector<GroupedMode> grouped;
        for (const auto& m : monitor.supported_modes) {
            std::string ratio = format_aspect_ratio(m.width, m.height);
            if (!aspect_filter.empty() && to_lower(ratio) != to_lower(aspect_filter)) continue;
            auto it = std::find_if(grouped.begin(), grouped.end(), [&](const GroupedMode& g) {
                return g.w == m.width && g.h == m.height;
            });
            if (it == grouped.end()) {
                grouped.push_back({m.width, m.height, {m.refresh_hz}});
            } else {
                if (std::find(it->hz_list.begin(), it->hz_list.end(), m.refresh_hz) == it->hz_list.end()) {
                    it->hz_list.push_back(m.refresh_hz);
                }
            }
        }

        int idx = 1;
        for (auto& g : grouped) {
            std::sort(g.hz_list.begin(), g.hz_list.end());
            std::ostringstream hz_oss;
            for (std::size_t i = 0; i < g.hz_list.size(); ++i) {
                if (i > 0) hz_oss << ", ";
                hz_oss << g.hz_list[i] << "Hz";
            }
            std::string res = std::to_string(g.w) + "x" + std::to_string(g.h);
            std::string ratio = format_aspect_ratio(g.w, g.h);
            std::string tags = ratio;
            if (g.w == monitor.native_width && g.h == monitor.native_height) tags += " Native";
            if (g.w == monitor.current_width && g.h == monitor.current_height) tags += " [Current]";

            std::cout << "  [" << std::right << std::setw(2) << idx++ << "] "
                      << std::left << std::setw(13) << res
                      << std::setw(18) << tags
                      << dim("Refresh: ") << hz_oss.str() << "\n";
        }
        if (grouped.empty()) {
            std::cout << "  No matching display modes found.\n";
        }
    }
    std::cout << "\n  Tip: Use 'stretchctl modes --all' to list every refresh/bpp entry.\n\n";
}

void Formatter::print_scaling_status(const MonitorInfo& monitor) const {
    if (json_mode_) {
        JsonObject root;
        root["monitor"] = JsonValue(monitor.device_name);
        root["friendly_name"] = JsonValue(monitor.friendly_name);
        root["gpu_vendor"] = JsonValue(to_string(monitor.gpu.vendor));
        root["gpu_name"] = JsonValue(monitor.gpu.name);
        root["scaling"] = JsonValue(to_string(monitor.scaling));
        root["scaling_query_supported"] = JsonValue(monitor.scaling_query_supported);
        root["desktop_resolution"] = JsonValue(std::to_string(monitor.current_width) + "x" + std::to_string(monitor.current_height));
        root["active_signal_resolution"] = JsonValue(std::to_string(monitor.signal_width) + "x" + std::to_string(monitor.signal_height));
        root["native_resolution"] = JsonValue(std::to_string(monitor.native_width) + "x" + std::to_string(monitor.native_height));

        JsonArray guide;
        for (const auto& line : ScalingAdvisor::vendor_scaling_instructions(monitor.gpu.vendor, ScalingMode::Full)) {
            guide.push_back(JsonValue(line));
        }
        root["vendor_guidance"] = JsonValue(std::move(guide));
        std::cout << JsonValue(std::move(root)).dump(2) << "\n";
        return;
    }

    print_banner();
    print_section("SCALING STATUS - " + monitor.friendly_name);
    print_kv("MONITOR", monitor.device_name);
    print_kv("GPU", monitor.gpu.name + " (" + to_string(monitor.gpu.vendor) + ")");
    print_kv("DESKTOP", std::to_string(monitor.current_width) + "x" + std::to_string(monitor.current_height) +
                        " (" + format_aspect_ratio(monitor.current_width, monitor.current_height) + ")");
    if (monitor.signal_width > 0 && monitor.signal_height > 0) {
        print_kv("SIGNAL", std::to_string(monitor.signal_width) + "x" + std::to_string(monitor.signal_height));
    }
    print_kv("NATIVE", std::to_string(monitor.native_width) + "x" + std::to_string(monitor.native_height));
    print_kv("CCD SCALING", monitor.scaling_query_supported ? to_string(monitor.scaling) : "Not exposed by driver");

    if (monitor.current_width == monitor.native_width && monitor.current_height == monitor.native_height) {
        std::cout << "\n  Note: Desktop is currently at native resolution. Stretched scaling takes visual\n"
                  << "  effect when a non-native aspect resolution (e.g. 1280x960 or 1440x1080) is active.\n";
    }

    print_section("GPU CONTROL PANEL NOTE");
    std::cout << "  Windows CCD APIs control path scaling, while 'GPU vs Display' scaling override\n"
              << "  remains managed by the vendor driver control panel.\n\n";
    for (const auto& line : ScalingAdvisor::vendor_scaling_instructions(monitor.gpu.vendor, ScalingMode::Full)) {
        std::cout << "  " << line << "\n";
    }
    std::cout << "\n";
}

void Formatter::print_monitors(const std::vector<MonitorInfo>& monitors, const std::string& selected_id) const {
    if (json_mode_) {
        JsonArray arr;
        for (const auto& m : monitors) arr.push_back(monitor_to_json(m));
        JsonObject root;
        root["selected_monitor"] = JsonValue(selected_id);
        root["monitors"] = JsonValue(std::move(arr));
        std::cout << JsonValue(std::move(root)).dump(2) << "\n";
        return;
    }

    print_banner();
    print_section("CONNECTED MONITORS");
    for (const auto& m : monitors) {
        bool is_sel = (!selected_id.empty() &&
                       (to_lower(selected_id) == to_lower(m.device_name) ||
                        (!m.device_id.empty() && to_lower(selected_id) == to_lower(m.device_id))));
        std::string flags;
        if (m.is_primary) flags += "[Primary] ";
        if (is_sel) flags += "[Selected] ";
        std::cout << "  [" << m.index << "] " << std::left << std::setw(14) << m.device_name
                  << std::setw(24) << m.friendly_name
                  << std::setw(18) << (std::to_string(m.current_width) + "x" + std::to_string(m.current_height) + "@" + std::to_string(m.current_refresh_hz) + "Hz")
                  << accent(flags) << "\n";
    }
    std::cout << "\n  Use: stretchctl monitor select <index|device>\n\n";
}

void Formatter::print_monitor_status(const MonitorInfo& m, bool is_selected) const {
    if (json_mode_) {
        JsonObject root = monitor_to_json(m).as_object();
        root["is_selected_default"] = JsonValue(is_selected);
        std::cout << JsonValue(std::move(root)).dump(2) << "\n";
        return;
    }

    print_banner();
    print_section("MONITOR STATUS");
    print_kv("INDEX", std::to_string(m.index));
    print_kv("DEVICE", m.device_name);
    print_kv("NAME", m.friendly_name);
    print_kv("PRIMARY", m.is_primary ? "Yes" : "No");
    print_kv("SELECTED", is_selected ? "Yes (persisted default)" : "No");
    print_kv("RESOLUTION", std::to_string(m.current_width) + "x" + std::to_string(m.current_height) + "@" + std::to_string(m.current_refresh_hz) + "Hz");
    print_kv("NATIVE", std::to_string(m.native_width) + "x" + std::to_string(m.native_height) + "@" + std::to_string(m.native_refresh_hz) + "Hz");
    print_kv("POSITION", "(" + std::to_string(m.pos_x) + ", " + std::to_string(m.pos_y) + ")");
    print_kv("ORIENTATION", to_string(m.orientation));
    print_kv("SCALING", to_string(m.scaling));
    std::cout << "\n";
}

void Formatter::print_profiles(const std::vector<DisplayProfile>& profiles) const {
    if (json_mode_) {
        JsonArray arr;
        for (const auto& p : profiles) {
            JsonArray mons;
            for (const auto& m : p.monitors) {
                mons.push_back(JsonValue(JsonObject{
                    {"device_name", JsonValue(m.device_name)},
                    {"width", JsonValue(m.width)},
                    {"height", JsonValue(m.height)},
                    {"refresh_hz", JsonValue(m.refresh_hz)},
                    {"scaling", JsonValue(to_string(m.scaling))}
                }));
            }
            arr.push_back(JsonValue(JsonObject{
                {"name", JsonValue(p.name)},
                {"description", JsonValue(p.description)},
                {"updated_at", JsonValue(p.updated_at)},
                {"monitors", JsonValue(std::move(mons))}
            }));
        }
        std::cout << JsonValue(JsonObject{{"profiles", JsonValue(std::move(arr))}}).dump(2) << "\n";
        return;
    }

    print_banner();
    print_section("SAVED PROFILES");
    if (profiles.empty()) {
        std::cout << "  No profiles saved yet.\n"
                  << "  Create one with: stretchctl profile save gaming\n\n";
        return;
    }
    for (const auto& p : profiles) {
        std::ostringstream summary;
        for (std::size_t i = 0; i < p.monitors.size(); ++i) {
            if (i > 0) summary << ", ";
            const auto& m = p.monitors[i];
            summary << m.device_name << ":" << m.width << "x" << m.height << "@" << m.refresh_hz << "Hz"
                    << " (" << to_string(m.scaling) << ")";
        }
        std::cout << "  " << std::left << std::setw(18) << accent(p.name)
                  << summary.str() << "\n";
        if (!p.description.empty()) {
            std::cout << "  " << std::setw(18) << "" << dim(p.description) << "\n";
        }
    }
    std::cout << "\n";
}

void Formatter::print_backups(const std::vector<BackupSnapshot>& backups) const {
    if (json_mode_) {
        JsonArray arr;
        for (const auto& b : backups) {
            JsonArray mons;
            for (const auto& m : b.monitors) {
                mons.push_back(JsonValue(JsonObject{
                    {"device_name", JsonValue(m.device_name)},
                    {"width", JsonValue(m.width)},
                    {"height", JsonValue(m.height)},
                    {"refresh_hz", JsonValue(m.refresh_hz)}
                }));
            }
            arr.push_back(JsonValue(JsonObject{
                {"id", JsonValue(b.id)},
                {"created_at", JsonValue(b.created_at)},
                {"note", JsonValue(b.note)},
                {"monitors", JsonValue(std::move(mons))}
            }));
        }
        std::cout << JsonValue(JsonObject{{"backups", JsonValue(std::move(arr))}}).dump(2) << "\n";
        return;
    }

    print_banner();
    print_section("BACKUP SNAPSHOTS");
    if (backups.empty()) {
        std::cout << "  No backup snapshots found.\n\n";
        return;
    }
    for (std::size_t i = 0; i < backups.size(); ++i) {
        const auto& b = backups[i];
        std::ostringstream summary;
        for (std::size_t j = 0; j < b.monitors.size(); ++j) {
            if (j > 0) summary << ", ";
            summary << b.monitors[j].device_name << ":" << b.monitors[j].width << "x"
                    << b.monitors[j].height << "@" << b.monitors[j].refresh_hz << "Hz";
        }
        std::cout << "  " << (i == 0 ? ok_text("[LATEST] ") : "         ")
                  << std::left << std::setw(30) << b.id
                  << std::setw(22) << b.created_at
                  << summary.str() << "\n";
        if (!b.note.empty()) {
            std::cout << "           " << dim("Note: " + b.note) << "\n";
        }
    }
    std::cout << "\n";
}

void Formatter::print_operation_result(const OperationResult& result) const {
    if (json_mode_) {
        JsonObject root;
        root["success"] = JsonValue(result.success);
        root["unsupported"] = JsonValue(result.unsupported);
        root["verified"] = JsonValue(result.verified);
        root["exit_code"] = JsonValue(static_cast<int>(result.exit_code));
        root["message"] = JsonValue(result.message);
        if (!result.details.empty()) root["details"] = JsonValue(result.details);
        if (!result.guidance.empty()) {
            JsonArray g;
            for (const auto& line : result.guidance) g.push_back(JsonValue(line));
            root["guidance"] = JsonValue(std::move(g));
        }
        std::cout << JsonValue(std::move(root)).dump(2) << "\n";
        return;
    }

    if (result.success) {
        std::cout << "\n  " << ok_text("[OK] ") << result.message << "\n";
    } else if (result.unsupported) {
        std::cout << "\n  " << warn_text("[UNSUPPORTED] ") << result.message << "\n";
    } else {
        std::cout << "\n  " << err_text("[ERROR] ") << result.message << "\n";
    }

    if (!result.details.empty()) {
        std::cout << "  " << dim(result.details) << "\n";
    }
    if (!result.guidance.empty()) {
        std::cout << "\n";
        for (const auto& line : result.guidance) {
            std::cout << "  " << line << "\n";
        }
    }
    std::cout << "\n";
}

void Formatter::print_error(const std::string& message, const std::string& suggestion) const {
    if (json_mode_) {
        JsonObject root;
        root["success"] = JsonValue(false);
        root["error"] = JsonValue(message);
        if (!suggestion.empty()) root["suggestion"] = JsonValue(suggestion);
        std::cout << JsonValue(std::move(root)).dump(2) << "\n";
        return;
    }

    std::cerr << "\n  " << err_text("[ERROR] ") << message << "\n";
    if (!suggestion.empty()) {
        std::cerr << "  Did you mean '" << suggestion << "'?\n";
    }
    std::cerr << "\n";
}

} // namespace stretchctl
