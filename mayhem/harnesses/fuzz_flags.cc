// testing::InitGoogleMock + RUN_ALL_TESTS with a fuzzed command line (gtest.cc:
// ParseGoogleTestFlagsOnly, ParseFlag/ParseInt32, UnitTestFilter / PatternMatchesString, sharding,
// shuffle, ListTestsMatchingFilter; gmock.cc flag parsing).
//
// The input is a sequence of commands: one selector byte picks a flag from the allow-list below,
// the bytes up to the next '\n' are its value. Flags whose documented behaviour is to abort, exit,
// trap, throw, loop forever, open a socket or write to an arbitrary path (break_on_failure,
// throw_on_failure, catch_exceptions, death_test_*, internal_run_death_test, repeat, flagfile,
// stream_result_to, output) are not on the list; the flag spelling variants gtest accepts
// (-, --, /, gtest-/gtest_) are generated from the selector so the parser's prefix handling is reached.
// gtest is initialised once (LLVMFuzzerInitialize: InitGoogleTest is a no-op once GTestIsInitialized()),
// and every input then goes through ParseGoogleTestFlagsOnly and InitGoogleMock (which, gtest being
// initialised, only parses the gmock flags). All flags are saved before and restored after every input
// (GTestFlagSaver + the gmock flags by hand), and g_help_flag, which ParseGoogleTestFlagsOnly sets for
// --help and makes RUN_ALL_TESTS return at once, is reset per input, so no state carries over.
// A positional value that gtest would itself read as a gtest flag (HasGoogleTestFlagPrefix, gtest.cc)
// is rejected: it would bypass the allow-list (flagfile, repeat, output, break_on_failure, ...).
#include <gmock/gmock.h>
#include <unistd.h>

#include <cstdio>

#include "fuzz_common.h"
#include "src/gtest-internal-inl.h"

// Defined in gtest.cc but not declared in a public header.
GTEST_DECLARE_bool_(fail_if_no_test_selected);

namespace {
const char* const kFlags[] = {
    "filter=",        "list_tests",          "also_run_disabled_tests", "shuffle",
    "random_seed=",   "brief=",              "print_time=",             "color=",
    "fail_fast",      "print_utf8=",         "fail_if_no_test_selected", "recreate_environments_when_repeating",
    "also_run_disabled_tests=", "shuffle=",  "list_tests=",             "fail_fast=",
};
const char* const kMockFlags[] = {"verbose=", "default_mock_behavior=", "catch_leaked_mocks="};
const char* const kPrefix[] = {"--", "-", "/"};

class FuzzFlags : public testing::Test {};
TEST(FuzzSuiteA, Alpha) { EXPECT_EQ(1, 1); }
TEST(FuzzSuiteA, Beta) { SUCCEED(); }
TEST(FuzzSuiteA, DISABLED_Gamma) { SUCCEED(); }
TEST(FuzzSuiteB, Delta) { EXPECT_TRUE(true); }
TEST(DISABLED_FuzzSuiteC, Epsilon) { SUCCEED(); }
TEST_F(FuzzFlags, Zeta) { SUCCEED(); }
class FuzzParam : public testing::TestWithParam<int> {};
TEST_P(FuzzParam, Eta) { EXPECT_GE(GetParam(), 0); }
INSTANTIATE_TEST_SUITE_P(Inst, FuzzParam, testing::Values(0, 1, 2));
template <typename T>
class FuzzTyped : public testing::Test {};
using FuzzTypes = testing::Types<int, char>;
TYPED_TEST_SUITE(FuzzTyped, FuzzTypes);
TYPED_TEST(FuzzTyped, Theta) { SUCCEED(); }
}  // namespace

// Mirrors HasGoogleTestFlagPrefix (gtest.cc, static there), plus the internal_ flags it skips.
static bool LooksLikeGtestFlag(const std::string& v) {
  size_t p = v.rfind("--", 0) == 0 ? 2 : (v.rfind("-", 0) == 0 || v.rfind("/", 0) == 0) ? 1 : 0;
  if (p == 0) return false;
  return v.compare(p, 6, "gtest_") == 0 || v.compare(p, 6, "gtest-") == 0;
}

extern "C" int LLVMFuzzerInitialize(int*, char***) {
  // The listing / progress printers write to stdout; discard it so the fuzzer log stays readable.
  if (!freopen("/dev/null", "w", stdout)) return 0;
  // Initialise gtest once with no flags; each input's flags are parsed in LLVMFuzzerTestOneInput.
  int argc = 1;
  char name[] = "fuzz_flags";
  char* argv[] = {name, nullptr};
  testing::InitGoogleMock(&argc, argv);
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  std::vector<std::string> args{"fuzz_flags"};
  size_t i = 0;
  while (i < size && args.size() < 32) {
    uint8_t sel = data[i++];
    size_t j = i;
    while (j < size && data[j] != '\n') ++j;
    std::string value = FuzzNoNul(std::string(reinterpret_cast<const char*>(data) + i, j - i));
    i = j < size ? j + 1 : j;
    std::string prefix = kPrefix[(sel >> 6) % 3];
    bool dash = sel & 0x20;
    std::string arg;
    if ((sel & 0x1F) < 16) {
      std::string f = kFlags[sel & 0x0F];
      if (dash) for (auto& c : f) if (c == '_') c = '-';
      arg = prefix + (dash ? "gtest-" : "gtest_") + f;
    } else if ((sel & 0x1F) < 19) {
      arg = prefix + "gmock_" + kMockFlags[(sel & 0x1F) - 16];
    } else {
      if (LooksLikeGtestFlag(value)) return -1;  // not on the allow-list (see top)
      args.push_back(value);  // a positional argument, or --help (left in argv by the parser)
      continue;
    }
    if (arg.back() == '=') arg += value;
    args.push_back(arg);
  }
  std::vector<char*> argv;
  for (auto& a : args) argv.push_back(&a[0]);
  argv.push_back(nullptr);
  int argc = static_cast<int>(args.size());
  {
    testing::internal::GTestFlagSaver saver;
    std::string verbose_saved = GMOCK_FLAG_GET(verbose);
    int32_t behavior_saved = GMOCK_FLAG_GET(default_mock_behavior);
    bool leaked_saved = GMOCK_FLAG_GET(catch_leaked_mocks);
    bool no_test_saved = GTEST_FLAG_GET(fail_if_no_test_selected);  // not in GTestFlagSaver
    testing::internal::g_help_flag = false;
    testing::internal::ParseGoogleTestFlagsOnly(&argc, argv.data());
    testing::InitGoogleMock(&argc, argv.data());  // gtest already initialised: gmock flags only
    int rc = RUN_ALL_TESTS();
    (void)rc;
    GMOCK_FLAG_SET(verbose, verbose_saved);
    GMOCK_FLAG_SET(default_mock_behavior, behavior_saved);
    GMOCK_FLAG_SET(catch_leaked_mocks, leaked_saved);
    GTEST_FLAG_SET(fail_if_no_test_selected, no_test_saved);
    testing::internal::g_help_flag = false;
  }
  return 0;
}
