#include "test_framework.hpp"
#include "stretchctl/cli_parser.hpp"

using namespace stretchctl;

TEST_CASE("CLI parser handles valid commands and flags") {
    auto r1 = CliParser::parse({"--json", "info"});
    EXPECT_TRUE(r1.ok);
    EXPECT_EQ(r1.command.kind, CommandKind::Info);
    EXPECT_TRUE(r1.command.json_output);

    auto r2 = CliParser::parse({"set", "1280x960", "75", "--scaling", "full", "--yes", "--timeout", "10"});
    EXPECT_TRUE(r2.ok);
    EXPECT_EQ(r2.command.kind, CommandKind::Set);
    EXPECT_EQ(r2.command.resolution_arg, std::string("1280x960"));
    EXPECT_TRUE(r2.command.refresh_hz.has_value());
    EXPECT_EQ(*r2.command.refresh_hz, 75u);
    EXPECT_TRUE(r2.command.scaling_override.has_value());
    EXPECT_EQ(*r2.command.scaling_override, ScalingMode::Full);
    EXPECT_TRUE(r2.command.non_interactive_yes);
    EXPECT_EQ(*r2.command.timeout_sec, 10);

    auto r3 = CliParser::parse({"profile", "save", "gaming", "--overwrite"});
    EXPECT_TRUE(r3.ok);
    EXPECT_EQ(r3.command.kind, CommandKind::ProfileSave);
    EXPECT_EQ(r3.command.profile_name, std::string("gaming"));
    EXPECT_TRUE(r3.command.overwrite);

    auto r4 = CliParser::parse({"restore", "--latest"});
    EXPECT_TRUE(r4.ok);
    EXPECT_EQ(r4.command.kind, CommandKind::Restore);
    EXPECT_TRUE(r4.command.restore_latest);
}

TEST_CASE("CLI parser rejects invalid input and provides suggestions") {
    auto r1 = CliParser::parse({"scalling", "full"});
    EXPECT_FALSE(r1.ok);
    EXPECT_EQ(r1.suggestion, std::string("scaling"));

    auto r2 = CliParser::parse({"set"});
    EXPECT_FALSE(r2.ok);

    auto r3 = CliParser::parse({"scaling", "bogus"});
    EXPECT_FALSE(r3.ok);

    auto r4 = CliParser::parse({"set", "1280x960", "--timeout", "999"});
    EXPECT_FALSE(r4.ok);

    auto r5 = CliParser::parse({"--unknown-flag"});
    EXPECT_FALSE(r5.ok);
}
