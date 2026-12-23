#pragma once

#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace stretchctl::test {

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

inline int register_test(const std::string& name, std::function<void()> fn) {
    registry().push_back({name, std::move(fn)});
    return 0;
}

#define STRETCH_TEST_CAT_IMPL(a, b) a##b
#define STRETCH_TEST_CAT(a, b) STRETCH_TEST_CAT_IMPL(a, b)
#define TEST_CASE(name) \
    static void STRETCH_TEST_CAT(test_fn_, __LINE__)(); \
    static int STRETCH_TEST_CAT(test_reg_, __LINE__) = \
        ::stretchctl::test::register_test(name, STRETCH_TEST_CAT(test_fn_, __LINE__)); \
    static void STRETCH_TEST_CAT(test_fn_, __LINE__)()

#define EXPECT_TRUE(cond) \
    do { \
        if (!(cond)) { \
            std::ostringstream oss; \
            oss << __FILE__ << ":" << __LINE__ << ": EXPECT_TRUE failed: " << #cond; \
            throw std::runtime_error(oss.str()); \
        } \
    } while (0)

#define EXPECT_FALSE(cond) EXPECT_TRUE(!(cond))

#define EXPECT_EQ(a, b) \
    do { \
        const auto& va = (a); \
        const auto& vb = (b); \
        if (!(va == vb)) { \
            std::ostringstream oss; \
            oss << __FILE__ << ":" << __LINE__ << ": EXPECT_EQ failed: " << #a << " vs " << #b; \
            throw std::runtime_error(oss.str()); \
        } \
    } while (0)

} // namespace stretchctl::test
