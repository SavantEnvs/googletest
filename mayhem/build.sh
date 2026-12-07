#!/usr/bin/env bash
# mayhem/build.sh — googletest/googlemock fuzz harnesses + upstream unit tests.
#  1) gtest-all.cc / gmock-all.cc (the library itself) with $SANITIZER_FLAGS + SanCov + DWARF 3
#  2) each harness in mayhem/harnesses linked twice: libFuzzer -> /mayhem/<t>, standalone -> /mayhem/<t>-standalone
#  3) upstream's whole test suite (every cxx_test + py_test helper) via CMake with normal flags -> mayhem/build-tests
# Re-runnable and offline: no network access, everything comes from the checkout.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
B="$SRC/mayhem/build-fuzz"
mkdir -p "$B"

# SanCov edges on the library code too (not only the harness), so Mayhem sees googletest coverage.
COV=-fsanitize=fuzzer-no-link
INC=(-I"$SRC/googletest/include" -I"$SRC/googletest" -I"$SRC/googlemock/include" -I"$SRC/googlemock")
CXXF=(-std=c++17 -O1 $SANITIZER_FLAGS $COV $DEBUG_FLAGS "${INC[@]}")

$CXX "${CXXF[@]}" -c googletest/src/gtest-all.cc -o "$B/gtest-all.o" &
$CXX "${CXXF[@]}" -c googlemock/src/gmock-all.cc -o "$B/gmock-all.o" &
$CXX -std=c++17 $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$B/lsan_off.o" &
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o" &
wait

# target name -> harness source [+ extra define]
TARGETS=(
  "fuzz_printers fuzz_printers.cc"
  "fuzz_assertions fuzz_assertions.cc"
  "fuzz_flags fuzz_flags.cc"
  "fuzz_report_xml fuzz_report.cc"
  "fuzz_report_json fuzz_report.cc -DFUZZ_REPORT_JSON"
  "fuzz_base64 fuzz_base64.cc"
  "fuzz_matchers fuzz_matchers.cc"
  "fuzz_message fuzz_message.cc"
)
build_one() {
  local name="$1" src="$2"; shift 2
  $CXX "${CXXF[@]}" "$@" -c "$SRC/mayhem/harnesses/$src" -o "$B/$name.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$B/$name.o" "$B/gmock-all.o" "$B/gtest-all.o" \
    "$B/lsan_off.o" -lpthread -o "$SRC/$name"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$B/standalone_main.o" "$B/$name.o" "$B/gmock-all.o" "$B/gtest-all.o" \
    "$B/lsan_off.o" -lpthread -o "$SRC/$name-standalone"
}
pids=()
for t in "${TARGETS[@]}"; do
  # shellcheck disable=SC2086
  build_one $t & pids+=($!)
done
for p in "${pids[@]}"; do wait "$p"; done

# 3) upstream unit tests, normal flags (the functional oracle for mayhem/test.sh)
env -u CFLAGS -u CXXFLAGS -u LDFLAGS cmake -S "$SRC" -B "$SRC/mayhem/build-tests" \
  -DCMAKE_BUILD_TYPE=Release -Dgtest_build_tests=ON -Dgmock_build_tests=ON \
  -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS" \
  -DCMAKE_EXE_LINKER_FLAGS="$COVERAGE_FLAGS"
env -u CFLAGS -u CXXFLAGS -u LDFLAGS cmake --build "$SRC/mayhem/build-tests" -j"$MAYHEM_JOBS"
