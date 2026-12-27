#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

namespace test_harness {

struct TestCase {
  const char* name;
  std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
  static std::vector<TestCase> tests;
  return tests;
}

inline int& fail_count() {
  static int fails = 0;
  return fails;
}

struct Registrar {
  Registrar(const char* name, std::function<void()> fn) {
    registry().push_back({name, std::move(fn)});
  }
};

inline int run_all() {
  int passed = 0;
  int failed = 0;
  for (const auto& t : registry()) {
    const int before = fail_count();
    t.fn();
    if (fail_count() == before) {
      ++passed;
      std::printf("[PASS] %s\n", t.name);
    } else {
      ++failed;
      std::printf("[FAIL] %s\n", t.name);
    }
  }
  std::printf("\nSummary: %d passed, %d failed\n", passed, failed);
  return failed == 0 ? 0 : 1;
}

}  // namespace test_harness

#define TEST_CASE(name)                                           \
  static void test_fn_##name();                                   \
  static test_harness::Registrar test_reg_##name(#name, test_fn_##name); \
  static void test_fn_##name()

#define CHECK(expr)                                                           \
  do {                                                                        \
    if (!(expr)) {                                                            \
      std::printf("  CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #expr); \
      ++test_harness::fail_count();                                           \
    }                                                                         \
  } while (0)

#define CHECK_EQ(a, b)                                                      \
  do {                                                                      \
    const auto _a = (a);                                                    \
    const auto _b = (b);                                                    \
    if (!(_a == _b)) {                                                      \
      std::printf("  CHECK_EQ failed at %s:%d: %s != %s\n", __FILE__,       \
                  __LINE__, #a, #b);                                        \
      ++test_harness::fail_count();                                         \
    }                                                                       \
  } while (0)

#define CHECK_NEAR(a, b, tol)                                                \
  do {                                                                       \
    const double _a = static_cast<double>(a);                                \
    const double _b = static_cast<double>(b);                                \
    if (std::fabs(_a - _b) > static_cast<double>(tol)) {                     \
      std::printf("  CHECK_NEAR failed at %s:%d: %f vs %f (tol %f)\n",       \
                  __FILE__, __LINE__, _a, _b, static_cast<double>(tol));     \
      ++test_harness::fail_count();                                          \
    }                                                                        \
  } while (0)
