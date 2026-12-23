#pragma once

#include "stretchctl/display_backend.hpp"
#include "stretchctl/scaling_advisor.hpp"

#include <algorithm>
#include <cctype>

namespace stretchctl::test {

class MockDisplayBackend final : public IDisplayBackend {
public:
    std::vector<MonitorInfo> monitors;
    bool fail_enumerate = false;
    bool reject_scaling = false;
    bool driver_ignores_scaling = false;
    int apply_calls = 0;
    int restore_calls = 0;
    int scaling_calls = 0;

    static MockDisplayBackend create_default_single_nvidia() {
        MockDisplayBackend mock;
        MonitorInfo m;
        m.index = 0;
        m.device_name = "\\\\.\\DISPLAY1";
        m.friendly_name = "Test 1080p Monitor";
        m.device_id = "DISPLAY\\TEST001\\0001";
        m.adapter_name = "NVIDIA GeForce GTX 1060 6GB";
        m.gpu.name = "NVIDIA GeForce GTX 1060 6GB";
        m.gpu.vendor = GpuVendor::Nvidia;
        m.gpu.vendor_id = 0x10DE;
        m.gpu.dedicated_vram_bytes = 6ULL * 1024 * 1024 * 1024;
        m.is_primary = true;
        m.is_active = true;
        m.is_connected = true;
        m.current_width = 1920;
        m.current_height = 1080;
        m.current_refresh_hz = 60;
        m.native_width = 1920;
        m.native_height = 1080;
        m.native_refresh_hz = 60;
        m.scaling = ScalingMode::Preferred;
        m.scaling_query_supported = true;
        m.supported_modes = {
            {1920, 1080, 60, 32, false},
            {1440, 1080, 60, 32, false},
            {1280, 960, 60, 32, false},
            {1280, 960, 75, 32, false},
            {1024, 768, 60, 32, false},
            {1024, 768, 75, 32, false}
        };
        mock.monitors.push_back(std::move(m));
        return mock;
    }

    bool enumerate_monitors(std::vector<MonitorInfo>& out_monitors, std::string& out_error) override {
        if (fail_enumerate) {
            out_error = "Mock enumeration failure";
            return false;
        }
        out_monitors = monitors;
        return true;
    }

    OperationResult validate_mode(const MonitorInfo& monitor,
                                  std::uint32_t width,
                                  std::uint32_t height,
                                  std::optional<std::uint32_t> refresh_hz) override {
        OperationResult res;
        for (const auto& mode : monitor.supported_modes) {
            if (mode.width == width && mode.height == height &&
                (!refresh_hz.has_value() || mode.refresh_hz == *refresh_hz)) {
                res.success = true;
                res.verified = true;
                res.exit_code = ExitCode::Success;
                res.message = "Validated mock mode";
                return res;
            }
        }
        res.success = false;
        res.unsupported = true;
        res.exit_code = ExitCode::UnsupportedOperation;
        res.message = "Unsupported resolution/refresh in mock driver";
        res.guidance = ScalingAdvisor::custom_resolution_instructions(monitor.gpu.vendor, width, height);
        return res;
    }

    OperationResult apply_mode(const MonitorInfo& monitor,
                               std::uint32_t width,
                               std::uint32_t height,
                               std::optional<std::uint32_t> refresh_hz,
                               std::optional<ScalingMode> scaling) override {
        auto val = validate_mode(monitor, width, height, refresh_hz);
        if (!val.success) return val;

        ++apply_calls;
        for (auto& m : monitors) {
            if (m.device_name == monitor.device_name) {
                m.current_width = width;
                m.current_height = height;
                if (refresh_hz.has_value()) {
                    m.current_refresh_hz = *refresh_hz;
                }
                if (scaling.has_value() && !reject_scaling && !driver_ignores_scaling) {
                    m.scaling = *scaling;
                }
            }
        }
        OperationResult ok;
        ok.success = true;
        ok.verified = true;
        ok.exit_code = ExitCode::Success;
        ok.message = "Applied mock resolution";
        return ok;
    }

    OperationResult set_scaling(const MonitorInfo& monitor, ScalingMode scaling) override {
        ++scaling_calls;
        OperationResult res;
        if (reject_scaling) {
            res.success = false;
            res.unsupported = true;
            res.exit_code = ExitCode::UnsupportedOperation;
            res.message = ScalingAdvisor::explain_scaling_limitation(monitor, scaling, monitor.scaling, 50);
            res.guidance = ScalingAdvisor::vendor_scaling_instructions(monitor.gpu.vendor, scaling);
            return res;
        }
        if (driver_ignores_scaling) {
            res.success = false;
            res.unsupported = true;
            res.verified = true;
            res.exit_code = ExitCode::UnsupportedOperation;
            res.message = ScalingAdvisor::explain_scaling_limitation(monitor, scaling, monitor.scaling, 0);
            res.guidance = ScalingAdvisor::vendor_scaling_instructions(monitor.gpu.vendor, scaling);
            return res;
        }
        for (auto& m : monitors) {
            if (m.device_name == monitor.device_name) {
                m.scaling = scaling;
            }
        }
        res.success = true;
        res.verified = true;
        res.exit_code = ExitCode::Success;
        res.message = "Mock scaling applied";
        return res;
    }

    OperationResult restore_snapshot(const std::vector<ProfileMonitorEntry>& entries) override {
        ++restore_calls;
        int restored = 0;
        for (const auto& e : entries) {
            for (auto& m : monitors) {
                if (m.device_name == e.device_name) {
                    m.current_width = e.width;
                    m.current_height = e.height;
                    m.current_refresh_hz = e.refresh_hz;
                    m.orientation = e.orientation;
                    m.pos_x = e.pos_x;
                    m.pos_y = e.pos_y;
                    m.is_primary = e.is_primary;
                    if (e.scaling != ScalingMode::Unknown) {
                        m.scaling = e.scaling;
                    }
                    ++restored;
                }
            }
        }
        OperationResult res;
        res.success = restored > 0;
        res.verified = restored > 0;
        res.exit_code = restored > 0 ? ExitCode::Success : ExitCode::NotFound;
        res.message = restored > 0 ? "Mock snapshot restored" : "No matching monitors";
        return res;
    }
};

} // namespace stretchctl::test
