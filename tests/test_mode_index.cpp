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

TEST_CASE("group_resolutions grouping, hz merge, aspect filter") {
    auto mock = test::MockDisplayBackend::create_default_single_nvidia();
    std::vector<MonitorInfo> mons;
    std::string err;
    EXPECT_TRUE(mock.enumerate_monitors(mons, err));

    auto groups = group_resolutions(mons[0]);
    EXPECT_EQ(groups.size(), 4u);
    EXPECT_EQ(groups[0].width, 1920u);
    EXPECT_EQ(groups[1].width, 1440u);
    EXPECT_EQ(groups[2].width, 1280u);
    EXPECT_EQ(groups[2].height, 960u);
    EXPECT_EQ(groups[2].refresh_hz_list.size(), 2u);
    EXPECT_EQ(groups[2].refresh_hz_list[0], 60u);
    EXPECT_EQ(groups[2].refresh_hz_list[1], 75u);
    EXPECT_EQ(groups[2].max_refresh_hz, 75u);

    auto four3 = group_resolutions(mons[0], "4:3");
    EXPECT_EQ(four3.size(), 3u);
    EXPECT_EQ(four3[0].width, 1440u);
    EXPECT_EQ(four3[1].width, 1280u);
    EXPECT_EQ(four3[2].width, 1024u);

    auto weird = group_resolutions(mons[0], "42:1");
    EXPECT_EQ(weird.size(), 0u);
}

TEST_CASE("set by mode number resolves like visible modes list") {
    auto root = make_temp_dir("mode_index");
    AppPaths paths(root);
    auto mock = test::MockDisplayBackend::create_default_single_nvidia();
    Application app(paths, mock, [](int, bool) { return true; });

    // #2 in the grouped list is 1440x1080
    EXPECT_EQ(app.run({"set", "2", "--yes"}), 0);
    EXPECT_EQ(mock.monitors[0].current_width, 1440u);
    EXPECT_EQ(mock.monitors[0].current_height, 1080u);

    // #3 is 1280x960 (duplicated raw entries collapse into one group)
    EXPECT_EQ(app.run({"set", "3", "--yes"}), 0);
    EXPECT_EQ(mock.monitors[0].current_width, 1280u);
    EXPECT_EQ(mock.monitors[0].current_height, 960u);

    // Out of range fails cleanly
    EXPECT_EQ(app.run({"set", "99", "--yes"}), static_cast<int>(ExitCode::InvalidUsage));

    // With --aspect 4:3 numbering follows the filtered list: #1 = 1440x1080
    EXPECT_EQ(app.run({"set", "1", "--aspect", "4:3", "--yes"}), 0);
    EXPECT_EQ(mock.monitors[0].current_width, 1440u);

    // Manual resolution form still works and takes precedence over any list position
    EXPECT_EQ(app.run({"set", "1024x768", "--yes"}), 0);
    EXPECT_EQ(mock.monitors[0].current_width, 1024u);
    EXPECT_EQ(mock.monitors[0].current_height, 768u);

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
}
