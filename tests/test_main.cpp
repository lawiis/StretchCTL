#include "test_framework.hpp"

#include <iostream>

int main() {
    const auto& tests = stretchctl::test::registry();
    int passed = 0;
    int failed = 0;

    std::cout << "Running " << tests.size() << " StretchCTL unit test(s)...\n";
    for (const auto& t : tests) {
        try {
            t.fn();
            std::cout << "  [PASS] " << t.name << "\n";
            ++passed;
        } catch (const std::exception& ex) {
            std::cerr << "  [FAIL] " << t.name << " -> " << ex.what() << "\n";
            ++failed;
        } catch (...) {
            std::cerr << "  [FAIL] " << t.name << " -> unknown exception\n";
            ++failed;
        }
    }

    std::cout << "\nSummary: " << passed << " passed, " << failed << " failed.\n";
    return failed == 0 ? 0 : 1;
}
