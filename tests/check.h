#pragma once

// A minimal test helper: CHECK counts a failure and prints its location.

#include <cmath>
#include <cstdio>

namespace test {

inline int failures = 0;

inline void report(const bool ok, const char* const expression,
                   const char* const file, const int line) {
    if (ok)
        return;
    ++failures;
    std::fprintf(stderr, "%s:%d: check failed: %s\n", file, line, expression);
}

inline bool near(const double a, const double b, const double tolerance) {
    return std::isfinite(a) && std::isfinite(b) && std::abs(a - b) <= tolerance;
}

inline int result(const char* const name) {
    if (failures == 0)
        std::printf("%s: ok\n", name);
    else
        std::fprintf(stderr, "%s: %d failure(s)\n", name, failures);
    return failures == 0 ? 0 : 1;
}

} // namespace test

#define CHECK(expression) \
    test::report(static_cast<bool>(expression), #expression, __FILE__, __LINE__)
#define CHECK_NEAR(a, b, tolerance) \
    test::report(test::near((a), (b), (tolerance)), #a " ~ " #b, __FILE__, \
                 __LINE__)
