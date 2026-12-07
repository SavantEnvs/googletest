// testing::WhenBase64Unescaped(m) on a fuzzed string (gmock-internal-utils.cc: Base64Unescape).
#include <gmock/gmock.h>

#include "fuzz_common.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  std::string s(reinterpret_cast<const char*>(data), size);
  FUZZ_INTERCEPT();
  EXPECT_THAT(s, testing::WhenBase64Unescaped(testing::HasSubstr("gtest")));
  EXPECT_THAT(s, testing::WhenBase64Unescaped(testing::IsEmpty()));
  return 0;
}
