#!/usr/bin/env python3
"""The SL measure kit (tools/slmeasure/): the scripts pass pinglyscript check and their suites (logger, pong and HUD
with the coverage goal, the generated memory tests), the generated memory tests are current, and slm.py reads a chat
log (only the SLM lines are kept, nothing twice), reads a CSV file, refuses a folder inside this repository,
--push only to a folder on this PC or a GitHub repository that is not public,
compares the memory tests with the sandbox and writes a report.
Usage: test_slmeasure.py <path of pinglyscript>
Licensed under the GNU General Public License version 2 or later."""
import csv
import glob
import json
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KIT = os.path.join(ROOT, "tools", "slmeasure")
TOOL = os.path.abspath(sys.argv[1])
SLM = os.path.join(KIT, "slm.py")
problems = []


def want(cond, text):
    if not cond:
        problems.append(text)


def tool(*args, cwd):
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
    p = subprocess.run([TOOL, *args], capture_output=True, text=True, timeout=600, cwd=cwd, env=env)
    return p.returncode, p.stdout.replace("\r\n", "\n")


def slm(*args, stdin=None):
    p = subprocess.run([sys.executable, SLM, *args], input=stdin, capture_output=True, text=True, timeout=600)
    return p.returncode, p.stdout, p.stderr


def chat_of(test, folder):
    """The owner's chat of one sandbox run, written as a viewer's chat log, with a private line in between."""
    code, out = tool("run", "--test", test, "--json", cwd=folder)
    log = json.loads(out)["answer"]["log"]
    lines = []
    for i, e in enumerate(log):
        if e.get("type") == "owner_say":
            lines.append("[2026/12/14 03:%02d:%02d]  %s: %s" % (i // 60 % 60, i % 60, e.get("object", "x"), e["text"]))
            lines.append("[2026/12/14 03:%02d:%02d]  Someone: a private chat line that must not be kept" % (i // 60 % 60, i % 60))
    return "\n".join(lines) + "\n"


# 1. the generated memory tests are current
p = subprocess.run([sys.executable, os.path.join(KIT, "gen_memtests.py"), "--check"], capture_output=True, text=True)
want(p.returncode == 0, "gen_memtests.py --check:\n" + p.stdout + p.stderr)

with tempfile.TemporaryDirectory() as tmp:
    kit = os.path.join(tmp, "slmeasure")
    shutil.copytree(KIT, kit, ignore=shutil.ignore_patterns("__pycache__", ".pinglytest"))

    # 2. every script compiles; the hand-written ones without warnings
    code, out = tool("check", "slm_logger.lsl", "slm_pong.lsl", "slm_hud.lsl", cwd=kit)
    want(code == 0 and "0 errors, 0 warnings" in out, "pinglyscript check of the kit:\n" + out)
    code, out = tool("check", *sorted(os.path.basename(f) for f in glob.glob(os.path.join(kit, "memtests", "*.lsl"))),
                     cwd=os.path.join(kit, "memtests"))
    want(code == 0 and "RESULT check: PASS (0 errors" in out, "pinglyscript check of the memory tests:\n" + out[-2000:])

    # 3. the suites with their coverage goals (the mutation goal is run by hand: pinglyscript suite . --mutate)
    with open(os.path.join(KIT, "pinglysuite.json"), encoding="utf-8") as f:
        goals = json.load(f).get("coverage", {})
    want(goals.get("lines", 0) >= 70 and goals.get("mutation", 0) >= 80, "the kit's goals must follow the test method: %s" % goals)
    code, out = tool("suite", ".", "--no-store", cwd=kit)
    want(code == 0 and "RESULT suite: PASS" in out, "suite of the kit:\n" + out[-3000:])
    code, out = tool("suite", "memtests", "--no-store", cwd=kit)
    want(code == 0 and "RESULT suite: PASS" in out, "suite of the memory tests:\n" + out[-3000:])

    # 4. read a chat log into a store outside the repository
    store = os.path.join(tmp, "store")
    chat = chat_of("tests/logger_worn.pinglytest.json", kit)
    log_file = os.path.join(tmp, "chat.txt")
    with open(log_file, "w", encoding="utf-8") as f:
        f.write(chat)
    code, out, err = slm("read", log_file, "--store", store, "--date", "2026-12-14")
    want(code == 0 and "hud1:" in out, "slm.py read: %d %s %s" % (code, out, err))
    rows = list(csv.DictReader(open(os.path.join(store, "logs", "hud1.csv"), encoding="utf-8")))
    want(len(rows) >= 40, "too few rows read: %d" % len(rows))
    want({"B", "X", "T", "N", "S", "C"} <= {r["kind"] for r in rows}, "row kinds missing: %s" % sorted({r["kind"] for r in rows}))
    want(all(len(r) == 25 for r in rows), "a row does not have 25 columns")
    want([int(r["unix"]) for r in rows] == sorted(int(r["unix"]) for r in rows), "rows not in time order")
    raw = "".join(open(f, encoding="utf-8").read() for f in glob.glob(os.path.join(store, "raw", "*.txt")))
    want("private chat line" not in raw and "SLM|R|hud1|" in raw, "raw/ must hold only the SLM lines")
    mem = list(csv.DictReader(open(os.path.join(store, "memtests", "2026-12-14.csv"), encoding="utf-8")))
    want(any(m["name"] == "empty" and m["used"] == "5000" for m in mem), "the memory test line was not read: %s" % mem[:2])
    # the same chat again adds nothing
    code, out, err = slm("read", log_file, "--store", store, "--date", "2026-12-14")
    want(code == 0 and "hud1: 0 new rows" in out, "reading the same log twice must add nothing: %s %s" % (out, err))
    # a CSV file of rows
    csv_file = os.path.join(tmp, "cart7.csv")
    with open(csv_file, "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(rows[0].keys())
        for r in rows[:5]:
            w.writerow(list(r.values()))
    code, out, err = slm("read", csv_file, "--store", store, "--tag", "x")
    want(code == 0 and "hud1: 0 new rows" in out, "a CSV with a tag column goes to that tag: %s %s" % (out, err))
    # nothing without SLM lines, and never into the repository
    code, out, err = slm("read", "-", "--store", store, stdin="hello\n")
    want(code == 2 and "no SLM lines" in err, "an empty chat must fail: %d %s" % (code, err))
    code, out, err = slm("read", log_file, "--store", os.path.join(ROOT, "tools", "slmeasure", "data"))
    want(code == 2 and "inside the PinglyMotion repository" in err, "a store in the repository must be refused: %s" % err)
    want(not os.path.exists(os.path.join(KIT, "data")), "slm.py wrote into the repository")
    # --push goes only to a folder on this PC or a GitHub repository that is not public, checked before anything is written
    def git(cwd, *args):
        return subprocess.run(["git", "-C", cwd, *args], capture_output=True, text=True)
    pushed = os.path.join(tmp, "pushstore")
    bare = os.path.join(tmp, "bare.git")
    git(tmp, "init", "-q", "--bare", bare)
    git(tmp, "init", "-q", pushed)
    git(pushed, "config", "user.name", "t")
    git(pushed, "config", "user.email", "0+test@users.noreply.github.com")
    git(pushed, "remote", "add", "origin", bare)
    git(pushed, "commit", "-q", "--allow-empty", "-m", "start")
    git(pushed, "push", "-q", "-u", "origin", "HEAD")
    code, out, err = slm("read", log_file, "--store", pushed, "--push")
    want(code == 0 and "pushed" in out and git(bare, "log", "--oneline").stdout.strip(),
         "--push to a folder on this PC must work: %d %s %s" % (code, out, err))
    git(pushed, "remote", "set-url", "--push", "origin", "https://example.invalid/logs.git")
    before = (git(pushed, "rev-parse", "HEAD").stdout, sorted(os.listdir(os.path.join(pushed, "raw"))))
    code, out, err = slm("read", csv_file, "--store", pushed, "--tag", "y", "--push")
    want(code == 2 and "can only check a GitHub repository" in err, "--push to another host must be refused: %d %s" % (code, err))
    want((git(pushed, "rev-parse", "HEAD").stdout, sorted(os.listdir(os.path.join(pushed, "raw")))) == before,
         "a refused --push must write and commit nothing")
    sys.path.insert(0, kit)
    import slm as slm_module  # noqa: E402
    asked = []

    def fake(public):
        def answer(owner, name):
            asked.append((owner, name))
            if public is None:
                raise OSError("no network")
            return public
        return answer

    def refused(is_public):
        try:
            slm_module.check_push(pushed, is_public)
        except SystemExit as e:
            return e.code == 2
        return False
    for url in ("https://github.com/someone/logs.git", "git" + "@github.com:someone/logs.git"):  # (split: not an e-mail address)
        git(pushed, "remote", "set-url", "--push", "origin", url)
        want(refused(fake(True)), "--push to a public GitHub repository must be refused: %s" % url)
        want(refused(fake(None)), "--push must be refused when GitHub cannot be asked: %s" % url)
        want(not refused(fake(False)), "--push to a private GitHub repository must be allowed: %s" % url)
    want(asked and all(a == ("someone", "logs") for a in asked), "the wrong repository was checked: %s" % asked)
    git(pushed, "remote", "add", "second", "https://github.com/someone/public.git")
    git(pushed, "config", "remote.pushDefault", "second")
    asked.clear()
    want(refused(fake(True)) and asked == [("someone", "public")], "--push must check the remote git push uses: %s" % asked)
    for url in ("https://github.com.example.invalid/a/b", "https://github.com/a/..", "host:path", "//server/share/logs",
                "https://127.0.0.1:9#@github.com/a/b", "https://example.invalid?@github.com/a/b", "file://server/logs"):
        git(pushed, "remote", "set-url", "--push", "second", url)
        want(refused(fake(False)), "--push to %s must be refused" % url)
    git(pushed, "config", "remote.pushDefault", "--repo=second")
    want(refused(fake(False)), "a push remote that git would read as an option must be refused")

    # 5. the memory tests: their sandbox chat read, compared and reported
    mem_out = chat_of("memtests.pinglytest.json", os.path.join(kit, "memtests"))
    code, out, err = slm("read", "-", "--store", store, "--date", "2026-12-14", stdin=mem_out)
    want(code == 0 and "memory tests:" in out, "reading the memory tests: %s %s" % (out, err))
    code, out, err = slm("compare", "--store", store, "--pinglyscript", TOOL, "--date", "2026-12-14")
    want(code == 0 and "glob_int_50" in out, "slm.py compare: %d %s %s" % (code, out, err))
    fasit = os.path.join(store, "fasit", "memfasit-2026-12-14.json")
    if os.path.isfile(fasit):
        fa = json.load(open(fasit, encoding="utf-8"))
        t = fa["tests"].get("glob_int_50", {})
        want(t.get("sl", {}).get("runs") == 20 and t.get("delta_sandbox") is not None and t.get("family") == "glob_int",
             "the fasit for glob_int_50 is incomplete: %s" % t)
    else:
        problems.append("compare wrote no fasit file")
    code, out, err = slm("report", "--store", store, "--out", os.path.join(tmp, "report.md"))
    want(code == 0 and "Region crossings" in out and "Lag per region" in out and "Memory tests" in out,
         "slm.py report: %d %s %s" % (code, out[-1500:], err))

if problems:
    print("\n\n".join(problems))
    sys.exit(1)
print("SL measure kit: OK")
