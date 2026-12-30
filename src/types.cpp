#include "stretchctl/types.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <numeric>

namespace stretchctl {

namespace {

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool parse_uint_strict(const std::string& s, std::uint32_t& out) {
    if (s.empty()) return false;
    for (unsigned char c : s) {
        if (!std::isdigit(c)) return false;
    }
    try {
        unsigned long val = std::stoul(s);
        if (val > 0xFFFFFFFFUL) return false;
        out = static_cast<std::uint32_t>(val);
        return true;
    } catch (...) {
        return false;
    }
}

} // namespace

std::string to_string(GpuVendor vendor) {
    switch (vendor) {
        case GpuVendor::Nvidia: return "NVIDIA";
        case GpuVendor::Amd: return "AMD";
        case GpuVendor::Intel: return "Intel";
        case GpuVendor::MicrosoftBasic: return "Microsoft Basic";
        default: return "Unknown";
    }
}

std::string to_string(ScalingMode mode) {
    switch (mode) {
        case ScalingMode::Full: return "Full-screen";
        case ScalingMode::Aspect: return "Aspect-ratio";
        case ScalingMode::Center: return "Centered";
        case ScalingMode::Identity: return "Identity (1:1)";
        case ScalingMode::Preferred: return "Driver Preferred";
        case ScalingMode::Custom: return "Custom";
        default: return "Unknown";
    }
}

std::string to_string(Orientation orientation) {
    switch (orientation) {
        case Orientation::Landscape: return "Landscape (0 deg)";
        case Orientation::Portrait: return "Portrait (90 deg)";
        case Orientation::LandscapeFlipped: return "Landscape Flipped (180 deg)";
        case Orientation::PortraitFlipped: return "Portrait Flipped (270 deg)";
        default: return "Unknown";
    }
}

std::optional<ScalingMode> parse_scaling_mode(const std::string& text) {
    std::string lower = to_lower(text);
    if (lower == "full" || lower == "fullscreen" || lower == "full-screen" || lower == "stretch" || lower == "stretched") {
        return ScalingMode::Full;
    }
    if (lower == "aspect" || lower == "aspect-ratio" || lower == "preserve" || lower == "preserve-aspect") {
        return ScalingMode::Aspect;
    }
    if (lower == "center" || lower == "centered") {
        return ScalingMode::Center;
    }
    if (lower == "identity" || lower == "identity (1:1)" || lower == "1:1" || lower == "none") {
        return ScalingMode::Identity;
    }
    if (lower == "preferred" || lower == "driver preferred" || lower == "default") {
        return ScalingMode::Preferred;
    }
    if (lower == "custom") {
        return ScalingMode::Custom;
    }
    return std::nullopt;
}

std::optional<Orientation> parse_orientation(int degrees) {
    switch (degrees) {
        case 0: return Orientation::Landscape;
        case 90: return Orientation::Portrait;
        case 180: return Orientation::LandscapeFlipped;
        case 270: return Orientation::PortraitFlipped;
        default: return std::nullopt;
    }
}

std::string format_aspect_ratio(std::uint32_t width, std::uint32_t height) {
    if (width == 0 || height == 0) return "-";
    if (width == 1366 && height == 768) return "16:9";
    std::uint32_t g = std::gcd(width, height);
    std::uint32_t aw = width / g;
    std::uint32_t ah = height / g;
    if (aw == 8 && ah == 5) {
        return "16:10";
    }
    if (aw == 64 && ah == 27) {
        return "21:9";
    }
    if (aw == 43 && ah == 18) {
        return "21:9";
    }
    return std::to_string(aw) + ":" + std::to_string(ah);
}

std::vector<GroupedResolution> group_resolutions(const MonitorInfo& monitor,
                                                 const std::string& aspect_filter) {
    std::vector<GroupedResolution> out;
    for (const auto& m : monitor.supported_modes) {
        if (!aspect_filter.empty()) {
            std::string ratio = to_lower(format_aspect_ratio(m.width, m.height));
            if (ratio != to_lower(aspect_filter)) continue;
        }
        auto it = std::find_if(out.begin(), out.end(), [&](const GroupedResolution& g) {
            return g.width == m.width && g.height == m.height;
        });
        if (it == out.end()) {
            GroupedResolution g;
            g.width = m.width;
            g.height = m.height;
            g.max_refresh_hz = m.refresh_hz;
            g.refresh_hz_list.push_back(m.refresh_hz);
            out.push_back(std::move(g));
            continue;
        }
        it->max_refresh_hz = std::max(it->max_refresh_hz, m.refresh_hz);
        if (std::find(it->refresh_hz_list.begin(), it->refresh_hz_list.end(), m.refresh_hz) ==
            it->refresh_hz_list.end()) {
            it->refresh_hz_list.push_back(m.refresh_hz);
        }
    }
    for (auto& g : out) {
        std::sort(g.refresh_hz_list.begin(), g.refresh_hz_list.end());
    }
    return out;
}

bool parse_resolution_string(const std::string& input,
                             std::uint32_t& out_width,
                             std::uint32_t& out_height,
                             std::optional<std::uint32_t>& out_refresh_hz,
                             std::string& out_error) {
    out_refresh_hz.reset();
    std::string s = to_lower(input);

    // Trim whitespace
    auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        out_error = "Resolution string cannot be empty.";
        return false;
    }
    auto last = s.find_last_not_of(" \t\r\n");
    s = s.substr(first, last - first + 1);

    std::string res_part = s;
    auto at_pos = s.find('@');
    if (at_pos != std::string::npos) {
        res_part = s.substr(0, at_pos);
        std::string hz_part = s.substr(at_pos + 1);
        if (hz_part.size() > 2 && hz_part.substr(hz_part.size() - 2) == "hz") {
            hz_part = hz_part.substr(0, hz_part.size() - 2);
        }
        std::uint32_t hz = 0;
        if (!parse_uint_strict(hz_part, hz)) {
            out_error = "Invalid refresh rate after '@' in '" + input + "'. Expected e.g. 1280x960@60.";
            return false;
        }
        if (!validate_refresh_rate(hz, out_error)) {
            return false;
        }
        out_refresh_hz = hz;
    }

    auto x_pos = res_part.find('x');
    if (x_pos == std::string::npos || res_part.find('x', x_pos + 1) != std::string::npos) {
        out_error = "Invalid resolution format '" + input + "'. Expected <width>x<height> (e.g. 1280x960).";
        return false;
    }

    std::string w_str = res_part.substr(0, x_pos);
    std::string h_str = res_part.substr(x_pos + 1);

    std::uint32_t w = 0;
    std::uint32_t h = 0;
    if (!parse_uint_strict(w_str, w) || !parse_uint_strict(h_str, h)) {
        out_error = "Width and height must be positive integers in '" + input + "'.";
        return false;
    }

    if (w < 320 || h < 200 || w > 16384 || h > 16384) {
        out_error = "Resolution " + std::to_string(w) + "x" + std::to_string(h) +
                    " is outside safe display bounds (320x200 to 16384x16384).";
        return false;
    }

    out_width = w;
    out_height = h;
    return true;
}

bool validate_refresh_rate(std::uint32_t hz, std::string& out_error) {
    if (hz < 23 || hz > 1000) {
        out_error = "Refresh rate " + std::to_string(hz) + "Hz is out of valid range (23Hz to 1000Hz).";
        return false;
    }
    return true;
}

std::string current_iso8601_utc() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tm_utc{};
#ifdef _WIN32
    gmtime_s(&tm_utc, &t);
#else
    gmtime_r(&t, &tm_utc);
#endif
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
                  tm_utc.tm_year + 1900,
                  tm_utc.tm_mon + 1,
                  tm_utc.tm_mday,
                  tm_utc.tm_hour,
                  tm_utc.tm_min,
                  tm_utc.tm_sec);
    return std::string(buf);
}

} // namespace stretchctl
