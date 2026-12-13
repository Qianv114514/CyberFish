#pragma once

#include <exception>
#include <stdexcept>
#include <string_view>
#include <vector>

using TestFunction = void (*)();
struct TestCase { std::string_view name; TestFunction run; };
std::vector<TestCase>& testCases();
struct RegisterTest {
    RegisterTest(std::string_view name, TestFunction run) { testCases().push_back({name, run}); }
};

#define TEST(name) static void name(); static RegisterTest reg_##name(#name, name); static void name()
#define CHECK(expression) do { if (!(expression)) throw std::runtime_error("CHECK failed: " #expression); } while (false)
