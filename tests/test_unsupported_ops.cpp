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

TEST_CASE("Unsupported resolution returns honest error without applying") {
    auto root = make_temp_dir("unsup_res");
    AppPaths paths(root);
    auto mock = test::MockDisplayBackend::create_default_single_nvidia();
    Application app(paths, mock);

    int rc = app.run({"set", "1337x999", "--yes"});
    EXPECT_EQ(rc, static_cast<int>(ExitCode::UnsupportedOperation));
    EXPECT_EQ(mock.apply_calls, 0);
    EXPECT_EQ(mock.monitors[0].current_width, 1920u);

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}

TEST_CASE("Unsupported scaling or driver-ignored scaling is never faked") {
    auto root = make_temp_dir("unsup_scaling");
    AppPaths paths(root);
    auto mock = test::MockDisplayBackend::create_default_single_nvidia();
    mock.driver_ignores_scaling = true;
    Application app(paths, mock);

    int rc = app.run({"scaling", "full"});
    EXPECT_EQ(rc, static_cast<int>(ExitCode::UnsupportedOperation));
    EXPECT_EQ(mock.scaling_calls, 1);
    EXPECT_EQ(mock.monitors[0].scaling, ScalingMode::Preferred);

    int rc_gpu = app.run({"scaling", "status", "--gpu-scaling", "on"});
    EXPECT_EQ(rc_gpu, static_cast<int>(ExitCode::UnsupportedOperation));

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}

TEST_CASE("Disconnected selected monitor safely falls back to primary") {
    auto root = make_temp_dir("disc_mon");
    AppPaths paths(root);
    auto mock = test::MockDisplayBackend::create_default_single_nvidia();

    MonitorInfo second = mock.monitors[0];
    second.index = 1;
    second.device_name = "\\\\.\\DISPLAY2";
    second.friendly_name = "Secondary Display";
    second.is_primary = false;
    mock.monitors.push_back(second);

    Application app(paths, mock);
    EXPECT_EQ(app.run({"monitor", "select", "1"}), 0);

    // Simulate disconnecting DISPLAY2
    mock.monitors.pop_back();
    int rc = app.run({"info", "--json"});
    EXPECT_EQ(rc, 0);

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}
