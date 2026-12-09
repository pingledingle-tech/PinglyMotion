#!/usr/bin/env python3
"""The Second Life comparison routine (WP-08 task 38): the recorder scripts in tools/firestorm/recorder/ pass their own
suite with the coverage goals of the test method (70 % lines, 80 % mutants), and tools/firestorm/chatlog_to_test.py turns
the recorder's chat into a test file that runs: from chat the sandbox wrote itself (a round trip), with "said"
expectations, and it refuses chat with an e-mail address, a web address or a key.
Usage: test_sl_recorder.py <path of pinglyscript>
Licensed under the GNU General Public License version 2 or later."""
import json
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.abspath(sys.argv[1])
RECORDER = os.path.join(ROOT, "tools", "firestorm", "recorder")
CONVERT = os.path.join(ROOT, "tools", "firestorm", "chatlog_to_test.py")
problems = []


def want(cond, text):
    if not cond:
        problems.append(text)


def tool(*args, cwd):
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
    p = subprocess.run([TOOL, *args], capture_output=True, text=True, timeout=300, cwd=cwd, env=env)
    return p.returncode, p.stdout.replace("\r\n", "\n")


def convert(chat, *args, cwd):
    p = subprocess.run([sys.executable, "-I", CONVERT, "-", *args], input=chat, capture_output=True, text=True, timeout=60, cwd=cwd)
    return p.returncode, p.stdout, p.stderr


with tempfile.TemporaryDirectory() as tmp:
    # 1. the recorder's own suite, with mutation testing (the goals are in its pinglysuite.json)
    folder = os.path.join(tmp, "recorder")
    shutil.copytree(RECORDER, folder)
    code, out = tool("suite", ".", "--mutate", "--no-store", cwd=folder)
    want(code == 0 and "RESULT suite: PASS" in out, "recorder suite --mutate:\n" + out)
    with open(os.path.join(RECORDER, "pinglysuite.json"), encoding="utf-8") as f:
        goals = json.load(f).get("coverage", {})
    want(goals.get("lines", 0) >= 70 and goals.get("mutation", 0) >= 80, "the recorder's goals must follow the test method: %s" % goals)
    code, out = tool("check", "pingly_recorder.lsl", "recorder_linker.lsl", "recorder_helper.lsl", cwd=folder)
    want(code == 0 and "0 errors, 0 warnings" in out, "pinglyscript check of the recorder scripts:\n" + out)

    # 2. a round trip: the sandbox runs the recorder, its chat becomes a test file, and that test file passes
    code, out = tool("run", "--test", "recorder_box.pinglytest.json", "--json", cwd=folder)
    log = json.loads(out).get("answer", {}).get("log", [])
    chat = "".join("[2026/12/09 18:00:%02d]  Box: %s\n" % (i % 60, e["text"]) for i, e in enumerate(log)
                   if e.get("type") == "owner_say" and e.get("text", "").startswith("PINGLYREC|"))
    want(chat.count("PINGLYREC|") >= 5, "the recorder said too little in the sandbox:\n" + chat)
    code, text, err = convert(chat, "--script", "pingly_recorder.lsl", "--script", "recorder_linker.lsl", "--object", "Box", "--date", "2026-12-09", cwd=folder)
    want(code == 0, "convert: exit %d %s" % (code, err))
    try:
        test = json.loads(text)
    except ValueError:
        test = {}
        problems.append("convert did not print JSON:\n" + text)
    want(len(test.get("inputs", [])) >= 3, "the converted test has too few inputs: %s" % text[:400])
    with open(os.path.join(folder, "roundtrip.json"), "w", encoding="utf-8") as f:
        json.dump(test, f)
    code, out = tool("run", "--test", "roundtrip.json", cwd=folder)
    want(code == 0 and "RESULT run: PASS" in out, "the converted test must pass in the sandbox it came from:\n" + out)

    # 3. a line the object said to the owner becomes a "said" expectation; other chat is left out and counted
    chat = ("[18:00] Box: PINGLYREC|0.0|start|Box\n[18:00] Box: PINGLYREC|1.0|touch|owner|0\n[18:00] Box: Hello owner\n"
            "[18:01] Someone: just talking\n[18:02] Box: PINGLYREC|2.0|chat|5|other|hi\n[18:03] Box: PINGLYREC|3.0|stop\n")
    code, text, err = convert(chat, "--object", "Box", "--date", "2026-12-09", cwd=tmp)
    test = json.loads(text) if code == 0 else {}
    want({"said": "Hello owner", "exact": True} in test.get("expect", []), "said expectation: %s" % text)
    types = [i.get("type") for i in test.get("inputs", [])]
    want(types == ["touch", "chat"], "inputs from the recorder lines: %s" % types)
    want(any(i.get("type") == "chat" and i.get("id") == "11111111-2222-4333-8444-555555555555" for i in test.get("inputs", [])),
         "a person who is not the owner becomes the avatar Visitor")

    # 4. chat with personal details is refused before anything is written
    for bad in ("someone" + "@" + "example.com", "https://example.com/x", "a2e76fcd-9360-4f6d-a924-0000000000ff"):
        chat = "[18:00] Box: PINGLYREC|0.0|start|Box\n[18:00] Box: PINGLYREC|1.0|chat|5|owner|%s\n" % bad
        out_file = os.path.join(tmp, "refused.json")
        code, text, err = convert(chat, "--out", out_file, cwd=tmp)
        want(code != 0 and not os.path.exists(out_file), "convert must refuse %r (exit %d)" % (bad, code))

if problems:
    print("\n\n".join(problems))
    sys.exit(1)
print("sl_recorder: ok")
