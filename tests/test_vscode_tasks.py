#!/usr/bin/env python3
"""docs/vscode/tasks.json (docs/VSCODE.md): valid JSON, every task runs pinglyscript, and the problem matcher
reads the exact lines pinglyscript prints (Linux and Windows paths). Standard library only.
Usage: test_vscode_tasks.py [path of pinglyscript]  (with the program it also reads its real output)
Licensed under the GNU General Public License version 2 or later."""
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
data = json.load(open(os.path.join(ROOT, "docs", "vscode", "tasks.json"), encoding="utf-8"))
problems = []
if data.get("version") != "2.0.0":
    problems.append("version must be 2.0.0")
tasks = data.get("tasks", [])
if len(tasks) < 4:
    problems.append("expected at least 4 tasks")
for t in tasks:
    if t.get("command") != "pinglyscript":
        problems.append(f"{t.get('label')}: command must be pinglyscript")
    if "${file}" not in t.get("args", []):
        problems.append(f"{t.get('label')}: args must use ${{file}}")
    pm = t.get("problemMatcher")
    if not isinstance(pm, dict) or pm.get("fileLocation") != "absolute":
        problems.append(f"{t.get('label')}: problemMatcher must be an inline object with fileLocation absolute")
labels = [t.get("label") for t in tasks]
if len(set(labels)) != len(labels):
    problems.append("task labels must be unique")

pat = tasks[0]["problemMatcher"]["pattern"]
rx = re.compile(pat["regexp"])
cases = [
    ("/home/u/bad.lsl:6:21: error compile: Cannot set the integer x to a string.", "/home/u/bad.lsl", 6, 21, "error", "compile"),
    (r"C:\Users\x\my scripts\hud.lsl:6:17: warning unused-local: The local variable unused is never used.",
     r"C:\Users\x\my scripts\hud.lsl", 6, 17, "warning", "unused-local"),
    ("bad.lsl:7:9: error compile: There is no function named llFoo.", "bad.lsl", 7, 9, "error", "compile"),
]
for line, f, ln, col, sev, code in cases:
    m = rx.match(line)
    if not m:
        problems.append(f"matcher does not read: {line}")
        continue
    got = (m.group(pat["file"]), int(m.group(pat["line"])), int(m.group(pat["column"])), m.group(pat["severity"]), m.group(pat["code"]))
    if got != (f, ln, col, sev, code):
        problems.append(f"matcher read {got} from: {line}")
for line in ["RESULT check: FAIL (2 errors, 0 warnings in 1 file) [syntax-checked]"]:
    if rx.match(line):
        problems.append(f"matcher must not read: {line}")
if len(sys.argv) > 1:
    import subprocess
    here = os.path.join(ROOT, "tests", "pinglyscript")
    for name, want in (("bad.lsl", 2), ("hud.lsl", 1)):
        out = subprocess.run([os.path.abspath(sys.argv[1]), "check", os.path.join(here, name)], capture_output=True, text=True,
                             timeout=120, env=dict(os.environ, QT_QPA_PLATFORM="offscreen")).stdout.replace("\r\n", "\n")
        hits = [m for m in (rx.match(l) for l in out.splitlines()) if m]
        if len(hits) != want or any(os.path.basename(m.group(1)) != name for m in hits):
            problems.append(f"real output of check {name}: matcher found {len(hits)} findings, wanted {want}")
for p in problems:
    print("FAIL:", p)
print("test_vscode_tasks:", "FAIL" if problems else "PASS")
sys.exit(1 if problems else 0)
