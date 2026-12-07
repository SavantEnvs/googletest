// Shared helpers for the googletest fuzz harnesses (mayhem/ layer).
#pragma once
#include <gtest/gtest-spi.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Assertions issued outside a running test are captured by this reporter instead of being
// reported to the (absent) current test, so each input's failures stay local to that input.
#define FUZZ_INTERCEPT()                                                   \
  ::testing::TestPartResultArray fuzz_results_;                            \
  ::testing::ScopedFakeTestPartResultReporter fuzz_reporter_(              \
      ::testing::ScopedFakeTestPartResultReporter::INTERCEPT_ONLY_CURRENT_THREAD, \
      &fuzz_results_)

// Splits the input in two at the first 0xFF byte (or in the middle when there is none).
static inline void FuzzSplit(const uint8_t* d, size_t n, std::string* a, std::string* b) {
  size_t i = 0;
  while (i < n && d[i] != 0xFF) ++i;
  if (i == n) i = n / 2;
  a->assign(reinterpret_cast<const char*>(d), i);
  size_t rest = i < n && d[i] == 0xFF ? i + 1 : i;
  b->assign(reinterpret_cast<const char*>(d) + rest, n - rest);
}

template <typename CharT>
static inline std::basic_string<CharT> FuzzAs(const std::string& s) {
  std::basic_string<CharT> out(s.size() / sizeof(CharT), CharT());
  if (!out.empty()) memcpy(&out[0], s.data(), out.size() * sizeof(CharT));
  return out;
}

static inline std::string FuzzNoNul(std::string s) {
  for (auto& c : s)
    if (c == '\0') c = ' ';
  return s;
}
