"""Shows why the tests of the last ctest run failed: first what each failed test printed in that run,
kept by tools/ci/test_output.py in <build folder>/test-output (the Windows job runs every test through
it), then the test run again, one by one, with its Qt Test output from a file. On the Windows runner
the output of a Qt Test program does not always reach ctest, so this makes a failure readable there.
Usage: python tools/ci/rerun_failed_tests.py <build folder>
Always exits 0: the ctest step itself decides pass or fail."""
import json
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_output  # noqa: E402  (the file names of the kept output)

build = sys.argv[1]
failed_log = os.path.join(build, "Testing", "Temporary", "LastTestsFailed.log")
if not os.path.exists(failed_log):
    print("no failed tests recorded")
    sys.exit(0)
names = [line.split(":", 1)[1].strip() for line in open(failed_log) if ":" in line]
info = json.loads(subprocess.run(["ctest", "--test-dir", build, "--show-only=json-v1"],
                                 capture_output=True, text=True, check=True).stdout)
for test in info.get("tests", []):
    if test["name"] not in names:
        continue
    env = dict(os.environ)
    cwd = None
    for prop in test.get("properties", []):
        if prop["name"] == "ENVIRONMENT":
            for item in prop["value"]:
                key, _, value = item.partition("=")
                env[key] = value
        elif prop["name"] == "WORKING_DIRECTORY":
            cwd = prop["value"]
    out = os.path.join(tempfile.mkdtemp(), "out.txt")
    cmd = test["command"]
    # with the test launcher the command starts with: python test_output.py <folder>
    for i, part in enumerate(cmd):
        if os.path.basename(part) == "test_output.py" and i + 2 < len(cmd):
            cmd = cmd[i + 2:]
            break
    kept = os.path.join(build, "test-output", test_output.file_name(cmd))
    for ending, what in ((".txt", "Qt Test result"), (".log", "everything it printed")):
        if os.path.exists(kept + ending):
            print(f"===== {test['name']} in the ctest run above, {what} ({kept + ending}):", flush=True)
            print(open(kept + ending, encoding="utf-8", errors="replace").read()[-20000:], flush=True)
    is_qt = os.path.basename(cmd[0]).startswith("pinglymotion_")
    full = cmd + (["-o", out + ",txt"] if is_qt else [])
    print(f"===== {test['name']}: {' '.join(full)}", flush=True)
    try:
        result = subprocess.run(full, cwd=cwd, env=env, capture_output=True, text=True, timeout=600)
        print(result.stdout[-20000:], result.stderr[-20000:], sep="\n")
        print(f"exit code {result.returncode} ({result.returncode & 0xffffffff:#x})")
        if result.returncode == 0:
            # the output of the failed ctest run itself is lost on the Windows runner, so a test that
            # fails only now and then shows a passing run here (job T2); say so instead of leaving it
            # looking like "all passed but exit code 1"
            where = ("its output from that run is shown above" if os.path.exists(kept + ".log")
                     else "its output is lost (it was not run through tools/ci/test_output.py)")
            print(f"NOTE: this re-run of {test['name']} PASSED, so the failure in the ctest run above did not happen "
                  f"again; {where}. The test fails only now and then: run it many times "
                  "(cmake -DPINGLYMOTION_REPEAT_TESTS=40, tests/repeat/repeat.cmake) to see the failure.")
    except subprocess.TimeoutExpired:
        print("timed out")
    if os.path.exists(out):
        print(open(out, encoding="utf-8", errors="replace").read()[-20000:])
