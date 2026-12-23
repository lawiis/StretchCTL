#pragma once

#include "stretchctl/app_paths.hpp"
#include "stretchctl/types.hpp"

#include <string>

namespace stretchctl {

class ConfigManager {
public:
    static constexpr int kCurrentSchemaVersion = 1;

    explicit ConfigManager(const AppPaths& paths);

    bool load_or_create(AppConfig& out_config, bool& out_migrated, std::string& out_error) const;
    bool save(const AppConfig& config, std::string& out_error) const;

private:
    const AppPaths& paths_;
    static bool validate_and_migrate(AppConfig& cfg, bool& out_migrated, std::string& out_error);
};

} // namespace stretchctl
