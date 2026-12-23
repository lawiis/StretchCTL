#include "test_framework.hpp"
#include "mock_display_backend.hpp"
#include "stretchctl/app_paths.hpp"
#include "stretchctl/config_manager.hpp"
#include "stretchctl/json.hpp"
#include "stretchctl/profile_manager.hpp"

#include <filesystem>
#include <fstream>

using namespace stretchctl;

namespace {

std::filesystem::path make_temp_dir(const std::string& tag) {
    auto dir = std::filesystem::temp_directory_path() / ("stretchctl_test_" + tag);
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
    return dir;
}

} // namespace

TEST_CASE("JSON roundtrip and strict error detection") {
    JsonObject obj;
    obj["name"] = JsonValue("gaming");
    obj["width"] = JsonValue(1280);
    obj["active"] = JsonValue(true);
    obj["tags"] = JsonValue(JsonArray{JsonValue("4:3"), JsonValue("stretched")});

    std::string dumped = JsonValue(obj).dump(2);
    JsonValue parsed = JsonValue::parse(dumped);
    EXPECT_TRUE(parsed.is_object());
    EXPECT_EQ(parsed.find("name")->as_string(), std::string("gaming"));
    EXPECT_EQ(parsed.find("width")->as_int(), 1280);
    EXPECT_TRUE(parsed.find("active")->as_bool());
    EXPECT_EQ(parsed.find("tags")->as_array().size(), std::size_t(2));

    bool threw = false;
    try {
        JsonValue::parse("{invalid json");
    } catch (const JsonError&) {
        threw = true;
    }
    EXPECT_TRUE(threw);
}

TEST_CASE("Profile save, load, export, import, delete, and validation") {
    auto root = make_temp_dir("profiles");
    AppPaths paths(root);
    std::string err;
    EXPECT_TRUE(paths.ensure_directories(err));

    auto mock = test::MockDisplayBackend::create_default_single_nvidia();
    mock.monitors[0].current_width = 1280;
    mock.monitors[0].current_height = 960;
    mock.monitors[0].scaling = ScalingMode::Full;

    ProfileManager pm(paths);
    DisplayProfile prof = ProfileManager::build_from_monitors("gaming", "4:3 stretched CS profile", mock.monitors);
    EXPECT_TRUE(pm.save(prof, false, err));
    EXPECT_FALSE(pm.save(prof, false, err)); // duplicate rejected without overwrite
    EXPECT_TRUE(pm.save(prof, true, err));

    DisplayProfile loaded;
    EXPECT_TRUE(pm.load("gaming", loaded, err));
    EXPECT_EQ(loaded.name, std::string("gaming"));
    EXPECT_EQ(loaded.monitors.size(), std::size_t(1));
    EXPECT_EQ(loaded.monitors[0].width, 1280u);
    EXPECT_EQ(loaded.monitors[0].height, 960u);
    EXPECT_EQ(loaded.monitors[0].scaling, ScalingMode::Full);

    std::filesystem::path exported = root / "exported_gaming.json";
    EXPECT_TRUE(pm.export_profile("gaming", exported, err));
    EXPECT_TRUE(std::filesystem::exists(exported));

    DisplayProfile imported;
    EXPECT_TRUE(pm.import_profile(exported, std::string("gaming_copy"), false, imported, err));
    EXPECT_EQ(imported.name, std::string("gaming_copy"));

    std::vector<DisplayProfile> all;
    EXPECT_TRUE(pm.list(all, err));
    EXPECT_EQ(all.size(), std::size_t(2));

    EXPECT_TRUE(pm.remove("gaming_copy", err));
    EXPECT_FALSE(pm.load("gaming_copy", loaded, err));

    // Path traversal / invalid names rejected
    EXPECT_FALSE(ProfileManager::is_valid_profile_name("../evil", err));
    EXPECT_FALSE(ProfileManager::is_valid_profile_name("bad/name", err));

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}

TEST_CASE("Config migration from schema v0 to v1") {
    auto root = make_temp_dir("config_mig");
    AppPaths paths(root);
    std::string err;
    EXPECT_TRUE(paths.ensure_directories(err));

    {
        std::ofstream ofs(paths.config_file());
        ofs << R"({"schema_version": 0, "confirm_timeout_sec": 999, "selected_monitor_id": "\\\\.\\DISPLAY1"})";
    }

    ConfigManager cm(paths);
    AppConfig cfg;
    bool migrated = false;
    EXPECT_TRUE(cm.load_or_create(cfg, migrated, err));
    EXPECT_TRUE(migrated);
    EXPECT_EQ(cfg.schema_version, 1);
    EXPECT_EQ(cfg.confirm_timeout_sec, 15);
    EXPECT_EQ(cfg.selected_monitor_id, std::string("\\\\.\\DISPLAY1"));

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}
