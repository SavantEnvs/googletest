// EXPECT_EQ / EXPECT_STREQ / EXPECT_STRCASEEQ / EXPECT_STRNE (narrow and wide) on two fuzzed strings:
// gtest.cc EqFailure, SplitEscapedString, edit_distance::CalculateOptimalEdits, CreateUnifiedDiff,
// CmpHelperSTR*, String::CaseInsensitive(Wide)CStringEquals.
#include "fuzz_common.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  if (size > 8192) return -1;  // the line diff is quadratic in the number of lines
  std::string a, b;
  FuzzSplit(data, size, &a, &b);
  FUZZ_INTERCEPT();
  EXPECT_EQ(a, b);
  EXPECT_NE(a, b);
  std::string za = FuzzNoNul(a), zb = FuzzNoNul(b);
  EXPECT_STREQ(za.c_str(), zb.c_str());
  EXPECT_STRNE(za.c_str(), zb.c_str());
  EXPECT_STRCASEEQ(za.c_str(), zb.c_str());
  EXPECT_STRCASENE(za.c_str(), zb.c_str());
  std::wstring wa = FuzzAs<wchar_t>(a), wb = FuzzAs<wchar_t>(b);
  for (auto& c : wa)
    if (c == 0) c = L' ';
  for (auto& c : wb)
    if (c == 0) c = L' ';
  EXPECT_EQ(wa, wb);
  EXPECT_STREQ(wa.c_str(), wb.c_str());
  EXPECT_STRNE(wa.c_str(), wb.c_str());
  EXPECT_STRCASEEQ(za.c_str(), nullptr);
  EXPECT_STREQ(static_cast<const wchar_t*>(nullptr), wb.c_str());
  return 0;
}
