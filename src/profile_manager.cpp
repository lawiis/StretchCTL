#include "stretchctl/profile_manager.hpp"
#include "stretchctl/json.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace stretchctl {

namespace {

JsonValue monitor_entry_to_json(const ProfileMonitorEntry& e) {
    JsonObject obj;
    obj["device_name"] = JsonValue(e.device_name);
    obj["friendly_name"] = JsonValue(e.friendly_name);
    obj["device_id"] = JsonValue(e.device_id);
    obj["width"] = JsonValue(e.width);
    obj["height"] = JsonValue(e.height);
    obj["refresh_hz"] = JsonValue(e.refresh_hz);
    obj["scaling"] = JsonValue(to_string(e.scaling));
    obj["orientation_deg"] = JsonValue(static_cast<int>(e.orientation));
    obj["is_primary"] = JsonValue(e.is_primary);
    obj["pos_x"] = JsonValue(e.pos_x);
    obj["pos_y"] = JsonValue(e.pos_y);
    return JsonValue(std::move(obj));
}

bool json_to_monitor_entry(const JsonValue& v, ProfileMonitorEntry& out, std::string& out_error) {
    if (!v.is_object()) {
        out_error = "Monitor entry must be a JSON object.";
        return false;
    }
    const auto* wv = v.find("width");
    const auto* hv = v.find("height");
    if (!wv || !hv || !wv->is_int() || !hv->is_int()) {
        out_error = "Monitor entry missing integer 'width' or 'height'.";
        return false;
    }
    std::int64_t w = wv->as_int();
    std::int64_t h = hv->as_int();
    if (w < 320 || h < 200 || w > 16384 || h > 16384) {
        out_error = "Monitor entry resolution out of bounds: " + std::to_string(w) + "x" + std::to_string(h);
        return false;
    }
    out.width = static_cast<std::uint32_t>(w);
    out.height = static_cast<std::uint32_t>(h);

    if (const auto* rv = v.find("refresh_hz")) {
        std::int64_t hz = rv->as_int(60);
        if (hz > 0) {
            std::string hz_err;
            if (!validate_refresh_rate(static_cast<std::uint32_t>(hz), hz_err)) {
                out_error = hz_err;
                return false;
            }
            out.refresh_hz = static_cast<std::uint32_t>(hz);
        }
    }
    if (const auto* dv = v.find("device_name")) out.device_name = dv->as_string_or("");
    if (const auto* fv = v.find("friendly_name")) out.friendly_name = fv->as_string_or("");
    if (const auto* iv = v.find("device_id")) out.device_id = iv->as_string_or("");
    if (const auto* sv = v.find("scaling")) {
        auto parsed = parse_scaling_mode(sv->as_string_or(""));
        out.scaling = parsed.value_or(ScalingMode::Unknown);
    }
    if (const auto* ov = v.find("orientation_deg")) {
        auto parsed = parse_orientation(static_cast<int>(ov->as_int(0)));
        out.orientation = parsed.value_or(Orientation::Landscape);
    }
    if (const auto* pv = v.find("is_primary")) out.is_primary = pv->as_bool(false);
    if (const auto* px = v.find("pos_x")) out.pos_x = static_cast<std::int32_t>(px->as_int(0));
    if (const auto* py = v.find("pos_y")) out.pos_y = static_cast<std::int32_t>(py->as_int(0));
    return true;
}

} // namespace

ProfileManager::ProfileManager(const AppPaths& paths) : paths_(paths) {}

bool ProfileManager::is_valid_profile_name(const std::string& name, std::string& out_error) {
    if (name.empty()) {
        out_error = "Profile name cannot be empty.";
        return false;
    }
    if (name.size() > 64) {
        out_error = "Profile name exceeds 64 characters.";
        return false;
    }
    for (unsigned char c : name) {
        if (!std::isalnum(c) && c != '-' && c != '_' && c != '.') {
            out_error = "Profile name '" + name + "' contains invalid character. Allowed: A-Z, a-z, 0-9, '-', '_', '.'.";
            return false;
        }
    }
    if (name == "." || name == ".." || name.find("..") != std::string::npos) {
        out_error = "Invalid profile name '" + name + "'.";
        return false;
    }
    return true;
}

std::filesystem::path ProfileManager::profile_path(const std::string& name) const {
    return paths_.profiles_dir() / (name + ".json");
}

DisplayProfile ProfileManager::build_from_monitors(const std::string& name,
                                                   const std::string& description,
                                                   const std::vector<MonitorInfo>& monitors) {
    DisplayProfile p;
    p.schema_version = kCurrentSchemaVersion;
    p.name = name;
    p.description = description;
    p.created_at = current_iso8601_utc();
    p.updated_at = p.created_at;
    for (const auto& m : monitors) {
        ProfileMonitorEntry e;
        e.device_name = m.device_name;
        e.friendly_name = m.friendly_name;
        e.device_id = m.device_id;
        e.width = m.current_width;
        e.height = m.current_height;
        e.refresh_hz = m.current_refresh_hz;
        e.scaling = m.scaling;
        e.orientation = m.orientation;
        e.is_primary = m.is_primary;
        e.pos_x = m.pos_x;
        e.pos_y = m.pos_y;
        p.monitors.push_back(std::move(e));
    }
    return p;
}

std::string ProfileManager::to_json_text(const DisplayProfile& profile) {
    JsonObject root;
    root["schema_version"] = JsonValue(profile.schema_version);
    root["name"] = JsonValue(profile.name);
    root["description"] = JsonValue(profile.description);
    root["created_at"] = JsonValue(profile.created_at);
    root["updated_at"] = JsonValue(profile.updated_at);

    JsonArray arr;
    for (const auto& m : profile.monitors) {
        arr.push_back(monitor_entry_to_json(m));
    }
    root["monitors"] = JsonValue(std::move(arr));
    return JsonValue(std::move(root)).dump(2) + "\n";
}

bool ProfileManager::from_json_text(const std::string& json_text, DisplayProfile& out_profile, std::string& out_error) {
    try {
        JsonValue root = JsonValue::parse(json_text);
        if (!root.is_object()) {
            out_error = "Profile root must be a JSON object.";
            return false;
        }
        out_profile = DisplayProfile{};
        if (const auto* sv = root.find("schema_version")) {
            out_profile.schema_version = static_cast<int>(sv->as_int(1));
        }
        if (out_profile.schema_version <= 0 || out_profile.schema_version > kCurrentSchemaVersion) {
            out_error = "Unsupported profile schema_version " + std::to_string(out_profile.schema_version) + ".";
            return false;
        }
        const auto* nv = root.find("name");
        if (!nv || !nv->is_string()) {
            out_error = "Profile missing string field 'name'.";
            return false;
        }
        out_profile.name = nv->as_string();
        if (!is_valid_profile_name(out_profile.name, out_error)) {
            return false;
        }
        if (const auto* dv = root.find("description")) out_profile.description = dv->as_string_or("");
        if (const auto* cv = root.find("created_at")) out_profile.created_at = cv->as_string_or("");
        if (const auto* uv = root.find("updated_at")) out_profile.updated_at = uv->as_string_or("");

        const auto* mv = root.find("monitors");
        if (!mv || !mv->is_array() || mv->as_array().empty()) {
            out_error = "Profile must contain a non-empty 'monitors' array.";
            return false;
        }
        for (const auto& item : mv->as_array()) {
            ProfileMonitorEntry entry;
            if (!json_to_monitor_entry(item, entry, out_error)) {
                return false;
            }
            out_profile.monitors.push_back(std::move(entry));
        }
        return true;
    } catch (const JsonError& e) {
        out_error = std::string("Invalid profile JSON: ") + e.what();
        return false;
    }
}

bool ProfileManager::save(const DisplayProfile& profile, bool overwrite, std::string& out_error) const {
    if (!is_valid_profile_name(profile.name, out_error)) {
        return false;
    }
    if (profile.monitors.empty()) {
        out_error = "Cannot save a profile with zero monitors.";
        return false;
    }

    auto path = profile_path(profile.name);
    std::error_code ec;
    if (!overwrite && std::filesystem::exists(path, ec)) {
        out_error = "Profile '" + profile.name + "' already exists. Pass --overwrite to replace it.";
        return false;
    }

    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        out_error = "Unable to open profile file for writing: " + path.string();
        return false;
    }
    ofs << to_json_text(profile);
    if (!ofs) {
        out_error = "Failed writing profile file: " + path.string();
        return false;
    }
    return true;
}

bool ProfileManager::load(const std::string& name, DisplayProfile& out_profile, std::string& out_error) const {
    if (!is_valid_profile_name(name, out_error)) {
        return false;
    }
    auto path = profile_path(name);
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        out_error = "Profile '" + name + "' not found.";
        return false;
    }
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        out_error = "Unable to open profile file: " + path.string();
        return false;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return from_json_text(ss.str(), out_profile, out_error);
}

bool ProfileManager::remove(const std::string& name, std::string& out_error) const {
    if (!is_valid_profile_name(name, out_error)) {
        return false;
    }
    auto path = profile_path(name);
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        out_error = "Profile '" + name + "' does not exist.";
        return false;
    }
    if (!std::filesystem::remove(path, ec) || ec) {
        out_error = "Failed to delete profile '" + name + "': " + ec.message();
        return false;
    }
    return true;
}

bool ProfileManager::list(std::vector<DisplayProfile>& out_profiles, std::string& out_error) const {
    out_profiles.clear();
    std::error_code ec;
    if (!std::filesystem::exists(paths_.profiles_dir(), ec)) {
        return true;
    }
    for (const auto& entry : std::filesystem::directory_iterator(paths_.profiles_dir(), ec)) {
        if (ec) {
            out_error = "Failed reading profiles directory: " + ec.message();
            return false;
        }
        if (!entry.is_regular_file()) continue;
        if (entry.path().extension() != ".json") continue;

        std::ifstream ifs(entry.path(), std::ios::binary);
        if (!ifs) continue;
        std::ostringstream ss;
        ss << ifs.rdbuf();
        DisplayProfile p;
        std::string parse_err;
        if (from_json_text(ss.str(), p, parse_err)) {
            out_profiles.push_back(std::move(p));
        }
    }
    std::sort(out_profiles.begin(), out_profiles.end(), [](const DisplayProfile& a, const DisplayProfile& b) {
        return a.name < b.name;
    });
    return true;
}

bool ProfileManager::export_profile(const std::string& name,
                                    const std::filesystem::path& destination,
                                    std::string& out_error) const {
    DisplayProfile p;
    if (!load(name, p, out_error)) {
        return false;
    }
    std::filesystem::path dst = destination;
    if (dst.empty()) {
        dst = std::filesystem::current_path() / (name + ".json");
    }
    std::ofstream ofs(dst, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        out_error = "Unable to write exported profile to '" + dst.string() + "'.";
        return false;
    }
    ofs << to_json_text(p);
    if (!ofs) {
        out_error = "Failed writing exported profile to '" + dst.string() + "'.";
        return false;
    }
    return true;
}

bool ProfileManager::import_profile(const std::filesystem::path& source,
                                    const std::optional<std::string>& override_name,
                                    bool overwrite,
                                    DisplayProfile& out_profile,
                                    std::string& out_error) const {
    std::filesystem::path src = source;
    std::error_code ec;
    if (!std::filesystem::exists(src, ec) && src.extension() != ".json") {
        std::filesystem::path with_ext = src.string() + ".json";
        if (std::filesystem::exists(with_ext, ec)) {
            src = with_ext;
        }
    }
    if (!std::filesystem::exists(src, ec)) {
        out_error = "Import source file not found: '" + source.string() + "'.";
        return false;
    }
    std::ifstream ifs(src, std::ios::binary);
    if (!ifs) {
        out_error = "Unable to read import file: '" + src.string() + "'.";
        return false;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    if (!from_json_text(ss.str(), out_profile, out_error)) {
        return false;
    }
    if (override_name.has_value() && !override_name->empty()) {
        if (!is_valid_profile_name(*override_name, out_error)) {
            return false;
        }
        out_profile.name = *override_name;
    }
    out_profile.updated_at = current_iso8601_utc();
    return save(out_profile, overwrite, out_error);
}

} // namespace stretchctl
