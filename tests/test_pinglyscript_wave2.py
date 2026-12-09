#!/usr/bin/env python3
"""Wave 2 of the test platform (WP-08 tasks 36 to 39): repeat inputs and random text, chaos with a seed (run --chaos and
suite --chaos), the memory curve, contracts between scripts, the reset input, relay-check, stranger, the lint
listen-no-sender-check, what capabilities says was compared with Second Life, and the crawl's world snapshot. On the
w2_* files in tests/pinglyscript/ and crawl_menu.*.
Usage: test_pinglyscript_wave2.py <path of pinglyscript>
Licensed under the GNU General Public License version 2 or later."""
import json
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.abspath(sys.argv[1])
SRC = os.path.join(ROOT, "tests", "pinglyscript")
problems = []


def run(*args, cwd=SRC):
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
    p = subprocess.run([TOOL, *args], capture_output=True, text=True, timeout=300, cwd=cwd, env=env)
    return p.returncode, p.stdout.replace("\r\n", "\n").splitlines()


def run_json(*args, cwd=SRC):
    code, out = run(*args, "--json", cwd=cwd)
    try:
        return code, json.loads("\n".join(out))
    except ValueError:
        problems.append("not JSON from %s:\n%s" % (" ".join(args), "\n".join(out)))
        return code, {}


def want(cond, text):
    if not cond:
        problems.append(text)


def has(out, start, what):
    want(any(l.startswith(start) for l in out), "%s: no line starting %r in\n%s" % (what, start, "\n".join(out)))


# 1. repeat with random text, contracts and the memory curve (tasks 36 and 37)
code, out = run("run", "w2_grow.lsl", "--test", "w2_grow.json")
want(code == 1, "w2_grow: exit %d, expected 1 (broken contracts)" % code)
has(out, 'w2_grow.lsl: error contract-broken: At t=10 a link message 500 breaks contract "menu"', "contract-broken")
has(out, 'w2_grow.lsl: error contract-broken: 45 more messages broke contract "menu" (50 of 50 in all).', "contract summary")
has(out, 'w2_grow.lsl: error contract-unused: No message on channel 77 was sent in the run, but contract "never" says it must be.', "contract-unused")
has(out, 'w2_grow.json: warning memory-growing: Script "Script" in object "Object" grew from', "memory-growing")
has(out, "RESULT run: FAIL (0 of 0 expectations met, 7 errors) [simulated]", "result line")
code, data = run_json("run", "w2_grow.lsl", "--test", "w2_grow.json")
answer = data.get("answer", {})
curve = answer.get("memory_curve", [])
want(len(curve) == 1 and len(curve[0].get("memory", [])) == 13 and curve[0].get("growing") is True, "memory curve: 13 samples every 300 s expected: %s" % json.dumps(curve)[:300])
said = [e for e in answer.get("log", []) if e.get("type") == "message_linked" and e.get("num") == 500]
want(len(said) == 50, "repeat: 50 link messages expected, got %d" % len(said))
want(all(5 <= len(e["text"]) - 5 <= 30 for e in said), "random_text: every text 5 to 30 characters")
code2, again = run_json("run", "w2_grow.lsl", "--test", "w2_grow.json")
want([e["text"] for e in said] == [e["text"] for e in again.get("answer", {}).get("log", []) if e.get("type") == "message_linked" and e.get("num") == 500],
     "random_text with a seed must give the same texts every run")

# 2. chaos with a seed (task 36)
code, data = run_json("run", "w2_grow.lsl", "--test", "w2_chaos.json")
chaos = data.get("answer", {}).get("chaos", {})
want(chaos.get("seed") == 7 and [f["fault"] for f in chaos.get("faults", [])] == ["reset", "region_restart", "region_restart", "reset"],
     "chaos seed 7: %s" % json.dumps(chaos))
want(chaos.get("permissions") == 64 and chaos.get("replies") == 128, "chaos answers: %s" % json.dumps(chaos))
code, data = run_json("run", "w2_grow.lsl", "--test", "w2_chaos.json", "--chaos", "8")
want(data.get("answer", {}).get("chaos", {}).get("seed") == 8, "--chaos 8 must set the seed")
code, out = run("run", "w2_grow.lsl", "--test", "w2_chaos.json")
for line in ('LOG t=1.069 input input="reset" name="Owner"', 'LOG t=67.718 owner_say text="region restart"'):
    want(line in out, "chaos log: missing %r" % line)

# 3. the reset input (task 36)
with tempfile.TemporaryDirectory() as tmp:
    shutil.copy(os.path.join(SRC, "w2_grow.lsl"), os.path.join(tmp, "grow.lsl"))
    with open(os.path.join(tmp, "reset.json"), "w", encoding="utf-8") as f:
        json.dump({"seconds": 5, "inputs": [{"type": "reset", "at": 2}], "expect": [{"log": {"type": "reset"}}]}, f)
    code, out = run("run", "grow.lsl", "--test", "reset.json", cwd=tmp)
    want(code == 0 and 'LOG t=2.000 input input="reset" name="Owner"' in out, "reset input:\n" + "\n".join(out))

    # 4. suite --chaos: each test file runs again with seeds 1 to N; a failing seed is named with the command to rerun it
    shutil.copy(os.path.join(SRC, "w2_doorsafe.lsl"), os.path.join(tmp, "door.lsl"))
    os.remove(os.path.join(tmp, "grow.lsl"))
    os.remove(os.path.join(tmp, "reset.json"))
    with open(os.path.join(tmp, "door.pinglytest.json"), "w", encoding="utf-8") as f:
        json.dump({"inputs": [{"type": "chat", "channel": 5, "text": "lock", "at": 1}], "expect": [{"restriction": "detach"}]}, f)
    code, out = run("suite", ".", "--chaos", "3", "--no-store", cwd=tmp)
    want(code == 1, "suite --chaos: exit %d" % code)
    has(out, "FAIL run door.pinglytest.json (1 error, 0 warnings, 3 chaos seeds)", "suite --chaos case line")
    has(out, "door.pinglytest.json: error suite-chaos: The test fails with chaos seed 3 (1 of 3). Run it again with: pinglyscript run door.lsl --test door.pinglytest.json --chaos 3",
        "suite-chaos finding")
    code, data = run_json("suite", ".", "--chaos", "3", "--no-store", cwd=tmp)
    seeds = [c.get("chaos_seeds") for c in data.get("cases", []) if c.get("chaos_seeds")]
    want(data.get("chaos") == {"first_seed": 1, "times": 3} and seeds and [s["result"] for s in seeds[0]] == ["passed", "passed", "failed"],
         "suite --chaos --json: %s" % json.dumps(data.get("chaos")))

# 5. relay-check (task 37)
code, out = run("relay-check", "w2_relay_good.lsl")
want(code == 0 and out[-1] == "RESULT relay-check: PASS (0 errors, 0 warnings) [simulated]", "relay-check good:\n" + "\n".join(out))
code, out = run("relay-check", "w2_relay_bad.lsl")
want(code == 1 and out[-1] == "RESULT relay-check: FAIL (2 errors, 0 warnings) [simulated]", "relay-check bad:\n" + "\n".join(out))
has(out, "w2_relay_bad.lsl: error relay-ok-to-garbage:", "relay-ok-to-garbage")
has(out, "w2_relay_bad.lsl: error relay-wrong-target:", "relay-wrong-target")
has(out, "CHECK FAIL @sendim=n: The relay took a line meant for another avatar.", "relay CHECK line")

# 6. stranger (task 37): no check, a name check, a key check
code, out = run("stranger", "w2_door.lsl", "--test", "w2_door.json")
has(out, "w2_door.json: warning obeys-stranger: Everything the script did for the owner's inputs it also did when a stranger sent them (3:", "obeys-stranger")
code, out = run("stranger", "w2_doorname.lsl", "--test", "w2_door.json")
has(out, 'w2_door.json: warning obeys-name: When an object named "Owner"', "obeys-name")
code, out = run("stranger", "w2_doorsafe.lsl", "--test", "w2_door.json")
want(code == 0 and out[-1] == "RESULT stranger: PASS (0 errors, 0 warnings) [simulated]" and "STRANGER owner=1 actions, stranger=0 (0 the same)" in out,
     "stranger with a key check:\n" + "\n".join(out))

# 7. the lint listen-no-sender-check (task 37)
code, out = run("check", "w2_open.lsl")
has(out, "w2_open.lsl:3:3: warning listen-no-sender-check: The listen handler sends RLV commands (in lock) but never looks at who spoke", "lint")
code, out = run("check", "w2_doorsafe.lsl")
want(not any("listen-no-sender-check" in l for l in out), "a key check must not warn:\n" + "\n".join(out))

# 8. what was compared with Second Life (task 38)
code, data = run_json("capabilities")
v = data.get("verified_in_sl", {})
want(v.get("lsl_answers") == 69 and v.get("rlv_answers") == 37 and v.get("measured_by_others") == 92 and len(v.get("sources", [])) == 4,
     "verified_in_sl: %s" % json.dumps(v))
want(data.get("live_verified") is False, "live_verified stays false: a run of the user's own script is never checked in Second Life")
for c in ("relay-check", "stranger"):
    want(c in data.get("commands", []), "capabilities commands: no %s" % c)
for c in ("contract-broken", "memory-growing", "suite-chaos", "relay-wrong-target", "obeys-stranger", "obeys-name"):
    want(c in data.get("codes", []), "capabilities codes: no %s" % c)
want("listen-no-sender-check" in data.get("lint_ids", []), "capabilities lint ids: no listen-no-sender-check")
code, out = run("capabilities")
has(out, "Compared with Second Life: 69 LSL and 37 RLV answers recorded in Firestorm and Kokua", "capabilities text")
want(not any("Nothing is verified" in l for l in out), "the old text must be gone")

# 9. the crawl's world snapshot (task 39): the same result as fresh runs, and the answer says which was used
code, out = run("crawl", "crawl_menu.lsl", "--test", "crawl_menu.json")
has(out, "SNAPSHOT crawl: the world started once and each run began from a copy at t=", "snapshot used")
code, a = run_json("crawl", "crawl_menu.lsl", "--test", "crawl_menu.json")
with tempfile.TemporaryDirectory() as tmp:
    shutil.copy(os.path.join(SRC, "crawl_menu.lsl"), tmp)
    with open(os.path.join(SRC, "crawl_menu.json"), encoding="utf-8") as f:
        test = json.load(f)
    test["snapshot"] = False
    with open(os.path.join(tmp, "crawl_menu.json"), "w", encoding="utf-8") as f:
        json.dump(test, f)
    code, b = run_json("crawl", "crawl_menu.lsl", "--test", "crawl_menu.json", cwd=tmp)
    code, out = run("crawl", "crawl_menu.lsl", "--test", "crawl_menu.json", cwd=tmp)
    has(out, 'SNAPSHOT crawl: not used, the world started for every run: turned off ("snapshot": false)', "snapshot off")
want(a.get("snapshot", {}).get("used") is True and a["snapshot"].get("checked_runs") == 2, "snapshot answer: %s" % json.dumps(a.get("snapshot")))
for key in ("dialogs", "coverage", "runs", "complete"):
    want(a.get(key) == b.get(key), "crawl %s differs with and without the snapshot" % key)
want([f["code"] for f in a.get("findings", [])] == [f["code"] for f in b.get("findings", [])], "crawl findings differ with and without the snapshot")

if problems:
    print("\n\n".join(problems))
    sys.exit(1)
print("pinglyscript_wave2: ok")
