// XML (default) or JSON (-DFUZZ_REPORT_JSON) result reporter fed fuzzed RecordProperty keys and
// values, failure messages, SCOPED_TRACE text and skip messages (gtest.cc: XmlUnitTestResultPrinter
// EscapeXml / RemoveInvalidXmlCharacters / OutputXmlCDataSection, JsonUnitTestResultPrinter
// EscapeJson, TestResult::RecordProperty / ValidateTestProperty).
//
// The reporter is installed by the first InitGoogleTest, so LLVMFuzzerInitialize passes
// --gtest_output with a report file in a fresh mkdtemp() directory under $TMPDIR; each input then
// runs the tests once and the report is rewritten from scratch.
#include <stdlib.h>
#include <unistd.h>

#include <cstdio>

#include "fuzz_common.h"

namespace {
std::string g_key, g_value, g_msg, g_trace;
bool g_skip = false;

TEST(FuzzReport, Properties) {
  RecordProperty(g_key, g_value);
  RecordProperty(g_value, 42);
  testing::Test::RecordProperty("fixed_key", g_msg);
}
TEST(FuzzReport, Failure) {
  SCOPED_TRACE(g_trace);
  ADD_FAILURE() << g_msg;
  EXPECT_EQ(g_key, g_value) << g_trace;
}
TEST(FuzzReport, Skip) {
  if (g_skip) GTEST_SKIP() << g_msg;
  SUCCEED() << g_value;
}
}  // namespace

extern "C" int LLVMFuzzerInitialize(int*, char***) {
  const char* tmp = getenv("TMPDIR");
  std::string dir = std::string(tmp && *tmp ? tmp : "/tmp") + "/gtest_report_XXXXXX";
  if (!mkdtemp(&dir[0])) abort();
#ifdef FUZZ_REPORT_JSON
  std::string out = "--gtest_output=json:" + dir + "/report.json";
#else
  std::string out = "--gtest_output=xml:" + dir + "/report.xml";
#endif
  static std::string a0 = "fuzz_report", a1 = out;
  static char* argv[] = {&a0[0], &a1[0], nullptr};
  int argc = 2;
  testing::InitGoogleTest(&argc, argv);
  if (!freopen("/dev/null", "w", stdout)) return 0;  // the progress printer's output is not needed
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  std::string all(reinterpret_cast<const char*>(data), size), rest;
  // Four fields separated by 0xFF bytes: key, value, failure message, trace text.
  std::string* fields[] = {&g_key, &g_value, &g_msg, &g_trace};
  for (auto* f : fields) f->clear();
  size_t k = 0;
  for (char c : all) {
    if (static_cast<unsigned char>(c) == 0xFF && k < 3) {
      ++k;
      continue;
    }
    fields[k]->push_back(c);
  }
  g_skip = size && (data[0] & 1);
  int rc = RUN_ALL_TESTS();
  (void)rc;
  return 0;
}
