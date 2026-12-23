#include "stretchctl/scaling_advisor.hpp"

namespace stretchctl {

std::vector<std::string> ScalingAdvisor::vendor_scaling_instructions(GpuVendor vendor, ScalingMode desired) {
    std::string mode_label = "Full-screen";
    std::string amd_label = "Full panel";
    std::string intel_label = "Stretched";
    if (desired == ScalingMode::Aspect) {
        mode_label = "Aspect ratio";
        amd_label = "Preserve aspect ratio";
        intel_label = "Maintain Aspect Ratio";
    } else if (desired == ScalingMode::Center) {
        mode_label = "No scaling";
        amd_label = "Center";
        intel_label = "Center";
    }

    switch (vendor) {
        case GpuVendor::Nvidia:
            return {
                "NVIDIA Control Panel (required when driver overrides Windows CCD scaling):",
                "  1. Right-click Desktop -> NVIDIA Control Panel.",
                "  2. Go to Display -> Adjust desktop size and position.",
                "  3. Select your target display.",
                "  4. Under Scaling, select '" + mode_label + "'.",
                "  5. Set 'Perform scaling on' to 'GPU' (or 'Display' if GPU option is unavailable).",
                "  6. Check 'Override the scaling mode set by games and programs' if stretching desktop/games.",
                "  7. Click Apply, then re-run 'stretchctl scaling status' or 'stretchctl set 1280x960'."
            };
        case GpuVendor::Amd:
            return {
                "AMD Software: Adrenalin Edition:",
                "  1. Right-click Desktop -> AMD Software: Adrenalin Edition.",
                "  2. Go to Gaming -> Display (or Settings -> Display).",
                "  3. Enable 'GPU Scaling'.",
                "  4. Set 'Scaling Mode' to '" + amd_label + "'."
            };
        case GpuVendor::Intel:
            return {
                "Intel Graphics Command Center:",
                "  1. Open Intel Graphics Command Center -> Display -> General.",
                "  2. Select your target display.",
                "  3. Set 'Scale' to '" + intel_label + "'."
            };
        default:
            return {
                "GPU Driver Control Panel:",
                "  Open your GPU vendor's display control panel (NVIDIA / AMD / Intel),",
                "  enable GPU Scaling if needed, and select '" + mode_label + "' scaling."
            };
    }
}

std::vector<std::string> ScalingAdvisor::custom_resolution_instructions(GpuVendor vendor,
                                                                          std::uint32_t width,
                                                                          std::uint32_t height) {
    std::string res = std::to_string(width) + "x" + std::to_string(height);
    switch (vendor) {
        case GpuVendor::Nvidia:
            return {
                "To expose " + res + " on NVIDIA GPUs if not listed by the monitor EDID:",
                "  1. Open NVIDIA Control Panel -> Display -> Change resolution.",
                "  2. Click 'Customize...' -> check 'Enable resolutions not exposed by the display'.",
                "  3. Click 'Create Custom Resolution...', enter " + res + ", Test, and Save.",
                "  4. Re-run 'stretchctl modes' and 'stretchctl set " + res + "'."
            };
        case GpuVendor::Amd:
            return {
                "To expose " + res + " on AMD GPUs:",
                "  1. Open AMD Software: Adrenalin Edition -> Settings -> Display.",
                "  2. Under 'Custom Resolutions', click 'Create New' and enter " + res + ".",
                "  3. Save and re-run 'stretchctl modes' and 'stretchctl set " + res + "'."
            };
        case GpuVendor::Intel:
            return {
                "To expose " + res + " on Intel GPUs:",
                "  1. Open Intel Graphics Command Center -> Display -> Custom Resolutions.",
                "  2. Add " + res + " (if supported by your panel/driver), then re-run 'stretchctl modes'."
            };
        default:
            return {
                "Custom resolution " + res + " is not exposed by the current display driver.",
                "Add the mode via your GPU vendor control panel if supported by your hardware."
            };
    }
}

std::string ScalingAdvisor::explain_scaling_limitation(const MonitorInfo& monitor,
                                                       ScalingMode requested,
                                                       ScalingMode actual,
                                                       long win32_status) {
    if (win32_status != 0) {
        return "Windows SetDisplayConfig rejected scaling mode '" + to_string(requested) +
               "' with Win32 status " + std::to_string(win32_status) +
               ". The display driver does not permit changing this CCD scaling attribute directly.";
    }

    if (monitor.current_width == monitor.native_width &&
        monitor.current_height == monitor.native_height &&
        monitor.native_width > 0) {
        return "Windows accepted SetDisplayConfig, but the driver reported '" + to_string(actual) +
               "' instead of '" + to_string(requested) +
               "'. At native resolution (" + std::to_string(monitor.native_width) + "x" +
               std::to_string(monitor.native_height) +
               "), WDDM GPU drivers typically lock CCD scaling to Identity/Preferred until a lower non-native resolution (e.g. 1280x960 or 1440x1080) is active.";
    }

    return "Windows SetDisplayConfig returned success, but verification query still reports '" +
           to_string(actual) + "' instead of '" + to_string(requested) +
           "'. Your GPU driver (" + to_string(monitor.gpu.vendor) +
           ") is overriding scaling at the driver/display level.";
}

} // namespace stretchctl
