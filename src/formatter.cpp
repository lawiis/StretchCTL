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
    SetConsoleOutputCP(CP_UTF8);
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

std::string pad(const std::string& s, std::size_t width) {
    if (s.size() >= width) return s;
    return s + std::string(width - s.size(), ' ');
}

} // namespace

Formatter::Formatter(bool json_mode)
    : json_mode_(json_mode),
      use_ansi_(!json_mode && detect_ansi_support()) {}

std::string Formatter::dim(const std::string& s) const {
    return use_ansi_ ? ("\x1b[90m" + s + "\x1b[0m") : s;
}

std::string Formatter::bold(const std::string& s) const {
    return use_ansi_ ? ("\x1b[1m" + s + "\x1b[0m") : s;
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

std::string Formatter::glyph(const std::string& ansi, const std::string& plain) const {
    return use_ansi_ ? ansi : plain;
}

std::string Formatter::header_row(const std::string& cols) const {
    return "  " + dim(cols) + "\n";
}

void Formatter::print_section(const std::string& title) const {
    const std::string rule_ch = glyph("─", "-");
    int remaining = 64 - static_cast<int>(title.size());
    if (remaining < 3) remaining = 3;
    std::string dashes;
    for (int i = 0; i < remaining; ++i) dashes += rule_ch;
    std::cout << "\n  " << glyph("── ", "-- ") << bold(accent(title)) << " " << dim(dashes) << "\n";
}

void Formatter::print_kv(const std::string& key, const std::string& value) const {
    std::string padded = key;
    if (padded.size() < 15) padded.append(15 - padded.size(), ' ');
    std::cout << "  " << dim(padded) << value << "\n";
}

void Formatter::print_note(const std::string& message) const {
    if (json_mode_) return;
    std::cout << "  " << glyph("· ", "* ") << dim(message) << "\n";
}

void Formatter::print_banner() const {
    if (json_mode_) return;
    std::cout << "\n  " << bold(accent("STRETCHCTL")) << " " << bold("v" STRETCHCTL_VERSION)
              << dim("  " + glyph("·", "-") + "  Windows Display & Stretch Resolution Utility") << "\n";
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
    std::cout << bold(accent("StretchCTL")) << " " << bold("v" STRETCHCTL_VERSION)
              << dim("  " + glyph("·", "-") + "  Windows x64 Native CLI") << "\n";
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
            JsonValue("restore"), JsonValue("monitor"), JsonValue("gui")
        });
        std::cout << JsonValue(std::move(obj)).dump(2) << "\n";
        return;
    }

    print_banner();

    if (topic == "set") {
        print_section("USAGE: stretchctl set");
        std::cout << "  stretchctl set <WxH> [Hz] [options]\n"
                  << "  stretchctl set <WxH>@<Hz> [options]\n"
                  << "  stretchctl set <mode-number> [Hz] [options]\n\n"
                  << "  Examples:\n"
                  << "    stretchctl set 1280x960\n"
                  << "    stretchctl set 1440x1080@60 --scaling full\n"
                  << "    stretchctl set 1024x768 --hz 75 --yes\n"
                  << "    stretchctl set 2          # mode #2 from 'ctl modes' list\n\n"
                  << "  A plain number selects the matching entry from the numbered\n"
                  << "  'ctl modes' list, so no need to type the resolution.\n\n"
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

    auto print_item = [this](const std::string& key, const std::string& desc) {
        std::cout << "  " << accent(pad(key, 20)) << desc << "\n";
    };

    print_section("COMMANDS");
    print_item("info", "Show GPU, monitor, resolution, scaling, and key modes");
    print_item("modes", "List driver-supported display modes (--all, --aspect 4:3)");
    print_item("set <N|WxH>", "Apply resolution by list number (ctl modes) or size");
    print_item("native", "Restore monitor to its native resolution and refresh");
    print_item("scaling", "Configure scaling: full | aspect | center | identity | status");
    print_item("profile", "Manage profiles: list | save | apply | delete | export | import");
    print_item("backup", "Capture display configuration snapshot");
    print_item("restore", "Restore snapshot: restore [--latest | <id> | --list]");
    print_item("monitor", "Manage monitors: list | select <target> | status [target]");
    print_item("gui", "Open friendly web GUI in your browser (--port, --no-browser)");

    print_section("GLOBAL OPTIONS");
    print_item("-m, --monitor", "Select monitor by index, device (DISPLAY1), or name");
    print_item("-y, --yes", "Non-interactive confirmation (skip rollback prompt)");
    print_item("--timeout N", "Confirmation rollback timeout in seconds (1..300)");
    print_item("--json", "Emit machine-readable JSON output");
    print_item("--port N", "TCP port for 'gui' command (default: 8765)");
    print_item("--no-browser", "Start 'gui' server without opening the browser");
    print_item("--verbose", "Print detailed diagnostic logs to stderr");
    print_item("-v, --version", "Print version information");
    print_item("-h, --help", "Show this help or 'stretchctl help <command>'");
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
    print_section("HARDWARE");

    std::string gpu_line = target.gpu.name.empty() ? target.adapter_name : target.gpu.name;
    if (target.gpu.dedicated_vram_bytes > 0) {
        gpu_line += dim("  (" + format_vram(target.gpu.dedicated_vram_bytes) + ")");
    }
    print_kv("GPU", bold(gpu_line));
    print_kv("VENDOR", to_string(target.gpu.vendor));

    std::string mon_label = target.friendly_name + dim("  " + target.device_name);
    if (target.is_primary) mon_label += accent("  " + glyph("★", "*") + " primary");
    print_kv("MONITOR", mon_label);
    if (!target.device_id.empty()) {
        print_kv("DEVICE ID", dim(target.device_id));
    }

    std::string cur_res = std::to_string(target.current_width) + "x" + std::to_string(target.current_height);
    std::string cur_ratio = format_aspect_ratio(target.current_width, target.current_height);
    std::string nat_res = std::to_string(target.native_width) + "x" + std::to_string(target.native_height) +
                          "@" + std::to_string(target.native_refresh_hz) + "Hz";

    print_section("DISPLAY");
    print_kv("RESOLUTION", bold(cur_res) + accent("  (" + cur_ratio + ")"));
    print_kv("NATIVE", nat_res);
    print_kv("REFRESH", std::to_string(target.current_refresh_hz) + "Hz");
    print_kv("ORIENTATION", to_string(target.orientation));
    print_kv("SCALING", target.scaling_query_supported ? bold(to_string(target.scaling)) : dim("Unavailable"));
    print_kv("TOPOLOGY", "Position (" + std::to_string(target.pos_x) + ", " + std::to_string(target.pos_y) + ")" +
                         dim("  |  Monitors: " + std::to_string(monitors.size())));

    // Summarize notable resolutions (Native + common stretched 4:3 / 16:10 + top modes)
    print_section("MODES HIGHLIGHT");
    auto unique_res = group_resolutions(target);

    std::cout << header_row(pad(glyph("#", "No."), 4) + pad("RESOLUTION", 16) +
                            pad("MAX HZ", 11) + "NOTES");
    int shown = 0;
    for (const auto& r : unique_res) {
        if (shown >= 10) break;
        std::string res_str = std::to_string(r.width) + "x" + std::to_string(r.height);
        std::vector<std::string> notes;
        bool is_cur = r.width == target.current_width && r.height == target.current_height;
        notes.push_back(accent(format_aspect_ratio(r.width, r.height)));
        if (r.width == target.native_width && r.height == target.native_height) notes.push_back(warn_text("native"));
        if (is_cur) notes.push_back(ok_text("current"));

        std::string num = std::to_string(shown + 1);
        num += std::string(num.size() < 4 ? 4 - num.size() : 0, ' ');
        std::string res_col = res_str + std::string(res_str.size() < 16 ? 16 - res_str.size() : 0, ' ');
        std::string hz_str = std::to_string(r.max_refresh_hz) + "Hz";
        hz_str += std::string(hz_str.size() < 11 ? 11 - hz_str.size() : 0, ' ');

        std::cout << "  " << dim(num) << (is_cur ? bold(res_col) : res_col) << hz_str;
        for (std::size_t i = 0; i < notes.size(); ++i) {
            std::cout << (i ? dim(" " + glyph("·", "-") + " ") : " ") << notes[i];
        }
        std::cout << "\n";
        ++shown;
    }

    if (unique_res.size() > static_cast<std::size_t>(shown)) {
        std::cout << "  " << dim("... " + std::to_string(unique_res.size() - shown) +
                  " more resolutions (run 'stretchctl modes').") << "\n";
    }
    std::cout << "\n  " << dim(glyph("→", ">") + " stretchctl set <number | WxH>") << "\n\n";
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
    print_section("DISPLAY MODES " + glyph("—", "-") + " " + monitor.friendly_name + " (" + monitor.device_name + ")");

    auto groups = group_resolutions(monitor, aspect_filter);

    if (show_all) {
        std::cout << header_row(pad(glyph("#", "No."), 4) + pad("RESOLUTION", 16) +
                                pad("HZ", 6) + pad("BPP", 7) + "NOTES");
        auto group_no = [&](std::uint32_t w, std::uint32_t h) -> int {
            for (std::size_t i = 0; i < groups.size(); ++i) {
                if (groups[i].width == w && groups[i].height == h) return static_cast<int>(i + 1);
            }
            return 0;
        };
        for (const auto& m : monitor.supported_modes) {
            std::string ratio = format_aspect_ratio(m.width, m.height);
            if (!aspect_filter.empty() && to_lower(ratio) != to_lower(aspect_filter)) continue;
            std::string res = std::to_string(m.width) + "x" + std::to_string(m.height);
            std::vector<std::string> notes;
            notes.push_back(accent(ratio));
            if (m.width == monitor.native_width && m.height == monitor.native_height) notes.push_back(warn_text("native"));
            if (m.width == monitor.current_width && m.height == monitor.current_height &&
                m.refresh_hz == monitor.current_refresh_hz) {
                notes.push_back(ok_text("current"));
            }

            std::string num = pad(std::to_string(group_no(m.width, m.height)), 4);
            std::string res_col = pad(res, 16);
            std::string hz_col = pad(std::to_string(m.refresh_hz) + "Hz", 6);
            std::string bpp_col = pad(std::to_string(m.bits_per_pixel) + "bpp", 7);
            std::cout << "  " << dim(num) << res_col << hz_col << bpp_col;
            for (std::size_t i = 0; i < notes.size(); ++i) {
                std::cout << (i ? dim(" " + glyph("·", "-") + " ") : " ") << notes[i];
            }
            std::cout << "\n";
        }
    } else {
        std::cout << header_row(pad(glyph("#", "No."), 4) + pad("RESOLUTION", 16) +
                                pad("ASPECT", 9) + "REFRESH RATES");
        int idx = 1;
        for (const auto& g : groups) {
            std::ostringstream hz_oss;
            for (std::size_t i = 0; i < g.refresh_hz_list.size(); ++i) {
                if (i > 0) hz_oss << " " << glyph("·", "-") << " ";
                hz_oss << g.refresh_hz_list[i];
            }
            std::string res = std::to_string(g.width) + "x" + std::to_string(g.height);
            std::string ratio = format_aspect_ratio(g.width, g.height);

            bool is_native = g.width == monitor.native_width && g.height == monitor.native_height;
            bool is_current = g.width == monitor.current_width && g.height == monitor.current_height;

            std::string num = pad(std::to_string(idx), 4);
            std::string res_col = pad(res, 16);
            std::string ratio_col = pad(ratio, 9);
            std::cout << "  " << dim(num) << (is_current ? bold(res_col) : res_col)
                      << accent(ratio_col) << hz_oss.str() << "Hz";
            if (is_native) std::cout << "  " << warn_text("native");
            if (is_current) std::cout << "  " << ok_text("current");
            std::cout << "\n";
            ++idx;
        }
        if (groups.empty()) {
            std::cout << "  " << dim("No matching display modes found.") << "\n";
        }
    }
    std::cout << "\n  " << dim(glyph("→", ">") + " apply by number: stretchctl set 2   |   every entry: modes --all") << "\n\n";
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
    print_section("SCALING STATUS " + glyph("—", "-") + " " + monitor.friendly_name);
    print_kv("MONITOR", monitor.device_name);
    print_kv("GPU", monitor.gpu.name + dim("  (" + to_string(monitor.gpu.vendor) + ")"));
    print_kv("DESKTOP", std::to_string(monitor.current_width) + "x" + std::to_string(monitor.current_height) +
                        accent("  (" + format_aspect_ratio(monitor.current_width, monitor.current_height) + ")"));
    if (monitor.signal_width > 0 && monitor.signal_height > 0) {
        print_kv("SIGNAL", std::to_string(monitor.signal_width) + "x" + std::to_string(monitor.signal_height));
    }
    print_kv("NATIVE", std::to_string(monitor.native_width) + "x" + std::to_string(monitor.native_height));
    print_kv("CCD SCALING", monitor.scaling_query_supported ? bold(to_string(monitor.scaling)) : dim("Not exposed by driver"));

    if (monitor.current_width == monitor.native_width && monitor.current_height == monitor.native_height) {
        std::cout << "\n" << "  " << warn_text(glyph("!", "!") + " " + "Native resolution active") << "\n";
        print_note("Stretched scaling takes visual effect when a non-native aspect\n         resolution (e.g. 1280x960 or 1440x1080) is active.");
    }

    print_section("GPU CONTROL PANEL NOTE");
    std::cout << "  " << dim("Windows CCD APIs control path scaling, while 'GPU vs Display' scaling override") << "\n"
              << "  " << dim("remains managed by the vendor driver control panel.") << "\n";
    for (const auto& line : ScalingAdvisor::vendor_scaling_instructions(monitor.gpu.vendor, ScalingMode::Full)) {
        std::cout << "  " << accent(glyph("▸", ">")) << " " << line << "\n";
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
    std::cout << header_row("IDX   DEVICE          NAME                      CURRENT");
    for (const auto& m : monitors) {
        bool is_sel = (!selected_id.empty() &&
                       (to_lower(selected_id) == to_lower(m.device_name) ||
                        (!m.device_id.empty() && to_lower(selected_id) == to_lower(m.device_id))));
        std::string flags;
        if (m.is_primary) flags += ok_text("primary");
        if (is_sel) {
            if (!flags.empty()) flags += dim(" " + glyph("·", "-") + " ");
            flags += accent("selected");
        }

        std::string idx_col = pad(std::to_string(m.index), 4) + "  ";
        std::string dev_col = pad(m.device_name, 16);
        std::string name_col = pad(m.friendly_name, 26);
        std::string cur = std::to_string(m.current_width) + "x" + std::to_string(m.current_height) +
                          "@" + std::to_string(m.current_refresh_hz) + "Hz";

        std::cout << "  " << dim(idx_col) << (is_sel ? bold(dev_col) : dev_col) << name_col << cur;
        if (!flags.empty()) std::cout << "  " << flags;
        std::cout << "\n";
    }
    std::cout << "\n  " << dim(glyph("→", ">") + " stretchctl monitor select <index|device>") << "\n\n";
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
    print_kv("PRIMARY", m.is_primary ? ok_text("yes") : dim("no"));
    print_kv("SELECTED", is_selected ? ok_text("yes (persisted default)") : dim("no"));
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
        std::cout << "  " << dim("No profiles saved yet.") << "\n";
        std::cout << "  " << dim(glyph("→", ">") + " create one with: stretchctl profile save gaming") << "\n\n";
        return;
    }
    for (const auto& p : profiles) {
        std::cout << "  " << bold(accent(p.name)) << "\n";
        for (const auto& m : p.monitors) {
            std::string dev = m.device_name.empty() ? "monitor" : m.device_name;
            std::cout << "    " << dim(pad(dev, 16))
                      << bold(std::to_string(m.width) + "x" + std::to_string(m.height) +
                              "@" + std::to_string(m.refresh_hz) + "Hz")
                      << accent("  " + to_string(m.scaling)) << "\n";
        }
        if (!p.description.empty()) {
            std::cout << "    " << dim(p.description) << "\n";
        }
        std::cout << "    " << dim(glyph("→", ">") + " stretchctl profile apply \"" + p.name + "\"") << "\n";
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
        std::cout << "  " << dim("No backup snapshots found.") << "\n\n";
        return;
    }
    std::cout << header_row("        ID                            CREATED               CONFIG");
    for (std::size_t i = 0; i < backups.size(); ++i) {
        const auto& b = backups[i];
        std::ostringstream summary;
        for (std::size_t j = 0; j < b.monitors.size(); ++j) {
            if (j > 0) summary << " " << glyph("·", "-") << " ";
            summary << b.monitors[j].device_name << " " << b.monitors[j].width << "x"
                    << b.monitors[j].height << "@" << b.monitors[j].refresh_hz << "Hz";
        }
        std::string tag_col = i == 0 ? ok_text(pad("latest", 7)) : pad("       ", 7);
        std::cout << "  " << tag_col
                  << bold(pad(b.id, 30)) << dim(pad(b.created_at, 22)) << summary.str() << "\n";
        if (!b.note.empty()) {
            std::cout << "         " << dim("\"" + b.note + "\"") << "\n";
        }
    }
    std::cout << "\n  " << dim(glyph("→", ">") + " stretchctl restore --latest") << "\n\n";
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

    std::cout << "\n  ";
    if (result.success) {
        std::cout << ok_text(bold(pad(glyph("✔ ", "") + "OK", 9))) << " " << result.message << "\n";
    } else if (result.unsupported) {
        std::cout << warn_text(bold(pad(glyph("▲ ", "") + "UNSUPPORTED", 15))) << " " << result.message << "\n";
    } else {
        std::cout << err_text(bold(pad(glyph("✖ ", "") + "ERROR", 9))) << " " << result.message << "\n";
    }

    if (!result.details.empty()) {
        std::cout << "  " << dim("  " + result.details) << "\n";
    }
    if (!result.guidance.empty()) {
        std::cout << "\n";
        for (const auto& line : result.guidance) {
            std::cout << "  " << accent(glyph("▸", ">")) << " " << line << "\n";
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

    std::cerr << "\n  " << err_text(bold(pad(glyph("✖ ", "") + "ERROR", 9))) << " " << message << "\n";
    if (!suggestion.empty()) {
        std::cerr << "  " << dim(glyph("→", ">")) << " " << "Did you mean " << accent("'" + suggestion + "'") << "?\n";
    }
    std::cerr << "\n";
}

} // namespace stretchctl
