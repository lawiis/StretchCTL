#pragma once

#include "stretchctl/types.hpp"

#include <string>
#include <vector>

namespace stretchctl {

class ScalingAdvisor {
public:
    static std::vector<std::string> vendor_scaling_instructions(GpuVendor vendor, ScalingMode desired = ScalingMode::Full);
    static std::vector<std::string> custom_resolution_instructions(GpuVendor vendor,
                                                                   std::uint32_t width,
                                                                   std::uint32_t height);
    static std::string explain_scaling_limitation(const MonitorInfo& monitor,
                                                  ScalingMode requested,
                                                  ScalingMode actual,
                                                  long win32_status);
};

} // namespace stretchctl
