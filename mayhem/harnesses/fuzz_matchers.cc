// gmock container and string matchers on two fuzzed byte sequences (gmock-matchers.cc: MatchMatrix,
// FindMaxBipartiteMatching, UnorderedElementsAreMatcherImplBase, plus the matchers' explanations).
#include <gmock/gmock.h>

#include "fuzz_common.h"

using testing::_;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  std::string a, b;
  FuzzSplit(data, size, &a, &b);
  if (a.size() > 64 || b.size() > 64) return -1;  // bipartite matching is cubic; keep execs fast
  std::vector<unsigned char> va(a.begin(), a.end()), vb(b.begin(), b.end());
  FUZZ_INTERCEPT();
  EXPECT_THAT(va, testing::UnorderedElementsAreArray(vb));
  EXPECT_THAT(va, testing::ElementsAreArray(vb));
  EXPECT_THAT(va, testing::IsSupersetOf(vb));
  EXPECT_THAT(va, testing::IsSubsetOf(vb));
  EXPECT_THAT(va, testing::Pointwise(testing::Lt(), vb));
  EXPECT_THAT(va, testing::UnorderedPointwise(testing::Le(), vb));
  std::vector<testing::Matcher<unsigned char>> ms;
  for (unsigned char c : vb) ms.push_back(c & 1 ? testing::Matcher<unsigned char>(testing::Ge(c))
                                                : testing::Matcher<unsigned char>(testing::Eq(c)));
  EXPECT_THAT(va, testing::UnorderedElementsAreArray(ms));
  if (!vb.empty()) {
    EXPECT_THAT(va, testing::Contains(vb[0]).Times(testing::Ge(2)));
    EXPECT_THAT(va, testing::Each(testing::Le(vb[0])));
  }
  EXPECT_THAT(va, testing::WhenSorted(testing::ElementsAreArray(vb)));
  EXPECT_THAT(a, testing::HasSubstr(b));
  EXPECT_THAT(a, testing::StartsWith(b));
  EXPECT_THAT(a, testing::EndsWith(b));
  EXPECT_THAT(a, testing::StrCaseEq(b));
  EXPECT_THAT(a, testing::StrCaseNe(b));
  return 0;
}
