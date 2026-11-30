#!/usr/bin/env python3
"""tools/ci/pinglyscript_annotate.py: findings of pinglyscript as GitHub annotations, the exit code, --strip and
--strict, on copies of the files in tests/pinglyscript/.
Usage: test_pinglyscript_annotate.py <path of pinglyscript>
Licensed under the GNU General Public License version 2 or later."""
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.abspath(sys.argv[1])
SCRIPT = os.path.join(ROOT, "tools", "ci", "pinglyscript_annotate.py")
SRC = os.path.join(ROOT, "tests", "pinglyscript")
problems = []


def run(folder, *extra):
    p = subprocess.run([sys.executable, SCRIPT, TOOL, folder, *extra], capture_output=True, text=True, timeout=300)
    return p.returncode, p.stdout.replace("\r\n", "\n").splitlines()


def want(cond, text):
    if not cond:
        problems.append(text)


with tempfile.TemporaryDirectory() as tmp:
    good = os.path.join(tmp, "good")
    os.makedirs(os.path.join(good, "obj"))
    shutil.copy(os.path.join(SRC, "hud.lsl"), os.path.join(good, "obj", "hud.lsl"))
    shutil.copy(os.path.join(SRC, "hud.json"), os.path.join(good, "obj", "hud.pinglytest.json"))
    code, out = run(good, "--strip", tmp)
    want(code == 0, "good folder: exit %d\n%s" % (code, "\n".join(out)))
    want("::warning file=good/obj/hud.lsl,line=6,col=17,title=pinglyscript unused-local::The local variable unused is never used." in out,
         "the warning is not an annotation:\n" + "\n".join(out))
    want(out[-1] == "pinglyscript: 1 scripts checked, 1 test files run, 0 errors, 1 warnings (a simulation, not Second Life)", "summary:\n" + out[-1])
    want(any(l.startswith("RESULT run: PASS") for l in out), "the test file did not run:\n" + "\n".join(out))
    code, out = run(good, "--strict")
    want(code == 1, "--strict must fail on a warning, exit %d" % code)

    bad = os.path.join(tmp, "bad")
    os.makedirs(bad)
    shutil.copy(os.path.join(SRC, "bad.lsl"), bad)
    shutil.copy(os.path.join(SRC, "hud.lsl"), os.path.join(bad, "hud.lsl"))
    shutil.copy(os.path.join(SRC, "hud_fail.json"), os.path.join(bad, "hud.pinglytest.json"))
    code, out = run(bad, "--strip", tmp)
    want(code == 1, "bad folder: exit %d" % code)
    for line in ("::error file=bad/bad.lsl,line=6,col=21,title=pinglyscript compile::Cannot set the integer x to a string.",
                 "::error file=bad/bad.lsl,line=7,col=9,title=pinglyscript compile::There is no function named llFoo.",
                 "::error file=bad/hud.pinglytest.json,title=pinglyscript expect-failed::expect 3 {\"state\":\"free\"}: the state is \"default\", not \"free\"."):
        want(line in out, "missing annotation:\n" + line + "\nin\n" + "\n".join(out))
    want(out[-1].endswith("(a simulation, not Second Life)") and "5 errors" in out[-1], "summary:\n" + out[-1])

    # a test file with its own objects, no .lsl next to it
    pair = os.path.join(tmp, "pair")
    shutil.copytree(SRC, pair, ignore=shutil.ignore_patterns("*.json", "*.txt", "CMakeLists.txt", "bad.lsl", "hud.lsl", "rlvbad.lsl", "loop.lsl"))
    shutil.copy(os.path.join(SRC, "pair.json"), os.path.join(pair, "pair.pinglytest.json"))
    code, out = run(pair)
    want(code == 0 and any(l.startswith("RESULT run: PASS") for l in out), "pair: exit %d\n%s" % (code, "\n".join(out)))

# the command line
p = subprocess.run([sys.executable, SCRIPT], capture_output=True, text=True)
want(p.returncode == 2 and p.stdout.startswith("usage:"), "no arguments must give usage and exit 2")
p = subprocess.run([sys.executable, SCRIPT, TOOL, "no_such_folder"], capture_output=True, text=True)
want(p.returncode == 2, "a missing folder must give exit 2")

if problems:
    print("\n\n".join(problems))
    sys.exit(1)
print("pinglyscript_annotate: ok")
