// test_framework.h — a tiny, dependency-free unit-test harness.
// Tests self-register via TEST_CASE; CHECK records failures without aborting.
#pragma once

#include <cmath>
#include <string>
#include <vector>

namespace testing_lite {

struct TestCase {
    std::string name;
    void (*fn)();
};

std::vector<TestCase>& registry();
void report_failure(const char* file, int line, const std::string& expression);

struct Registrar {
    Registrar(const char* name, void (*fn)()) { registry().push_back({name, fn}); }
};

} // namespace testing_lite

#define TEST_CASE(name)                                                     \
    static void name();                                                     \
    static const ::testing_lite::Registrar name##_registrar(#name, &name); \
    static void name()

#define CHECK(cond)                                                           \
    do {                                                                      \
        if (!(cond)) ::testing_lite::report_failure(__FILE__, __LINE__, #cond); \
    } while (0)

#define CHECK_MONEY(actual, expected)                                                  \
    do {                                                                               \
        const double check_actual_ = (actual);                                         \
        if (std::fabs(check_actual_ - (expected)) > 0.005)                             \
            ::testing_lite::report_failure(__FILE__, __LINE__,                         \
                                           #actual " == " #expected " (got " +         \
                                               std::to_string(check_actual_) + ")");   \
    } while (0)
