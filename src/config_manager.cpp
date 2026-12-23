#include "stretchctl/config_manager.hpp"
#include "stretchctl/json.hpp"

#include <fstream>
#include <sstream>

namespace stretchctl {

ConfigManager::ConfigManager(const AppPaths& paths) : paths_(paths) {}

bool ConfigManager::validate_and_migrate(AppConfig& cfg, bool& out_migrated, std::string& out_error) {
    out_migrated = false;
    if (cfg.schema_version <= 0) {
        cfg.schema_version = kCurrentSchemaVersion;
        out_migrated = true;
    } else if (cfg.schema_version > kCurrentSchemaVersion) {
        out_error = "Unsupported config schema_version " + std::to_string(cfg.schema_version) +
                    " (max supported: " + std::to_string(kCurrentSchemaVersion) + ").";
        return false;
    }

    if (cfg.confirm_timeout_sec < 3 || cfg.confirm_timeout_sec > 300) {
        cfg.confirm_timeout_sec = 15;
        out_migrated = true;
    }
    if (cfg.log_max_bytes < 65536 || cfg.log_max_bytes > 104857600) {
        cfg.log_max_bytes = 1048576;
        out_migrated = true;
    }
    if (cfg.log_max_files < 1 || cfg.log_max_files > 50) {
        cfg.log_max_files = 5;
        out_migrated = true;
    }
    return true;
}

bool ConfigManager::load_or_create(AppConfig& out_config, bool& out_migrated, std::string& out_error) const {
    out_migrated = false;
    out_config = AppConfig{};

    std::error_code ec;
    const auto cfg_path = paths_.config_file();
    if (!std::filesystem::exists(cfg_path, ec)) {
        return save(out_config, out_error);
    }

    std::ifstream ifs(cfg_path, std::ios::binary);
    if (!ifs) {
        out_error = "Unable to open config file: " + cfg_path.string();
        return false;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();

    try {
        JsonValue root = JsonValue::parse(ss.str());
        if (!root.is_object()) {
            out_error = "Config file root must be a JSON object.";
            return false;
        }
        if (const auto* v = root.find("schema_version")) {
            out_config.schema_version = static_cast<int>(v->as_int(0));
        } else {
            out_config.schema_version = 0;
        }
        if (const auto* v = root.find("selected_monitor_id")) {
            out_config.selected_monitor_id = v->as_string_or("");
        }
        if (const auto* v = root.find("confirm_timeout_sec")) {
            out_config.confirm_timeout_sec = static_cast<int>(v->as_int(15));
        }
        if (const auto* v = root.find("auto_backup")) {
            out_config.auto_backup = v->as_bool(true);
        }
        if (const auto* v = root.find("log_max_bytes")) {
            out_config.log_max_bytes = static_cast<std::uint64_t>(v->as_int(1048576));
        }
        if (const auto* v = root.find("log_max_files")) {
            out_config.log_max_files = static_cast<int>(v->as_int(5));
        }
    } catch (const JsonError& e) {
        out_error = std::string("Invalid config JSON: ") + e.what();
        return false;
    }

    if (!validate_and_migrate(out_config, out_migrated, out_error)) {
        return false;
    }

    if (out_migrated) {
        if (!save(out_config, out_error)) {
            return false;
        }
    }
    return true;
}

bool ConfigManager::save(const AppConfig& config, std::string& out_error) const {
    JsonObject obj;
    obj["schema_version"] = JsonValue(config.schema_version);
    obj["selected_monitor_id"] = JsonValue(config.selected_monitor_id);
    obj["confirm_timeout_sec"] = JsonValue(config.confirm_timeout_sec);
    obj["auto_backup"] = JsonValue(config.auto_backup);
    obj["log_max_bytes"] = JsonValue(config.log_max_bytes);
    obj["log_max_files"] = JsonValue(config.log_max_files);

    const auto cfg_path = paths_.config_file();
    std::ofstream ofs(cfg_path, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        out_error = "Unable to write config file: " + cfg_path.string();
        return false;
    }
    ofs << JsonValue(std::move(obj)).dump(2) << '\n';
    if (!ofs) {
        out_error = "Failed writing config file: " + cfg_path.string();
        return false;
    }
    return true;
}

} // namespace stretchctl
