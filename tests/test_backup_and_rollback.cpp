#include "test_framework.hpp"
#include "mock_display_backend.hpp"
#include "stretchctl/app.hpp"

#include <filesystem>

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

TEST_CASE("Automatic backup and rollback when user declines confirmation") {
    auto root = make_temp_dir("rollback");
    AppPaths paths(root);
    auto mock = test::MockDisplayBackend::create_default_single_nvidia();

    // User rejects confirmation (callback returns false)
    Application app(paths, mock, [](int /*timeout*/, bool /*yes*/) {
        return false;
    });

    int rc = app.run({"set", "1280x960"});
    EXPECT_EQ(rc, static_cast<int>(ExitCode::RolledBack));
    EXPECT_EQ(mock.apply_calls, 1);
    EXPECT_EQ(mock.restore_calls, 1);
    // Monitor reverted back to 1920x1080
    EXPECT_EQ(mock.monitors[0].current_width, 1920u);
    EXPECT_EQ(mock.monitors[0].current_height, 1080u);

    // Confirm a change with --yes
    rc = app.run({"set", "1280x960", "--yes"});
    EXPECT_EQ(rc, static_cast<int>(ExitCode::Success));
    EXPECT_EQ(mock.monitors[0].current_width, 1280u);
    EXPECT_EQ(mock.monitors[0].current_height, 960u);

    // Restore --latest with --yes returns to 1920x1080
    rc = app.run({"restore", "--latest", "--yes"});
    EXPECT_EQ(rc, static_cast<int>(ExitCode::Success));
    EXPECT_EQ(mock.monitors[0].current_width, 1920u);
    EXPECT_EQ(mock.monitors[0].current_height, 1080u);

    // Restore asks for confirmation; declining reverts via pre-restore snapshot
    rc = app.run({"restore", "--latest"});
    EXPECT_EQ(rc, static_cast<int>(ExitCode::RolledBack));
    EXPECT_EQ(mock.monitors[0].current_width, 1920u);
    EXPECT_EQ(mock.monitors[0].current_height, 1080u);

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}

TEST_CASE("Manual backup and profile apply end-to-end") {
    auto root = make_temp_dir("backup_profile");
    AppPaths paths(root);
    auto mock = test::MockDisplayBackend::create_default_single_nvidia();
    Application app(paths, mock, [](int, bool) { return true; });

    EXPECT_EQ(app.run({"backup", "--note", "baseline"}), 0);
    EXPECT_EQ(app.run({"set", "1440x1080", "--yes"}), 0);
    EXPECT_EQ(app.run({"profile", "save", "stretched_1440"}), 0);
    EXPECT_EQ(app.run({"native", "--yes"}), 0);
    EXPECT_EQ(mock.monitors[0].current_width, 1920u);

    EXPECT_EQ(app.run({"profile", "apply", "stretched_1440", "--yes"}), 0);
    EXPECT_EQ(mock.monitors[0].current_width, 1440u);
    EXPECT_EQ(mock.monitors[0].current_height, 1080u);

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}
