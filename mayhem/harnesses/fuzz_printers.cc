// testing::PrintToString over strings of every character type and over raw object bytes
// (gtest-printers.cc: PrintStringTo, PrintCharsAsStringTo, ConditionalPrintAsText, IsValidUTF8,
// ContainsUnprintableControlCodes, PrintBytesInObjectTo).
#include <cstring>
#include <memory>
#include <string_view>

#include "fuzz_common.h"

namespace {
struct Opaque {  // no operator<<: printed as its raw bytes
  unsigned char bytes[24];
};
}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  // An exact-size heap copy with no terminating NUL, so reading past the view's length is visible.
  std::unique_ptr<char[]> buf(new char[size ? size : 1]);
  if (size) memcpy(buf.get(), data, size);
  std::string_view view(buf.get(), size);
  std::string s(view);
  std::string sink;
  sink += testing::PrintToString(view);
  sink += testing::PrintToString(s);
  std::string z = FuzzNoNul(s);
  sink += testing::PrintToString(z.c_str());
  sink += testing::PrintToString(static_cast<const unsigned char*>(
      reinterpret_cast<const unsigned char*>(z.c_str())));
  sink += testing::PrintToString(FuzzAs<wchar_t>(s));
  sink += testing::PrintToString(FuzzAs<char16_t>(s));
  sink += testing::PrintToString(FuzzAs<char32_t>(s));
  std::u16string_view u16v(reinterpret_cast<const char16_t*>(buf.get()), size / 2);
  if (reinterpret_cast<uintptr_t>(buf.get()) % alignof(char16_t) == 0)
    sink += testing::PrintToString(u16v);
  std::vector<char> chars(s.begin(), s.end());
  sink += testing::PrintToString(chars);
  Opaque o{};
  memcpy(o.bytes, data, size < sizeof(o.bytes) ? size : sizeof(o.bytes));
  sink += testing::PrintToString(o);
  if (size) {
    sink += testing::PrintToString(static_cast<char>(data[0]));
    sink += testing::PrintToString(static_cast<signed char>(data[0]));
    sink += testing::PrintToString(static_cast<unsigned char>(data[0]));
  }
  if (size >= 4) {
    uint32_t c;
    memcpy(&c, data, 4);
    sink += testing::PrintToString(static_cast<wchar_t>(c));
    sink += testing::PrintToString(static_cast<char32_t>(c));
    sink += testing::PrintToString(static_cast<char16_t>(c));
  }
  volatile size_t keep = sink.size();  // keep the printed text observable
  (void)keep;
  return 0;
}
