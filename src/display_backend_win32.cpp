#include "stretchctl/display_backend.hpp"
#include "stretchctl/scaling_advisor.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dxgi.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <sstream>
#include <tuple>

namespace stretchctl {

namespace {

std::string wide_to_utf8(const wchar_t* wstr) {
    if (!wstr || *wstr == L'\0') return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, nullptr, 0, nullptr, nullptr);
    if (needed <= 1) return {};
    std::string out(static_cast<std::size_t>(needed - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr, -1, out.data(), needed, nullptr, nullptr);
    return out;
}

std::wstring utf8_to_wide(const std::string& str) {
    if (str.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<std::size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), out.data(), needed);
    return out;
}

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

GpuVendor vendor_from_id(UINT vendor_id, const std::string& name) {
    switch (vendor_id) {
        case 0x10DE: return GpuVendor::Nvidia;
        case 0x1002:
        case 0x1022: return GpuVendor::Amd;
        case 0x8086: return GpuVendor::Intel;
        case 0x1414: return GpuVendor::MicrosoftBasic;
        default: break;
    }
    std::string lower = to_lower(name);
    if (lower.find("nvidia") != std::string::npos || lower.find("geforce") != std::string::npos ||
        lower.find("quadro") != std::string::npos || lower.find("rtx") != std::string::npos) {
        return GpuVendor::Nvidia;
    }
    if (lower.find("amd") != std::string::npos || lower.find("radeon") != std::string::npos ||
        lower.find("ati") != std::string::npos) {
        return GpuVendor::Amd;
    }
    if (lower.find("intel") != std::string::npos) {
        return GpuVendor::Intel;
    }
    if (lower.find("microsoft") != std::string::npos) {
        return GpuVendor::MicrosoftBasic;
    }
    return GpuVendor::Unknown;
}

ScalingMode from_win32_scaling(DISPLAYCONFIG_SCALING s) {
    switch (s) {
        case DISPLAYCONFIG_SCALING_IDENTITY: return ScalingMode::Identity;
        case DISPLAYCONFIG_SCALING_CENTERED: return ScalingMode::Center;
        case DISPLAYCONFIG_SCALING_STRETCHED: return ScalingMode::Full;
        case DISPLAYCONFIG_SCALING_ASPECTRATIOCENTEREDMAX: return ScalingMode::Aspect;
        case DISPLAYCONFIG_SCALING_CUSTOM: return ScalingMode::Custom;
        case DISPLAYCONFIG_SCALING_PREFERRED: return ScalingMode::Preferred;
        default: return ScalingMode::Unknown;
    }
}

DISPLAYCONFIG_SCALING to_win32_scaling(ScalingMode mode) {
    switch (mode) {
        case ScalingMode::Identity: return DISPLAYCONFIG_SCALING_IDENTITY;
        case ScalingMode::Center: return DISPLAYCONFIG_SCALING_CENTERED;
        case ScalingMode::Full: return DISPLAYCONFIG_SCALING_STRETCHED;
        case ScalingMode::Aspect: return DISPLAYCONFIG_SCALING_ASPECTRATIOCENTEREDMAX;
        case ScalingMode::Preferred: return DISPLAYCONFIG_SCALING_PREFERRED;
        case ScalingMode::Custom: return DISPLAYCONFIG_SCALING_CUSTOM;
        default: return DISPLAYCONFIG_SCALING_PREFERRED;
    }
}

Orientation from_win32_orientation(DWORD dm_orientation) {
    switch (dm_orientation) {
        case DMDO_90: return Orientation::Portrait;
        case DMDO_180: return Orientation::LandscapeFlipped;
        case DMDO_270: return Orientation::PortraitFlipped;
        default: return Orientation::Landscape;
    }
}

DWORD to_win32_orientation(Orientation o) {
    switch (o) {
        case Orientation::Portrait: return DMDO_90;
        case Orientation::LandscapeFlipped: return DMDO_180;
        case Orientation::PortraitFlipped: return DMDO_270;
        default: return DMDO_DEFAULT;
    }
}

std::string current_desktop_name() {
    HDESK hdesk = GetThreadDesktop(GetCurrentThreadId());
    if (!hdesk) return {};
    wchar_t buf[256]{};
    DWORD needed = 0;
    if (GetUserObjectInformationW(hdesk, UOI_NAME, buf, sizeof(buf), &needed)) {
        return wide_to_utf8(buf);
    }
    return {};
}

bool find_exact_devmode(const std::wstring& device_name,
                        std::uint32_t width,
                        std::uint32_t height,
                        std::uint32_t refresh_hz,
                        std::uint32_t bpp,
                        DEVMODEW& out_dm) {
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    for (DWORD i = 0; EnumDisplaySettingsExW(device_name.c_str(), i, &dm, 0); ++i) {
        if (dm.dmPelsWidth == width && dm.dmPelsHeight == height &&
            (refresh_hz == 0 || dm.dmDisplayFrequency == refresh_hz) &&
            (bpp == 0 || dm.dmBitsPerPel == bpp)) {
            out_dm = dm;
            return true;
        }
        ZeroMemory(&dm, sizeof(dm));
        dm.dmSize = sizeof(dm);
    }
    return false;
}

std::string disp_change_message(LONG code) {
    switch (code) {
        case DISP_CHANGE_SUCCESSFUL: return "Success";
        case DISP_CHANGE_RESTART: return "System restart required to apply mode";
        case DISP_CHANGE_FAILED: return "Display driver failed the specified graphics mode (DISP_CHANGE_FAILED)";
        case DISP_CHANGE_BADMODE: return "Graphics mode is not supported by the display driver (DISP_CHANGE_BADMODE)";
        case DISP_CHANGE_NOTUPDATED: return "Unable to write display settings to registry (DISP_CHANGE_NOTUPDATED)";
        case DISP_CHANGE_BADFLAGS: return "Invalid flags passed to ChangeDisplaySettingsEx (DISP_CHANGE_BADFLAGS)";
        case DISP_CHANGE_BADPARAM: return "Invalid parameter passed to ChangeDisplaySettingsEx (DISP_CHANGE_BADPARAM)";
        case DISP_CHANGE_BADDUALVIEW: return "Settings cannot be changed due to DualView configuration (DISP_CHANGE_BADDUALVIEW)";
        default: return "Win32 ChangeDisplaySettingsEx error code " + std::to_string(code);
    }
}

struct CcdPathData {
    std::string gdi_device_name;
    std::string friendly_name;
    std::string device_path;
    std::uint32_t native_width = 0;
    std::uint32_t native_height = 0;
    std::uint32_t native_refresh_hz = 0;
    std::uint32_t signal_width = 0;
    std::uint32_t signal_height = 0;
    std::uint32_t source_width = 0;
    std::uint32_t source_height = 0;
    std::int32_t pos_x = 0;
    std::int32_t pos_y = 0;
    ScalingMode scaling = ScalingMode::Unknown;
    bool scaling_supported = false;
    std::uint64_t adapter_luid = 0;
};

std::map<std::string, GpuAdapterInfo> query_dxgi_adapters() {
    std::map<std::string, GpuAdapterInfo> result;
    IDXGIFactory1* factory = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory))) || !factory) {
        return result;
    }

    for (UINT a = 0;; ++a) {
        IDXGIAdapter1* adapter = nullptr;
        if (factory->EnumAdapters1(a, &adapter) == DXGI_ERROR_NOT_FOUND) break;
        if (!adapter) continue;

        DXGI_ADAPTER_DESC1 desc{};
        if (SUCCEEDED(adapter->GetDesc1(&desc))) {
            GpuAdapterInfo gpu;
            gpu.name = wide_to_utf8(desc.Description);
            gpu.vendor_id = desc.VendorId;
            gpu.device_id = desc.DeviceId;
            gpu.vendor = vendor_from_id(desc.VendorId, gpu.name);
            gpu.dedicated_vram_bytes = static_cast<std::uint64_t>(desc.DedicatedVideoMemory);
            gpu.luid = static_cast<std::uint64_t>(desc.AdapterLuid.LowPart) |
                       (static_cast<std::uint64_t>(static_cast<std::uint32_t>(desc.AdapterLuid.HighPart)) << 32);

            for (UINT o = 0;; ++o) {
                IDXGIOutput* output = nullptr;
                if (adapter->EnumOutputs(o, &output) == DXGI_ERROR_NOT_FOUND) break;
                if (!output) continue;
                DXGI_OUTPUT_DESC odesc{};
                if (SUCCEEDED(output->GetDesc(&odesc))) {
                    std::string dev = wide_to_utf8(odesc.DeviceName);
                    if (!dev.empty()) {
                        result[to_lower(dev)] = gpu;
                    }
                }
                output->Release();
            }
        }
        adapter->Release();
    }
    factory->Release();
    return result;
}

bool query_ccd_active_paths(std::vector<DISPLAYCONFIG_PATH_INFO>& out_paths,
                            std::vector<DISPLAYCONFIG_MODE_INFO>& out_modes,
                            std::map<std::string, CcdPathData>& out_by_device) {
    out_paths.clear();
    out_modes.clear();
    out_by_device.clear();

    UINT32 num_paths = 0;
    UINT32 num_modes = 0;
    LONG status = ERROR_SUCCESS;

    for (int attempt = 0; attempt < 4; ++attempt) {
        status = GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &num_paths, &num_modes);
        if (status != ERROR_SUCCESS) return false;

        out_paths.resize(num_paths);
        out_modes.resize(num_modes);
        status = QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &num_paths, out_paths.data(), &num_modes, out_modes.data(), nullptr);
        if (status == ERROR_SUCCESS) {
            out_paths.resize(num_paths);
            out_modes.resize(num_modes);
            break;
        }
        if (status != ERROR_INSUFFICIENT_BUFFER) return false;
    }
    if (status != ERROR_SUCCESS) return false;

    for (const auto& path : out_paths) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME src_name{};
        src_name.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
        src_name.header.size = sizeof(src_name);
        src_name.header.adapterId = path.sourceInfo.adapterId;
        src_name.header.id = path.sourceInfo.id;
        if (DisplayConfigGetDeviceInfo(&src_name.header) != ERROR_SUCCESS) {
            continue;
        }

        CcdPathData data;
        data.gdi_device_name = wide_to_utf8(src_name.viewGdiDeviceName);
        data.scaling = from_win32_scaling(path.targetInfo.scaling);
        data.scaling_supported = true;
        data.adapter_luid = static_cast<std::uint64_t>(path.sourceInfo.adapterId.LowPart) |
                            (static_cast<std::uint64_t>(static_cast<std::uint32_t>(path.sourceInfo.adapterId.HighPart)) << 32);

        DISPLAYCONFIG_TARGET_DEVICE_NAME tgt_name{};
        tgt_name.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
        tgt_name.header.size = sizeof(tgt_name);
        tgt_name.header.adapterId = path.targetInfo.adapterId;
        tgt_name.header.id = path.targetInfo.id;
        if (DisplayConfigGetDeviceInfo(&tgt_name.header) == ERROR_SUCCESS) {
            data.friendly_name = wide_to_utf8(tgt_name.monitorFriendlyDeviceName);
            data.device_path = wide_to_utf8(tgt_name.monitorDevicePath);
        }

        DISPLAYCONFIG_TARGET_PREFERRED_MODE pref_mode{};
        pref_mode.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_PREFERRED_MODE;
        pref_mode.header.size = sizeof(pref_mode);
        pref_mode.header.adapterId = path.targetInfo.adapterId;
        pref_mode.header.id = path.targetInfo.id;
        if (DisplayConfigGetDeviceInfo(&pref_mode.header) == ERROR_SUCCESS) {
            data.native_width = pref_mode.width;
            data.native_height = pref_mode.height;
            const auto& vsync = pref_mode.targetMode.targetVideoSignalInfo.vSyncFreq;
            if (vsync.Denominator > 0) {
                data.native_refresh_hz = static_cast<std::uint32_t>(
                    std::lround(static_cast<double>(vsync.Numerator) / static_cast<double>(vsync.Denominator)));
            }
        }

        if (path.sourceInfo.modeInfoIdx < out_modes.size() &&
            out_modes[path.sourceInfo.modeInfoIdx].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE) {
            const auto& sm = out_modes[path.sourceInfo.modeInfoIdx].sourceMode;
            data.source_width = sm.width;
            data.source_height = sm.height;
            data.pos_x = sm.position.x;
            data.pos_y = sm.position.y;
        }

        if (path.targetInfo.modeInfoIdx < out_modes.size() &&
            out_modes[path.targetInfo.modeInfoIdx].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_TARGET) {
            const auto& tm = out_modes[path.targetInfo.modeInfoIdx].targetMode.targetVideoSignalInfo;
            data.signal_width = tm.activeSize.cx;
            data.signal_height = tm.activeSize.cy;
        }

        if (!data.gdi_device_name.empty()) {
            out_by_device[to_lower(data.gdi_device_name)] = std::move(data);
        }
    }

    return true;
}

std::vector<DisplayMode> enumerate_modes_for_device(const std::wstring& device_name) {
    std::vector<DisplayMode> modes;
    std::set<std::tuple<std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, bool>> seen;

    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    for (DWORD i = 0; EnumDisplaySettingsExW(device_name.c_str(), i, &dm, 0); ++i) {
        if (dm.dmPelsWidth == 0 || dm.dmPelsHeight == 0) continue;
        // Filter out non-32bpp legacy modes if 32bpp exists later, or keep bpp >= 16
        if (dm.dmBitsPerPel < 16) continue;
        bool interlaced = (dm.dmDisplayFlags & DM_INTERLACED) != 0;
        auto key = std::make_tuple(dm.dmPelsWidth, dm.dmPelsHeight, dm.dmDisplayFrequency, dm.dmBitsPerPel, interlaced);
        if (seen.insert(key).second) {
            DisplayMode m;
            m.width = dm.dmPelsWidth;
            m.height = dm.dmPelsHeight;
            m.refresh_hz = dm.dmDisplayFrequency;
            m.bits_per_pixel = dm.dmBitsPerPel;
            m.interlaced = interlaced;
            modes.push_back(m);
        }
        ZeroMemory(&dm, sizeof(dm));
        dm.dmSize = sizeof(dm);
    }

    std::sort(modes.begin(), modes.end(), [](const DisplayMode& a, const DisplayMode& b) {
        std::uint64_t pa = static_cast<std::uint64_t>(a.width) * a.height;
        std::uint64_t pb = static_cast<std::uint64_t>(b.width) * b.height;
        if (pa != pb) return pa > pb;
        if (a.width != b.width) return a.width > b.width;
        if (a.refresh_hz != b.refresh_hz) return a.refresh_hz > b.refresh_hz;
        return a.bits_per_pixel > b.bits_per_pixel;
    });

    return modes;
}

class Win32DisplayBackend final : public IDisplayBackend {
public:
    bool enumerate_monitors(std::vector<MonitorInfo>& out_monitors, std::string& out_error) override {
        out_monitors.clear();
        const auto dxgi_map = query_dxgi_adapters();

        std::vector<DISPLAYCONFIG_PATH_INFO> ccd_paths;
        std::vector<DISPLAYCONFIG_MODE_INFO> ccd_modes;
        std::map<std::string, CcdPathData> ccd_map;
        query_ccd_active_paths(ccd_paths, ccd_modes, ccd_map);

        DISPLAY_DEVICEW adapter{};
        adapter.cb = sizeof(adapter);

        std::uint32_t idx = 0;
        for (DWORD dev_idx = 0; EnumDisplayDevicesW(nullptr, dev_idx, &adapter, 0); ++dev_idx) {
            if ((adapter.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) == 0) {
                ZeroMemory(&adapter, sizeof(adapter));
                adapter.cb = sizeof(adapter);
                continue;
            }

            MonitorInfo info;
            info.index = idx++;
            info.device_name = wide_to_utf8(adapter.DeviceName);
            info.adapter_name = wide_to_utf8(adapter.DeviceString);
            info.is_primary = (adapter.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) != 0;
            info.is_active = true;
            info.is_connected = true;

            // Query monitor device attached to this adapter
            DISPLAY_DEVICEW mon{};
            mon.cb = sizeof(mon);
            if (EnumDisplayDevicesW(adapter.DeviceName, 0, &mon, EDD_GET_DEVICE_INTERFACE_NAME)) {
                info.device_id = wide_to_utf8(mon.DeviceID);
                std::string mon_str = wide_to_utf8(mon.DeviceString);
                if (!mon_str.empty() && mon_str != "Generic PnP Monitor") {
                    info.friendly_name = mon_str;
                }
            }

            // Enrich with DXGI GPU adapter info
            std::string dev_key = to_lower(info.device_name);
            if (auto it = dxgi_map.find(dev_key); it != dxgi_map.end()) {
                info.gpu = it->second;
            } else {
                info.gpu.name = info.adapter_name;
                info.gpu.vendor = vendor_from_id(0, info.adapter_name);
            }

            // Enrich with CCD data
            if (auto it = ccd_map.find(dev_key); it != ccd_map.end()) {
                if (!it->second.friendly_name.empty()) {
                    info.friendly_name = it->second.friendly_name;
                }
                if (info.device_id.empty()) {
                    info.device_id = it->second.device_path;
                }
                info.native_width = it->second.native_width;
                info.native_height = it->second.native_height;
                info.native_refresh_hz = it->second.native_refresh_hz;
                info.signal_width = it->second.signal_width;
                info.signal_height = it->second.signal_height;
                info.scaling = it->second.scaling;
                info.scaling_query_supported = it->second.scaling_supported;
                info.pos_x = it->second.pos_x;
                info.pos_y = it->second.pos_y;
            }

            if (info.friendly_name.empty()) {
                info.friendly_name = info.is_primary ? "Primary Display" : info.device_name;
            }

            // Query current DEVMODE
            DEVMODEW cur_dm{};
            cur_dm.dmSize = sizeof(cur_dm);
            if (EnumDisplaySettingsExW(adapter.DeviceName, ENUM_CURRENT_SETTINGS, &cur_dm, 0)) {
                info.current_width = cur_dm.dmPelsWidth;
                info.current_height = cur_dm.dmPelsHeight;
                info.current_refresh_hz = cur_dm.dmDisplayFrequency;
                info.current_bpp = cur_dm.dmBitsPerPel;
                info.pos_x = cur_dm.dmPosition.x;
                info.pos_y = cur_dm.dmPosition.y;
                info.orientation = from_win32_orientation(cur_dm.dmDisplayOrientation);
            }

            info.supported_modes = enumerate_modes_for_device(adapter.DeviceName);

            // Fallback native resolution if CCD preferred mode wasn't available
            if (info.native_width == 0 || info.native_height == 0) {
                if (!info.supported_modes.empty()) {
                    info.native_width = info.supported_modes.front().width;
                    info.native_height = info.supported_modes.front().height;
                    info.native_refresh_hz = info.supported_modes.front().refresh_hz;
                } else {
                    info.native_width = info.current_width;
                    info.native_height = info.current_height;
                    info.native_refresh_hz = info.current_refresh_hz;
                }
            }

            out_monitors.push_back(std::move(info));

            ZeroMemory(&adapter, sizeof(adapter));
            adapter.cb = sizeof(adapter);
        }

        if (out_monitors.empty()) {
            out_error = "No active desktop monitors detected via Windows Display APIs.";
            return false;
        }
        return true;
    }

    std::optional<std::uint32_t> pick_refresh_rate(const MonitorInfo& monitor,
                                                   std::uint32_t width,
                                                   std::uint32_t height,
                                                   std::optional<std::uint32_t> requested_hz) const {
        if (requested_hz.has_value()) {
            for (const auto& m : monitor.supported_modes) {
                if (m.width == width && m.height == height && m.refresh_hz == *requested_hz) {
                    return *requested_hz;
                }
            }
            return std::nullopt;
        }

        // Prefer current refresh rate if supported at target resolution
        for (const auto& m : monitor.supported_modes) {
            if (m.width == width && m.height == height && m.refresh_hz == monitor.current_refresh_hz) {
                return m.refresh_hz;
            }
        }
        // Prefer native refresh rate next
        for (const auto& m : monitor.supported_modes) {
            if (m.width == width && m.height == height && m.refresh_hz == monitor.native_refresh_hz) {
                return m.refresh_hz;
            }
        }
        // Otherwise pick highest available refresh rate for that resolution
        for (const auto& m : monitor.supported_modes) {
            if (m.width == width && m.height == height) {
                return m.refresh_hz;
            }
        }
        return std::nullopt;
    }

    OperationResult validate_mode(const MonitorInfo& monitor,
                                  std::uint32_t width,
                                  std::uint32_t height,
                                  std::optional<std::uint32_t> refresh_hz) override {
        OperationResult res;
        if (!monitor.is_active || !monitor.is_connected) {
            res.exit_code = ExitCode::NotFound;
            res.message = "Monitor '" + monitor.device_name + "' is not active or connected.";
            return res;
        }

        auto matched_hz = pick_refresh_rate(monitor, width, height, refresh_hz);
        if (!matched_hz.has_value()) {
            res.exit_code = ExitCode::UnsupportedOperation;
            res.unsupported = true;
            if (refresh_hz.has_value()) {
                res.message = "Mode " + std::to_string(width) + "x" + std::to_string(height) +
                              "@" + std::to_string(*refresh_hz) + "Hz is not exposed by the display driver for " +
                              monitor.device_name + ".";
            } else {
                res.message = "Resolution " + std::to_string(width) + "x" + std::to_string(height) +
                              " is not exposed by the display driver for " + monitor.device_name + ".";
            }
            res.details = "StretchCTL validates modes against EnumDisplaySettingsEx and will not force unsupported modes.";
            res.guidance = ScalingAdvisor::custom_resolution_instructions(monitor.gpu.vendor, width, height);
            return res;
        }

        std::wstring wdev = utf8_to_wide(monitor.device_name);
        DEVMODEW dm{};
        std::uint32_t target_bpp = monitor.current_bpp > 0 ? monitor.current_bpp : 32;
        if (!find_exact_devmode(wdev, width, height, *matched_hz, target_bpp, dm)) {
            dm.dmSize = sizeof(dm);
            dm.dmPelsWidth = width;
            dm.dmPelsHeight = height;
            dm.dmDisplayFrequency = *matched_hz;
            dm.dmBitsPerPel = target_bpp;
            dm.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY | DM_BITSPERPEL;
        }

        LONG test_rc = ChangeDisplaySettingsExW(wdev.c_str(), &dm, nullptr, CDS_TEST, nullptr);
        if (test_rc != DISP_CHANGE_SUCCESSFUL) {
            std::string desk = current_desktop_name();
            if (test_rc == DISP_CHANGE_FAILED && !desk.empty() && to_lower(desk) != "default") {
                res.exit_code = ExitCode::GeneralError;
                res.unsupported = false;
                res.message = "Windows blocked display mode test (" + disp_change_message(test_rc) +
                              ") because the process is running on non-active desktop '" + desk + "'.";
                res.details = "Run StretchCTL from an active interactive Windows desktop session (WinSta0\\Default).";
                return res;
            }
            res.exit_code = ExitCode::UnsupportedOperation;
            res.unsupported = true;
            res.message = "Driver compatibility test (CDS_TEST) failed for " +
                          std::to_string(width) + "x" + std::to_string(height) +
                          "@" + std::to_string(*matched_hz) + "Hz: " + disp_change_message(test_rc);
            res.guidance = ScalingAdvisor::custom_resolution_instructions(monitor.gpu.vendor, width, height);
            return res;
        }

        res.success = true;
        res.verified = true;
        res.exit_code = ExitCode::Success;
        res.message = "Mode " + std::to_string(width) + "x" + std::to_string(height) +
                      "@" + std::to_string(*matched_hz) + "Hz validated.";
        return res;
    }

    OperationResult apply_mode(const MonitorInfo& monitor,
                               std::uint32_t width,
                               std::uint32_t height,
                               std::optional<std::uint32_t> refresh_hz,
                               std::optional<ScalingMode> scaling) override {
        OperationResult val = validate_mode(monitor, width, height, refresh_hz);
        if (!val.success) {
            return val;
        }

        auto matched_hz = pick_refresh_rate(monitor, width, height, refresh_hz);
        std::wstring wdev = utf8_to_wide(monitor.device_name);
        std::uint32_t target_bpp = monitor.current_bpp > 0 ? monitor.current_bpp : 32;
        DEVMODEW dm{};
        if (!find_exact_devmode(wdev, width, height, *matched_hz, target_bpp, dm)) {
            dm.dmSize = sizeof(dm);
            dm.dmPelsWidth = width;
            dm.dmPelsHeight = height;
            dm.dmDisplayFrequency = *matched_hz;
            dm.dmBitsPerPel = target_bpp;
            dm.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY | DM_BITSPERPEL;
        }

        if (scaling.has_value()) {
            if (*scaling == ScalingMode::Full) {
                dm.dmDisplayFixedOutput = DMDFO_STRETCH;
                dm.dmFields |= DM_DISPLAYFIXEDOUTPUT;
            } else if (*scaling == ScalingMode::Center) {
                dm.dmDisplayFixedOutput = DMDFO_CENTER;
                dm.dmFields |= DM_DISPLAYFIXEDOUTPUT;
            }
        }

        LONG rc = ChangeDisplaySettingsExW(wdev.c_str(), &dm, nullptr, CDS_UPDATEREGISTRY | CDS_GLOBAL, nullptr);
        if (rc != DISP_CHANGE_SUCCESSFUL) {
            OperationResult err;
            err.success = false;
            err.exit_code = ExitCode::GeneralError;
            err.message = "Failed to apply resolution " + std::to_string(width) + "x" + std::to_string(height) +
                          "@" + std::to_string(*matched_hz) + "Hz: " + disp_change_message(rc);
            return err;
        }

        // Verify actual mode
        DEVMODEW verify_dm{};
        verify_dm.dmSize = sizeof(verify_dm);
        if (!EnumDisplaySettingsExW(wdev.c_str(), ENUM_CURRENT_SETTINGS, &verify_dm, 0) ||
            verify_dm.dmPelsWidth != width || verify_dm.dmPelsHeight != height) {
            OperationResult err;
            err.success = false;
            err.exit_code = ExitCode::GeneralError;
            err.message = "ChangeDisplaySettingsEx returned success, but verification shows active mode is " +
                          std::to_string(verify_dm.dmPelsWidth) + "x" + std::to_string(verify_dm.dmPelsHeight) + ".";
            return err;
        }

        OperationResult ok;
        ok.success = true;
        ok.verified = true;
        ok.exit_code = ExitCode::Success;
        ok.message = "Applied " + std::to_string(verify_dm.dmPelsWidth) + "x" +
                     std::to_string(verify_dm.dmPelsHeight) + "@" +
                     std::to_string(verify_dm.dmDisplayFrequency) + "Hz on " + monitor.device_name + ".";

        if (scaling.has_value()) {
            std::vector<MonitorInfo> refreshed;
            std::string enum_err;
            if (enumerate_monitors(refreshed, enum_err)) {
                for (const auto& m : refreshed) {
                    if (to_lower(m.device_name) == to_lower(monitor.device_name)) {
                        OperationResult sc_res = set_scaling(m, *scaling);
                        if (!sc_res.success) {
                            ok.details = "Resolution applied, but scaling warning: " + sc_res.message;
                            ok.guidance = sc_res.guidance;
                        } else {
                            ok.details = sc_res.message;
                        }
                        break;
                    }
                }
            }
        }
        return ok;
    }

    OperationResult set_scaling(const MonitorInfo& monitor, ScalingMode scaling) override {
        OperationResult res;
        if (scaling == ScalingMode::Unknown) {
            res.exit_code = ExitCode::InvalidUsage;
            res.message = "Invalid scaling mode requested.";
            return res;
        }

        std::vector<DISPLAYCONFIG_PATH_INFO> paths;
        std::vector<DISPLAYCONFIG_MODE_INFO> modes;
        std::map<std::string, CcdPathData> by_dev;
        if (!query_ccd_active_paths(paths, modes, by_dev)) {
            res.exit_code = ExitCode::GeneralError;
            res.message = "Failed to query active display configuration (QueryDisplayConfig).";
            return res;
        }

        bool found = false;
        for (auto& path : paths) {
            DISPLAYCONFIG_SOURCE_DEVICE_NAME src_name{};
            src_name.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
            src_name.header.size = sizeof(src_name);
            src_name.header.adapterId = path.sourceInfo.adapterId;
            src_name.header.id = path.sourceInfo.id;
            if (DisplayConfigGetDeviceInfo(&src_name.header) == ERROR_SUCCESS) {
                std::string gdi = wide_to_utf8(src_name.viewGdiDeviceName);
                if (to_lower(gdi) == to_lower(monitor.device_name)) {
                    path.targetInfo.scaling = to_win32_scaling(scaling);
                    found = true;
                    break;
                }
            }
        }

        if (!found) {
            res.exit_code = ExitCode::NotFound;
            res.message = "Could not locate active CCD path for monitor '" + monitor.device_name + "'.";
            return res;
        }

        UINT32 validate_flags = SDC_VALIDATE | SDC_USE_SUPPLIED_DISPLAY_CONFIG | SDC_ALLOW_CHANGES;
        LONG val_rc = SetDisplayConfig(static_cast<UINT32>(paths.size()),
                                       paths.data(),
                                       static_cast<UINT32>(modes.size()),
                                       modes.data(),
                                       validate_flags);
        if (val_rc != ERROR_SUCCESS) {
            res.success = false;
            res.unsupported = true;
            res.exit_code = ExitCode::UnsupportedOperation;
            res.message = ScalingAdvisor::explain_scaling_limitation(monitor, scaling, monitor.scaling, val_rc);
            res.guidance = ScalingAdvisor::vendor_scaling_instructions(monitor.gpu.vendor, scaling);
            return res;
        }

        UINT32 apply_flags = SDC_APPLY | SDC_USE_SUPPLIED_DISPLAY_CONFIG | SDC_ALLOW_CHANGES | SDC_SAVE_TO_DATABASE;
        LONG apply_rc = SetDisplayConfig(static_cast<UINT32>(paths.size()),
                                         paths.data(),
                                         static_cast<UINT32>(modes.size()),
                                         modes.data(),
                                         apply_flags);
        if (apply_rc != ERROR_SUCCESS) {
            res.success = false;
            res.unsupported = true;
            res.exit_code = ExitCode::UnsupportedOperation;
            res.message = ScalingAdvisor::explain_scaling_limitation(monitor, scaling, monitor.scaling, apply_rc);
            res.guidance = ScalingAdvisor::vendor_scaling_instructions(monitor.gpu.vendor, scaling);
            return res;
        }

        // Re-query CCD to verify the driver actually retained the requested scaling mode
        std::vector<DISPLAYCONFIG_PATH_INFO> v_paths;
        std::vector<DISPLAYCONFIG_MODE_INFO> v_modes;
        std::map<std::string, CcdPathData> v_by_dev;
        ScalingMode actual = ScalingMode::Unknown;
        if (query_ccd_active_paths(v_paths, v_modes, v_by_dev)) {
            if (auto it = v_by_dev.find(to_lower(monitor.device_name)); it != v_by_dev.end()) {
                actual = it->second.scaling;
            }
        }

        if (actual != scaling) {
            res.success = false;
            res.unsupported = true;
            res.verified = true;
            res.exit_code = ExitCode::UnsupportedOperation;
            res.message = ScalingAdvisor::explain_scaling_limitation(monitor, scaling, actual, 0);
            res.guidance = ScalingAdvisor::vendor_scaling_instructions(monitor.gpu.vendor, scaling);
            return res;
        }

        res.success = true;
        res.verified = true;
        res.exit_code = ExitCode::Success;
        res.message = "Scaling set to '" + to_string(scaling) + "' on " + monitor.device_name + " (verified via CCD).";
        return res;
    }

    OperationResult restore_snapshot(const std::vector<ProfileMonitorEntry>& entries) override {
        OperationResult res;
        if (entries.empty()) {
            res.exit_code = ExitCode::InvalidUsage;
            res.message = "Snapshot contains no monitor entries to restore.";
            return res;
        }

        std::vector<MonitorInfo> current_monitors;
        std::string err;
        if (!enumerate_monitors(current_monitors, err)) {
            res.exit_code = ExitCode::GeneralError;
            res.message = err;
            return res;
        }

        int staged_count = 0;
        std::vector<std::string> warnings;
        std::vector<std::pair<std::string, ScalingMode>> scaling_requests;

        for (const auto& entry : entries) {
            const MonitorInfo* matched = nullptr;
            for (const auto& m : current_monitors) {
                if (!entry.device_name.empty() && to_lower(m.device_name) == to_lower(entry.device_name)) {
                    matched = &m;
                    break;
                }
            }
            if (!matched && !entry.device_id.empty()) {
                for (const auto& m : current_monitors) {
                    if (to_lower(m.device_id) == to_lower(entry.device_id)) {
                        matched = &m;
                        break;
                    }
                }
            }
            if (!matched) {
                warnings.push_back("Monitor '" + entry.device_name + "' is currently disconnected; skipped.");
                continue;
            }

            std::wstring wdev = utf8_to_wide(matched->device_name);
            DEVMODEW dm{};
            if (!find_exact_devmode(wdev, entry.width, entry.height, entry.refresh_hz, matched->current_bpp, dm)) {
                dm.dmSize = sizeof(dm);
                dm.dmPelsWidth = entry.width;
                dm.dmPelsHeight = entry.height;
                dm.dmDisplayFrequency = entry.refresh_hz;
                dm.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
                if (entry.refresh_hz > 0) {
                    dm.dmFields |= DM_DISPLAYFREQUENCY;
                }
            }
            dm.dmDisplayOrientation = to_win32_orientation(entry.orientation);
            dm.dmPosition.x = entry.pos_x;
            dm.dmPosition.y = entry.pos_y;
            dm.dmFields |= DM_POSITION | DM_DISPLAYORIENTATION;

            DWORD flags = CDS_UPDATEREGISTRY | CDS_NORESET;
            if (entry.is_primary) {
                flags |= CDS_SET_PRIMARY;
            }

            LONG stage_rc = ChangeDisplaySettingsExW(wdev.c_str(), &dm, nullptr, flags, nullptr);
            if (stage_rc != DISP_CHANGE_SUCCESSFUL) {
                std::string desk = current_desktop_name();
                if (stage_rc == DISP_CHANGE_FAILED && !desk.empty() && to_lower(desk) != "default") {
                    warnings.push_back("Windows blocked staging " + matched->device_name +
                                       " on non-active desktop '" + desk + "' (run in WinSta0\\Default).");
                } else {
                    warnings.push_back("Failed to stage " + matched->device_name + ": " + disp_change_message(stage_rc));
                }
                continue;
            }
            ++staged_count;

            if (entry.scaling != ScalingMode::Unknown && entry.scaling != ScalingMode::Custom) {
                scaling_requests.emplace_back(matched->device_name, entry.scaling);
            }
        }

        if (staged_count == 0) {
            res.exit_code = ExitCode::NotFound;
            res.message = "No matching connected monitors could be staged for restore.";
            if (!warnings.empty()) {
                std::ostringstream oss;
                for (const auto& w : warnings) oss << w << " ";
                res.details = oss.str();
            }
            return res;
        }

        LONG commit_rc = ChangeDisplaySettingsExW(nullptr, nullptr, nullptr, 0, nullptr);
        if (commit_rc != DISP_CHANGE_SUCCESSFUL) {
            res.exit_code = ExitCode::GeneralError;
            res.message = "Failed to commit restored display settings: " + disp_change_message(commit_rc);
            return res;
        }

        // Apply saved scaling modes where supported
        std::vector<MonitorInfo> post_monitors;
        if (enumerate_monitors(post_monitors, err)) {
            for (const auto& req : scaling_requests) {
                for (const auto& pm : post_monitors) {
                    if (to_lower(pm.device_name) == to_lower(req.first) && pm.scaling != req.second) {
                        OperationResult sc = set_scaling(pm, req.second);
                        if (!sc.success) {
                            warnings.push_back(pm.device_name + " scaling note: " + sc.message);
                        }
                    }
                }
            }
        }

        res.success = true;
        res.verified = true;
        res.exit_code = ExitCode::Success;
        res.message = "Restored display configuration for " + std::to_string(staged_count) + " monitor(s).";
        if (!warnings.empty()) {
            std::ostringstream oss;
            for (std::size_t i = 0; i < warnings.size(); ++i) {
                if (i > 0) oss << "\n";
                oss << warnings[i];
            }
            res.details = oss.str();
        }
        return res;
    }
};

} // namespace

std::optional<MonitorInfo> resolve_monitor_selector(const std::vector<MonitorInfo>& monitors,
                                                    const std::string& selector,
                                                    std::string& out_error) {
    if (monitors.empty()) {
        out_error = "No monitors available.";
        return std::nullopt;
    }

    if (selector.empty()) {
        for (const auto& m : monitors) {
            if (m.is_primary) return m;
        }
        return monitors.front();
    }

    // 1. Numeric index
    bool all_digits = !selector.empty() && std::all_of(selector.begin(), selector.end(), [](unsigned char c) {
        return std::isdigit(c) != 0;
    });
    if (all_digits) {
        try {
            std::size_t idx = std::stoul(selector);
            if (idx < monitors.size()) {
                return monitors[idx];
            }
            out_error = "Monitor index " + selector + " out of range (0.." + std::to_string(monitors.size() - 1) + ").";
            return std::nullopt;
        } catch (...) {
        }
    }

    std::string lower_sel = to_lower(selector);

    // 2. Exact device_name or short "DISPLAY1"
    for (const auto& m : monitors) {
        std::string lower_dev = to_lower(m.device_name);
        if (lower_dev == lower_sel || lower_dev == ("\\\\.\\" + lower_sel)) {
            return m;
        }
        if (!m.device_id.empty() && to_lower(m.device_id) == lower_sel) {
            return m;
        }
    }

    // 3. Friendly name substring match
    std::vector<MonitorInfo> matches;
    for (const auto& m : monitors) {
        if (to_lower(m.friendly_name).find(lower_sel) != std::string::npos) {
            matches.push_back(m);
        }
    }
    if (matches.size() == 1) {
        return matches.front();
    }
    if (matches.size() > 1) {
        out_error = "Monitor selector '" + selector + "' is ambiguous across multiple monitors.";
        return std::nullopt;
    }

    out_error = "Monitor '" + selector + "' not found or disconnected.";
    return std::nullopt;
}

std::unique_ptr<IDisplayBackend> create_win32_display_backend() {
    return std::make_unique<Win32DisplayBackend>();
}

} // namespace stretchctl
