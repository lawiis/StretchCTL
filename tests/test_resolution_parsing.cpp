#include "test_framework.hpp"
#include "stretchctl/types.hpp"

using namespace stretchctl;

TEST_CASE("Resolution parsing valid formats") {
    std::uint32_t w = 0, h = 0;
    std::optional<std::uint32_t> hz;
    std::string err;

    EXPECT_TRUE(parse_resolution_string("1280x960", w, h, hz, err));
    EXPECT_EQ(w, 1280u);
    EXPECT_EQ(h, 960u);
    EXPECT_FALSE(hz.has_value());

    EXPECT_TRUE(parse_resolution_string("1440X1080@75", w, h, hz, err));
    EXPECT_EQ(w, 1440u);
    EXPECT_EQ(h, 1080u);
    EXPECT_TRUE(hz.has_value());
    EXPECT_EQ(*hz, 75u);

    EXPECT_TRUE(parse_resolution_string(" 1024x768@144Hz ", w, h, hz, err));
    EXPECT_EQ(w, 1024u);
    EXPECT_EQ(h, 768u);
    EXPECT_TRUE(hz.has_value());
    EXPECT_EQ(*hz, 144u);
}

TEST_CASE("Resolution parsing invalid formats and bounds") {
    std::uint32_t w = 0, h = 0;
    std::optional<std::uint32_t> hz;
    std::string err;

    EXPECT_FALSE(parse_resolution_string("", w, h, hz, err));
    EXPECT_FALSE(parse_resolution_string("1920", w, h, hz, err));
    EXPECT_FALSE(parse_resolution_string("1920x1080x60", w, h, hz, err));
    EXPECT_FALSE(parse_resolution_string("abcxdef", w, h, hz, err));
    EXPECT_FALSE(parse_resolution_string("100x100", w, h, hz, err));
    EXPECT_FALSE(parse_resolution_string("99999x99999", w, h, hz, err));
    EXPECT_FALSE(parse_resolution_string("1280x960@5", w, h, hz, err));
    EXPECT_FALSE(parse_resolution_string("1280x960@5000", w, h, hz, err));
}

TEST_CASE("Refresh rate validation and aspect ratios") {
    std::string err;
    EXPECT_TRUE(validate_refresh_rate(60, err));
    EXPECT_TRUE(validate_refresh_rate(144, err));
    EXPECT_TRUE(validate_refresh_rate(240, err));
    EXPECT_FALSE(validate_refresh_rate(10, err));
    EXPECT_FALSE(validate_refresh_rate(1200, err));

    EXPECT_EQ(format_aspect_ratio(1920, 1080), std::string("16:9"));
    EXPECT_EQ(format_aspect_ratio(1280, 960), std::string("4:3"));
    EXPECT_EQ(format_aspect_ratio(1440, 1080), std::string("4:3"));
    EXPECT_EQ(format_aspect_ratio(1024, 768), std::string("4:3"));
    EXPECT_EQ(format_aspect_ratio(1680, 1050), std::string("16:10"));
    EXPECT_EQ(format_aspect_ratio(1366, 768), std::string("16:9"));

    EXPECT_EQ(parse_scaling_mode(to_string(ScalingMode::Full)).value(), ScalingMode::Full);
    EXPECT_EQ(parse_scaling_mode(to_string(ScalingMode::Aspect)).value(), ScalingMode::Aspect);
    EXPECT_EQ(parse_scaling_mode(to_string(ScalingMode::Center)).value(), ScalingMode::Center);
    EXPECT_EQ(parse_scaling_mode(to_string(ScalingMode::Identity)).value(), ScalingMode::Identity);
    EXPECT_EQ(parse_scaling_mode(to_string(ScalingMode::Preferred)).value(), ScalingMode::Preferred);
    EXPECT_EQ(parse_scaling_mode(to_string(ScalingMode::Custom)).value(), ScalingMode::Custom);
}
