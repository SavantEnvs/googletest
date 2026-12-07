"""Run upstream's whole googletest/googlemock CTest suite and count individual test results.

Called by mayhem/test.sh as `python3 -I mayhem/oracle.py <build-tests dir> <scratch dir>`; prints one line per
CTest test and, last, `COUNTS <passed> <failed> <skipped>`.

The test list and each test's exact command, environment and working directory come from CTest itself
(`ctest --show-only=json-v1`), i.e. every `cxx_test` / `cxx_test_with_flags` / `py_test` that
googletest/CMakeLists.txt and googlemock/CMakeLists.txt register. Nothing is excluded.

- C++ tests run with `--gtest_output=json:<file>`; every test case in the report is counted. The exit
  code is the verdict, as for CTest: with exit 0 every reported case counts as passed (or skipped), since
  a few tests record failures on purpose and check them themselves (gtest_stress_test,
  gtest_throw_on_failure_ex_test); with a non-zero exit the failed cases (at least one) count as failed.
  A binary that writes no report fails, except the five in NO_REPORT, whose own main() runs gtest
  several times or not at all and checks the outcome itself; each of those counts as one test.
- Python tests (they run the `*_test_` helper binaries and compare their output with golden values) run
  under unittest; the counts come from its `Ran N tests` / `OK` / `FAILED (...)` summary. No summary, or
  a non-zero exit with no failure in it, counts as one failure.
"""

import json
import os
import re
import subprocess
import sys

# Custom main() that writes no --gtest_output report, or an empty one: zero tests (gtest_no_test_unittest), repeated
# RUN_ALL_TESTS with its own checks (gtest_repeat_test, gtest_environment_test), threads (gmock_stress_test).
# gtest_throw_on_failure_ex_test catches the exception its expected failure throws and exits itself.
NO_REPORT = {
    "gtest_no_test_unittest",
    "gtest_repeat_test",
    "gtest_environment_test",
    "gmock_stress_test",
    "gtest_throw_on_failure_ex_test",
}

build, scratch = sys.argv[1], sys.argv[2]
spec = json.loads(
    subprocess.run(
        ["ctest", "--test-dir", build, "--show-only=json-v1"], check=True, capture_output=True, text=True
    ).stdout
)
if not spec.get("tests"):
    print("ctest lists no tests (build.sh should have configured and built them)")
    print("COUNTS 0 1 0")
    sys.exit()

total_p = total_f = total_s = 0
for t in spec["tests"]:
    name, cmd = t["name"], list(t["command"])
    props = {p["name"]: p["value"] for p in t.get("properties", [])}
    env = dict(os.environ)
    for kv in props.get("ENVIRONMENT", []):
        k, _, v = kv.partition("=")
        env[k] = v
    cwd = props.get("WORKING_DIRECTORY", build)
    is_py = cmd[0].endswith(".py") or len(cmd) > 1 and cmd[1].endswith(".py")
    report = os.path.join(scratch, name + ".json")
    if not is_py:
        cmd.append("--gtest_output=json:" + report)
    try:
        r = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, timeout=600)
        rc, out = r.returncode, r.stdout + r.stderr
    except (OSError, subprocess.TimeoutExpired) as e:
        rc, out = -1, str(e)
    p = f = s = 0
    if is_py:
        ran = re.findall(r"^Ran (\d+) tests? in ", out, re.M)
        if ran:
            n = int(ran[-1])
            got = {k: int(v) for k, v in re.findall(r"(failures|errors|skipped|unexpected successes)=(\d+)", out)}
            f = got.get("failures", 0) + got.get("errors", 0) + got.get("unexpected successes", 0)
            s = got.get("skipped", 0)
            p = n - f - s
            if not re.search(r"^(OK|FAILED)\b", out, re.M):
                f += 1
    else:
        try:
            with open(report) as fh:
                d = json.load(fh)
        except (OSError, ValueError):
            d = {}
        for suite in d.get("testsuites", []):
            for case in suite.get("testsuite", []):
                if case.get("result") == "SKIPPED" or case.get("status") == "NOTRUN":
                    s += 1
                elif case.get("failures"):
                    f += 1
                else:
                    p += 1
        if rc == 0 and p + f + s > 0:
            p, f = p + f, 0
        elif rc == 0 and name in NO_REPORT:
            p = 1
    if p + f + s == 0:
        f = 1  # nothing executed
    if rc != 0 and f == 0:
        f = 1
    print(f"{name}: passed={p} failed={f} skipped={s} (exit {rc})")
    if f:
        print("\n".join(out.splitlines()[-30:]))
    total_p, total_f, total_s = total_p + p, total_f + f, total_s + s
print(f"COUNTS {total_p} {total_f} {total_s}")
