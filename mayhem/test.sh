#!/usr/bin/env bash
# mayhem/test.sh — run upstream's whole googletest/googlemock CTest suite (every cxx_test and py_test
# the CMakeLists register; built by build.sh with normal flags into mayhem/build-tests). mayhem/oracle.py
# runs each test the way CTest would and counts individual test cases: the C++ binaries' JSON reports
# and the Python tests' unittest summaries. A test that reports nothing counts as failed.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

BIN="$SRC/mayhem/build-tests"
command -v ctest >/dev/null || { echo "ctest missing" >&2; emit_ctrf "googletest" 0 1 0; exit 1; }
[ -f "$BIN/CTestTestfile.cmake" ] || { echo "no test build in $BIN (build.sh should have made it)" >&2; emit_ctrf "googletest" 0 1 0; exit 1; }
OUT="$(mktemp -d "${TMPDIR:-/tmp}/gtest-oracle.XXXXXX")"
log="$OUT/oracle.log"
python3 -I "$SRC/mayhem/oracle.py" "$BIN" "$OUT" | tee "$log"
read -r passed failed skipped < <(sed -n 's/^COUNTS //p' "$log" | tail -n1)
: "${passed:=0}" "${failed:=1}" "${skipped:=0}"
rm -rf "$OUT"
emit_ctrf "googletest" "$passed" "$failed" "$skipped"
