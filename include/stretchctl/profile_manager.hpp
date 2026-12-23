#pragma once

#include "stretchctl/app_paths.hpp"
#include "stretchctl/types.hpp"

#include <optional>
#include <string>
#include <vector>

namespace stretchctl {

class ProfileManager {
public:
    static constexpr int kCurrentSchemaVersion = 1;

    explicit ProfileManager(const AppPaths& paths);

    static bool is_valid_profile_name(const std::string& name, std::string& out_error);
    static DisplayProfile build_from_monitors(const std::string& name,
                                              const std::string& description,
                                              const std::vector<MonitorInfo>& monitors);

    bool save(const DisplayProfile& profile, bool overwrite, std::string& out_error) const;
    bool load(const std::string& name, DisplayProfile& out_profile, std::string& out_error) const;
    bool remove(const std::string& name, std::string& out_error) const;
    bool list(std::vector<DisplayProfile>& out_profiles, std::string& out_error) const;

    bool export_profile(const std::string& name,
                        const std::filesystem::path& destination,
                        std::string& out_error) const;
    bool import_profile(const std::filesystem::path& source,
                        const std::optional<std::string>& override_name,
                        bool overwrite,
                        DisplayProfile& out_profile,
                        std::string& out_error) const;

    static bool from_json_text(const std::string& json_text, DisplayProfile& out_profile, std::string& out_error);
    static std::string to_json_text(const DisplayProfile& profile);

private:
    const AppPaths& paths_;
    std::filesystem::path profile_path(const std::string& name) const;
};

} // namespace stretchctl
