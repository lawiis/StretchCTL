#pragma once

#include "stretchctl/types.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace stretchctl {

class IDisplayBackend {
public:
    virtual ~IDisplayBackend() = default;

    virtual bool enumerate_monitors(std::vector<MonitorInfo>& out_monitors, std::string& out_error) = 0;

    virtual OperationResult validate_mode(const MonitorInfo& monitor,
                                          std::uint32_t width,
                                          std::uint32_t height,
                                          std::optional<std::uint32_t> refresh_hz) = 0;

    virtual OperationResult apply_mode(const MonitorInfo& monitor,
                                       std::uint32_t width,
                                       std::uint32_t height,
                                       std::optional<std::uint32_t> refresh_hz,
                                       std::optional<ScalingMode> scaling) = 0;

    virtual OperationResult set_scaling(const MonitorInfo& monitor, ScalingMode scaling) = 0;

    virtual OperationResult restore_snapshot(const std::vector<ProfileMonitorEntry>& entries) = 0;
};

std::optional<MonitorInfo> resolve_monitor_selector(const std::vector<MonitorInfo>& monitors,
                                                    const std::string& selector,
                                                    std::string& out_error);

std::unique_ptr<IDisplayBackend> create_win32_display_backend();

} // namespace stretchctl
