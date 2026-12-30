#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace stretchctl {

enum class ExitCode : int {
    Success = 0,
    GeneralError = 1,
    InvalidUsage = 2,
    UnsupportedOperation = 3,
    NotFound = 4,
    RolledBack = 5
};

enum class GpuVendor {
    Unknown,
    Nvidia,
    Amd,
    Intel,
    MicrosoftBasic
};

enum class ScalingMode {
    Unknown,
    Full,       // DISPLAYCONFIG_SCALING_STRETCHED
    Aspect,     // DISPLAYCONFIG_SCALING_ASPECTRATIOCENTEREDMAX
    Center,     // DISPLAYCONFIG_SCALING_CENTERED
    Identity,   // DISPLAYCONFIG_SCALING_IDENTITY
    Preferred,  // DISPLAYCONFIG_SCALING_PREFERRED
    Custom      // DISPLAYCONFIG_SCALING_CUSTOM
};

enum class Orientation {
    Landscape = 0,          // DMDO_DEFAULT / DISPLAYCONFIG_ROTATION_IDENTITY
    Portrait = 90,          // DMDO_90 / DISPLAYCONFIG_ROTATION_ROTATE90
    LandscapeFlipped = 180, // DMDO_180 / DISPLAYCONFIG_ROTATION_ROTATE180
    PortraitFlipped = 270   // DMDO_270 / DISPLAYCONFIG_ROTATION_ROTATE270
};

struct DisplayMode {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t refresh_hz = 0;
    std::uint32_t bits_per_pixel = 32;
    bool interlaced = false;

    bool operator==(const DisplayMode& other) const noexcept {
        return width == other.width &&
               height == other.height &&
               refresh_hz == other.refresh_hz &&
               bits_per_pixel == other.bits_per_pixel &&
               interlaced == other.interlaced;
    }
};

struct GpuAdapterInfo {
    std::string name;
    GpuVendor vendor = GpuVendor::Unknown;
    std::uint32_t vendor_id = 0;
    std::uint32_t device_id = 0;
    std::uint64_t dedicated_vram_bytes = 0;
    std::string driver_version;
    std::uint64_t luid = 0; // LowPart | (HighPart << 32)
};

struct MonitorInfo {
    std::uint32_t index = 0;
    std::string device_name;      // e.g. "\\.\DISPLAY1"
    std::string friendly_name;    // e.g. "Samsung S24F350"
    std::string device_id;        // PnP/target device path or monitor ID
    std::string adapter_name;     // Adapter string from EnumDisplayDevices
    GpuAdapterInfo gpu;

    bool is_primary = false;
    bool is_active = false;
    bool is_connected = true;

    std::int32_t pos_x = 0;
    std::int32_t pos_y = 0;

    std::uint32_t current_width = 0;
    std::uint32_t current_height = 0;
    std::uint32_t current_refresh_hz = 0;
    std::uint32_t current_bpp = 32;

    std::uint32_t native_width = 0;
    std::uint32_t native_height = 0;
    std::uint32_t native_refresh_hz = 0;

    std::uint32_t signal_width = 0;
    std::uint32_t signal_height = 0;

    Orientation orientation = Orientation::Landscape;
    ScalingMode scaling = ScalingMode::Unknown;
    bool scaling_query_supported = false;

    std::vector<DisplayMode> supported_modes;
};

struct GroupedResolution {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t max_refresh_hz = 0;
    std::vector<std::uint32_t> refresh_hz_list; // unique, ascending
};

struct OperationResult {
    bool success = false;
    bool unsupported = false;
    bool verified = false;
    ExitCode exit_code = ExitCode::Success;
    std::string message;
    std::string details;
    std::vector<std::string> guidance;
};

struct ProfileMonitorEntry {
    std::string device_name;
    std::string friendly_name;
    std::string device_id;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t refresh_hz = 0;
    ScalingMode scaling = ScalingMode::Unknown;
    Orientation orientation = Orientation::Landscape;
    bool is_primary = false;
    std::int32_t pos_x = 0;
    std::int32_t pos_y = 0;
};

struct DisplayProfile {
    int schema_version = 1;
    std::string name;
    std::string description;
    std::string created_at;
    std::string updated_at;
    std::vector<ProfileMonitorEntry> monitors;
};

struct BackupSnapshot {
    int schema_version = 1;
    std::string id;
    std::string created_at;
    std::string note;
    std::vector<ProfileMonitorEntry> monitors;
};

struct AppConfig {
    int schema_version = 1;
    std::string selected_monitor_id; // device_name or device_id
    int confirm_timeout_sec = 15;
    bool auto_backup = true;
    std::uint64_t log_max_bytes = 1048576; // 1 MiB
    int log_max_files = 5;
};

// Utility formatting & parsing helpers
std::string to_string(GpuVendor vendor);
std::string to_string(ScalingMode mode);
std::string to_string(Orientation orientation);
std::optional<ScalingMode> parse_scaling_mode(const std::string& text);
std::optional<Orientation> parse_orientation(int degrees);

std::string format_aspect_ratio(std::uint32_t width, std::uint32_t height);
std::vector<GroupedResolution> group_resolutions(const MonitorInfo& monitor,
                                                 const std::string& aspect_filter = "");
bool parse_resolution_string(const std::string& input,
                             std::uint32_t& out_width,
                             std::uint32_t& out_height,
                             std::optional<std::uint32_t>& out_refresh_hz,
                             std::string& out_error);
bool validate_refresh_rate(std::uint32_t hz, std::string& out_error);
std::string current_iso8601_utc();

} // namespace stretchctl
