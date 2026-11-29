/**
 * @file testing.hpp
 * @brief Check macros and the shared failure counter for the desktop test binary.
 */

#pragma once

#include <print>

namespace visor::testing {

/**
 * @brief Shared failure count behind the assert macros' reporting.
 * Cumulative count of failed checks, zero when everything passed. main() maps it to the exit code.
 * @return Reference to the single static counter.
 */
inline int& failure_count() {
    static int count = 0;
    return count;
}

/**
 * @brief Records one failed check with its source location.
 * Prints one failure line and bumps the counter. Called by the assert macros, not by test bodies.
 */
inline void report(const char* file, int line, const char* detail) {
    ++failure_count();
    std::println(stderr, "FAIL {}:{} {}", file, line, detail);
}

} // namespace visor::testing

/** On a false condition, prints the expression text and counts. No exceptions, no abort. */
#define VISOR_CHECK(cond)                                        \
    do {                                                         \
        if (!(cond)) {                                           \
            ::visor::testing::report(__FILE__, __LINE__, #cond); \
        }                                                        \
    } while (false)

/** Asserts both values are equal, prints both expression texts and counts on mismatch. */
#define VISOR_CHECK_EQ(actual, expected)                                            \
    do {                                                                            \
        const auto& visor_check_actual_ = (actual);                                 \
        const auto& visor_check_expected_ = (expected);                             \
        if (!(visor_check_actual_ == visor_check_expected_)) {                      \
            ::visor::testing::report(__FILE__, __LINE__, #actual " == " #expected); \
        }                                                                           \
    } while (false)
