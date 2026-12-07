// testing::Message / AssertionResult streaming of wide strings (gtest.cc: WideStringToUtf8,
// CodePointToUtf8, surrogate handling, StringStreamToString NUL escaping).
#include "fuzz_common.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  std::string s(reinterpret_cast<const char*>(data), size);
  std::wstring w = FuzzAs<wchar_t>(s);
  std::wstring wz = w;
  for (auto& c : wz)
    if (c == 0) c = L'?';
  testing::Message m;
  m << w << wz.c_str() << s << static_cast<const wchar_t*>(nullptr);
  std::string out = m.GetString();
  testing::AssertionResult r = testing::AssertionFailure() << w << s;
  out += r.message();
  volatile size_t keep = out.size();
  (void)keep;
  return 0;
}
