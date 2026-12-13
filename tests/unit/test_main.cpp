#include <iostream>
#include "test_harness.hpp"

std::vector<TestCase>& testCases() {
    static std::vector<TestCase> cases;
    return cases;
}

int main() {
    int failures = 0;
    for (const auto& test : testCases()) {
        try {
            test.run();
            std::cout << "[PASS] " << test.name << '\n';
        } catch (const std::exception& error) {
            ++failures;
            std::cerr << "[FAIL] " << test.name << ": " << error.what() << '\n';
        }
    }
    std::cout << testCases().size() << " tests, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}
