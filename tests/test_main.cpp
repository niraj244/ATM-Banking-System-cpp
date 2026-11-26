// test_main.cpp — runs every registered TEST_CASE. Program output (screen
// messages, error banners) is captured so the report stays readable.

#include "test_framework.h"

#include <exception>
#include <iostream>
#include <sstream>

namespace testing_lite {

namespace {
std::vector<std::string>* g_failures = nullptr;
} // namespace

std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

void report_failure(const char* file, int line, const std::string& expression) {
    if (g_failures != nullptr) {
        g_failures->push_back(std::string(file) + ":" + std::to_string(line) + "  CHECK(" + expression + ")");
    }
}

} // namespace testing_lite

int main() {
    using namespace testing_lite;

    std::ostringstream sink;
    std::streambuf* const console = std::cout.rdbuf();
    int failed = 0;

    for (const TestCase& test : registry()) {
        std::vector<std::string> failures;
        g_failures = &failures;

        std::cout.rdbuf(sink.rdbuf());
        try {
            test.fn();
        } catch (const std::exception& e) {
            failures.push_back(std::string("uncaught exception: ") + e.what());
        } catch (...) {
            failures.push_back("uncaught non-standard exception");
        }
        std::cout.rdbuf(console);
        sink.str("");

        if (failures.empty()) {
            std::cout << "  PASS  " << test.name << '\n';
        } else {
            ++failed;
            std::cout << "  FAIL  " << test.name << '\n';
            for (const auto& f : failures) std::cout << "        " << f << '\n';
        }
    }
    g_failures = nullptr;

    std::cout << "\n" << registry().size() << " tests, " << (registry().size() - failed) << " passed, "
              << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
