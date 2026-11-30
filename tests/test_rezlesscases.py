#!/usr/bin/env python3
"""tools/firestorm/check_rezless_cases.py and reference/lsl/rezless.cases (WP-08, part 5): every case taken from the
rezless project agrees with the sandbox or is listed in reference/lsl/rezless_known.txt, and the checker tells SAME,
DIFFERENT, NO-ANSWER, KNOWN and STALE apart.
Usage: test_rezlesscases.py <path of pinglyscript>
Licensed under the GNU General Public License version 2 or later."""
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.abspath(sys.argv[1])
CHECK = os.path.join(ROOT, "tools", "firestorm", "check_rezless_cases.py")
env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
problems = []


def want(cond, text):
    if not cond:
        problems.append(text)


def run(cases_text, known_text=None):
    with tempfile.TemporaryDirectory() as tmp:
        cases = os.path.join(tmp, "c.cases")
        with open(cases, "w", encoding="utf-8", newline="\n") as f:
            f.write(cases_text)
        args = [sys.executable, CHECK, "--pinglyscript", TOOL, "--cases", cases, "--known", os.path.join(tmp, "none.txt")]
        if known_text is not None:
            known = os.path.join(tmp, "k.txt")
            with open(known, "w", encoding="utf-8", newline="\n") as f:
                f.write(known_text)
            args[-1] = known
        p = subprocess.run(args, capture_output=True, text=True, timeout=300, env=env)
    return p.returncode, p.stdout.replace("\r\n", "\n").splitlines()


# the real list: all the same, or known
p = subprocess.run([sys.executable, CHECK, "--pinglyscript", TOOL], capture_output=True, text=True, timeout=600, env=env)
out = p.stdout.splitlines()
want(p.returncode == 0, "the rezless cases must pass (exit %d):\n%s" % (p.returncode, "\n".join(l for l in out if not l.startswith("SAME"))))
want(any(l.startswith("RESULT: ") and " 0 DIFFERENT, 0 NO-ANSWER," in l and " 0 STALE" in l for l in out), "RESULT line:\n" + "\n".join(out[-3:]))
want(sum(1 for l in out if l.startswith("SAME ")) >= 80, "at least 80 cases must agree")

# the checker: SAME, DIFFERENT, NO-ANSWER, KNOWN, STALE
cases = "a_same\t1 + 1\t2\tnowhere:1\nb_diff\t1 + 1\t3\tnowhere:2\n"
code, out = run(cases)
want(code == 1 and "SAME a_same = 2" in out and any(l.startswith("DIFFERENT b_diff: rezless says '3'") and "the sandbox says '2'" in l for l in out), "DIFFERENT:\n" + "\n".join(out))
code, out = run(cases, "b_diff deliberate test reason\n")
want(code == 0 and any(l.startswith("KNOWN b_diff (deliberate: test reason)") for l in out), "KNOWN:\n" + "\n".join(out))
code, out = run(cases, "a_same unresolved should be stale\nb_diff deliberate r\n")
want(code == 1 and any(l.startswith("STALE a_same") for l in out), "STALE:\n" + "\n".join(out))
code, out = run(cases + "c_none\tllNoSuchFunction(1)\t1\tnowhere:3\n", "b_diff deliberate r\n")
want(code == 1 and any(l.startswith("NO-ANSWER c_none") for l in out) and "SAME a_same = 2" in out, "NO-ANSWER must not hide the others:\n" + "\n".join(out))
code, out = run("only_two_fields\t1\n")
want(code == 1 and out[0].startswith("FAIL "), "a bad line must fail:\n" + "\n".join(out))
code, out = run(cases, "b_diff maybe x\n")
want(code == 1 and out[0].startswith("FAIL ") and "<fixed|deliberate|unresolved>" in out[0], "a bad known line must fail:\n" + "\n".join(out))

if problems:
    print("\n\n".join(problems))
    sys.exit(1)
print("rezlesscases: ok")
