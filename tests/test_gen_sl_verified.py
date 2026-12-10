#!/usr/bin/env python3
"""tools/gen_sl_verified.py: src/cli/sl_verified.h matches reference/, and only recorded answers count (WP-08 task 38).

Licensed under the GNU General Public License version 2 or later."""
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.join(ROOT, "tools", "gen_sl_verified.py")
failures = []


def check(ok, what):
    if not ok:
        failures.append(what)


# 1. the header in the repository is what the tool writes (a new recorded file cannot be forgotten)
r = subprocess.run([sys.executable, TOOL, "--check"], capture_output=True, text=True)
check(r.returncode == 0, "sl_verified.h is out of date: run tools/gen_sl_verified.py (%s)" % (r.stdout + r.stderr).strip())

# 2. a small reference folder: a recorded file counts, a specification file does not, open differences are counted
with tempfile.TemporaryDirectory() as tmp:
    ref = os.path.join(tmp, "reference")
    os.makedirs(os.path.join(ref, "lsl"))
    os.makedirs(os.path.join(ref, "rlv"))
    with open(os.path.join(ref, "lsl", "a.lslref"), "w", encoding="utf-8") as f:
        f.write("# source: recorded\n# viewer: Test viewer\n# date: 2026-12-09\nq1|1\nq2|2\n# a comment|x\n")
    with open(os.path.join(ref, "lsl", "known.txt"), "w", encoding="utf-8") as f:
        f.write("# id state\nq1 deliberate\nq2 fixed\n")
    with open(os.path.join(ref, "rlv", "spec.rlvref"), "w", encoding="utf-8") as f:
        f.write("source specification\ncase one\ncase two\n")
    with open(os.path.join(ref, "rlv", "known.txt"), "w", encoding="utf-8") as f:
        f.write("")
    out = os.path.join(tmp, "out.h")
    r = subprocess.run([sys.executable, TOOL, ref, out], capture_output=True, text=True)
    check(r.returncode == 0, "the tool failed on a small folder: %s" % r.stderr)
    text = open(out, encoding="utf-8").read() if os.path.exists(out) else ""
    check('{"lsl", "reference/lsl/a.lslref", "Test viewer", "2026-12-09", 2, 1}' in text, "the recorded file is not counted right:\n" + text)
    check("spec.rlvref" not in text, "an answer from the specification was counted as recorded in Second Life")
    check("GNU General Public License" in text, "the generated header has no licence line")
    r = subprocess.run([sys.executable, TOOL, "--check", ref, out], capture_output=True, text=True)
    check(r.returncode == 0, "--check fails on a header the tool just wrote")
    with open(os.path.join(ref, "lsl", "a.lslref"), "a", encoding="utf-8") as f:
        f.write("q3|3\n")
    r = subprocess.run([sys.executable, TOOL, "--check", ref, out], capture_output=True, text=True)
    check(r.returncode == 1, "--check does not see a new recorded answer")

if failures:
    print("FAIL:\n- " + "\n- ".join(failures))
    sys.exit(1)
print("PASS test_gen_sl_verified")
