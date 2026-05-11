#pragma once
/**
 * @file inf_test_runner.hpp
 * @brief Tiny in-house test/bench runner for esc.core (no external deps).
 *
 * Header-only. Provides:
 *  - INF_TEST_REQUIRE / INF_TEST_REQUIRE_EQ / INF_TEST_CASE / INF_TEST_MAIN_RETURN
 *  - INF_BENCH_RUN(name, iters_var, body) and INF_BENCH_REQUIRE_NS_PER_ITER
 *
 * Bench output format is grep-friendly so CI can parse trend curves:
 *   BENCH name=<id> iters=<n> total_us=<x> per_iter_ns=<y>
 *
 * Avoids <iostream> and STL containers. Uses fwrite to stderr; works under
 * -fno-exceptions. Time source is std::chrono::steady_clock which is
 * header-only and portable across host platforms.
 *
 * [placeholder-version: inf_test_runner.hpp v2]
 */

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace inf_test {

    inline int& failure_count() {
        static int count = 0;
        return count;
    }

    inline const char*& current_case_name() {
        static const char* name = "(none)";
        return name;
    }

    inline void report_failure(const char* file, int line, const char* expr) noexcept {
        ++failure_count();
        std::fprintf(stderr, "[FAIL] %s @ %s:%d  %s\n",
                     current_case_name(), file, line, expr);
    }

    // Bench helper: runs `body` `iters` times, reports total_us + per-iter ns.
    // Returns nanoseconds-per-iteration so callers can additionally enforce a
    // ceiling via INF_BENCH_REQUIRE_NS_PER_ITER.
    template <typename F>
    inline double run_bench(const char* name, unsigned long iters, F body) noexcept {
        const auto t0 = std::chrono::steady_clock::now();
        for (unsigned long i = 0; i < iters; ++i) {
            body(i);
        }
        const auto t1 = std::chrono::steady_clock::now();
        const auto total_ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
        const double per_iter_ns =
            iters == 0 ? 0.0 : static_cast<double>(total_ns) / static_cast<double>(iters);
        const long long total_us = total_ns / 1000;
        std::fprintf(stderr, "BENCH name=%s iters=%lu total_us=%lld per_iter_ns=%.2f\n",
                     name, iters, total_us, per_iter_ns);
        return per_iter_ns;
    }

} // namespace inf_test

#define INF_TEST_REQUIRE(expr) \
    do { \
        if (!(expr)) { \
            ::inf_test::report_failure(__FILE__, __LINE__, #expr); \
        } \
    } while (0)

#define INF_TEST_REQUIRE_EQ(lhs, rhs) \
    do { \
        const auto _inf_l = (lhs); \
        const auto _inf_r = (rhs); \
        if (!(_inf_l == _inf_r)) { \
            ::inf_test::report_failure(__FILE__, __LINE__, #lhs " == " #rhs); \
        } \
    } while (0)

#define INF_TEST_CASE(name) \
    ::inf_test::current_case_name() = name

#define INF_TEST_MAIN_RETURN() \
    do { \
        if (::inf_test::failure_count() != 0) { \
            std::fprintf(stderr, "[FAIL] %d failure(s)\n", ::inf_test::failure_count()); \
            return 1; \
        } \
        std::fprintf(stderr, "[PASS]\n"); \
        return 0; \
    } while (0)

// Run a bench loop. `body` is a lambda or callable taking (unsigned long i).
// Stores per-iter ns in the supplied variable (must be `double`).
#define INF_BENCH_RUN(name, iters, per_iter_ns_out, body) \
    do { \
        per_iter_ns_out = ::inf_test::run_bench((name), (iters), body); \
    } while (0)

// Enforce a ceiling on per-iteration nanoseconds. Use with care: host
// scheduling jitter is real; pick conservative ceilings or skip on noisy CI.
#define INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns_value, ceiling_ns) \
    do { \
        if ((per_iter_ns_value) > static_cast<double>(ceiling_ns)) { \
            ::inf_test::report_failure(__FILE__, __LINE__, \
                "per_iter_ns over ceiling (" #ceiling_ns ")"); \
        } \
    } while (0)
