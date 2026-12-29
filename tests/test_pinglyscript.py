#!/usr/bin/env python3
"""The command-line tool pinglyscript (docs/SCRIPT_CLI.md): exact answers and exit codes for check, run
(with test files and expectations), rlv and scenario, on the small files in tests/pinglyscript/.
Usage: test_pinglyscript.py <path of pinglyscript>
Licensed under the GNU General Public License version 2 or later."""
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.abspath(sys.argv[1])
HERE = os.path.join(ROOT, "tests", "pinglyscript")
env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
problems = []
SIMULATION = "Simulation: a sandbox with a simulated clock, not Second Life. Test the final script in Second Life too."


def run(*args, stdin=None, cwd=HERE):
    p = subprocess.run([TOOL, *args], capture_output=True, text=True, timeout=120, env=env, cwd=cwd, input=stdin)
    return p.returncode, p.stdout.replace("\r\n", "\n")


def findings(out):
    """the lines that are not the run's log (LOG, END, MEMORY, RLV held, the simulation note)"""
    return [l for l in out.splitlines() if not l.startswith(("LOG ", "END ", "MEMORY ", "SCRIPTS ", "RLV held: ")) and l != SIMULATION]


def expect(name, args, code, lines, stdin=None, cwd=HERE):
    got_code, out = run(*args, stdin=stdin, cwd=cwd)
    got = findings(out)
    if got_code != code or got != lines:
        problems.append("%s: exit %d (wanted %d)\n  got:\n    %s\n  wanted:\n    %s"
                        % (name, got_code, code, "\n    ".join(got), "\n    ".join(lines)))
    return out


# ---- check ----
expect("check", ["check", "hud.lsl", "bad.lsl"], 1, [
    "hud.lsl:6:17: warning unused-local: The local variable unused is never used.",
    "bad.lsl:6:21: error compile: Cannot set the integer x to a string.",
    "bad.lsl:7:9: error compile: There is no function named llFoo.",
    "RESULT check: FAIL (2 errors, 1 warning in 2 files) [syntax-checked]",
])
expect("check warnings pass", ["check", "hud.lsl"], 0, [
    "hud.lsl:6:17: warning unused-local: The local variable unused is never used.",
    "RESULT check: PASS (0 errors, 1 warning in 1 file) [syntax-checked]",
])
expect("check --strict", ["check", "--strict", "hud.lsl"], 1, [
    "hud.lsl:6:17: warning unused-local: The local variable unused is never used.",
    "RESULT check: FAIL (0 errors, 1 warning in 1 file) [syntax-checked]",
])
expect("check stdin", ["check", "-"], 0, ["RESULT check: PASS (0 errors, 0 warnings in 1 file) [syntax-checked]"],
       stdin='default { state_entry() { llOwnerSay("hi"); } }\n')
expect("check missing file", ["check", "missing.lsl"], 1, [
    "missing.lsl: error file: There is no such file, or it cannot be read.",
    "RESULT check: FAIL (1 error, 0 warnings in 1 file) [syntax-checked]",
])
code, out = run("check", "--json", "hud.lsl", "bad.lsl")
data = json.loads(out)
if code != 1 or data["passed"] or data["errors"] != 2 or data["warnings"] != 1 or data["files"][0]["states"] != ["default", "free"] \
        or data["files"][1]["findings"][0] != {"file": "bad.lsl", "line": 6, "column": 21, "severity": "error", "code": "compile",
                                               "message": "Cannot set the integer x to a string."}:
    problems.append("check --json: wrong answer (exit %d):\n%s" % (code, out))

# ---- rlv ----
expect("rlv rlva", ["rlv", "lines.txt"], 1, [
    "lines.txt:3:2: error rlv-unknown: @detachh=n: unknown behaviour \"detachh\"",
    "lines.txt:4:4: warning rlv-option: @sendim:notauuid=n: \"notauuid\" is not a key or a distance. Use a key, or metres such as 20 or 5;20.",
    "lines.txt:5:1: error rlv-syntax: RLV text must start with \"@\"",
    "RESULT rlv (rlva): FAIL (2 errors, 1 warning in 1 file) [source-checked]",
])
expect("rlv plain rlv", ["rlv", "--mode", "rlv", "lines.txt"], 1, [
    "lines.txt:3:2: error rlv-unknown: @detachh=n: unknown behaviour \"detachh\"",
    "lines.txt:4:22: error rlv-param: @fly does not take =force",
    "lines.txt:5:1: error rlv-syntax: RLV text must start with \"@\"",
    "RESULT rlv (rlv): FAIL (3 errors, 0 warnings in 1 file) [source-checked]",
])
expect("rlv in a script", ["rlv", "rlvbad.lsl"], 1, [
    "rlvbad.lsl:5:20: error rlv-unknown: @sendimm=n: sendimm is not an RLV command. Did you mean sendim?",
    "rlvbad.lsl:6:20: error rlv-syntax: @fly=maybe: maybe is not valid. Use n, y or force.",
    "RESULT rlv (rlva): FAIL (2 errors, 0 warnings in 1 file) [source-checked]",
])
expect("rlv good script", ["rlv", "hud.lsl"], 0, ["RESULT rlv (rlva): PASS (0 errors, 0 warnings in 1 file) [source-checked]"])
expect("rlv stdin", ["rlv", "-"], 0, ["RESULT rlv (rlva): PASS (0 errors, 0 warnings in 1 file) [source-checked]"], stdin="@detach=n\n@clear\n")
code, out = run("rlv", "--json", "lines.txt")
data = json.loads(out)
if code != 1 or data["mode"] != "rlva" or data["lines"] != 5 or data["commands"] != 6 or [f["code"] for f in data["findings"]] != ["rlv-unknown", "rlv-option", "rlv-syntax"]:
    problems.append("rlv --json: wrong answer (exit %d):\n%s" % (code, out))

# ---- run ----
out = expect("run with every expect key", ["run", "hud.lsl", "--test", "hud.json"], 0, [
    "EXPECT ok expect 1 {\"said\":\"Ready\"}",
    "EXPECT ok expect 2 {\"exact\":true,\"said\":\"Free now\"}",
    "EXPECT ok expect 3 {\"not_said\":\"error\"}",
    "EXPECT ok expect 4 {\"log\":{\"buttons\":[\"Lock\"],\"type\":\"dialog\"}}",
    "EXPECT ok expect 5 {\"dialog_buttons\":[\"Lock\",\"Unlock\"]}",
    "EXPECT ok expect 6 {\"linkset_data\":{\"mode\":\"locked\"}}",
    "EXPECT ok expect 7 {\"state\":\"free\"}",
    "EXPECT ok expect 8 {\"no_restriction\":\"detach\"}",
    "EXPECT ok expect 9 {\"listens\":0}",
    "EXPECT ok expect 10 {\"no_errors\":true}",
    "RESULT run: PASS (10 of 10 expectations met, 0 errors) [simulated]",
])
for line in [SIMULATION, "LOG t=0.000 owner_say text=\"Ready\"", "LOG t=2.000 state name=\"free\"",
             "END time=5.000 stopped=false state=free timer=0 listens=0"]:
    if line not in out.splitlines():
        problems.append("run: no line %r in:\n%s" % (line, out))
expect("run with failing expectations", ["run", "hud.lsl", "--test", "hud_fail.json"], 1, [
    "EXPECT ok expect 1 {\"said\":\"Ready\"}",
    "EXPECT ok expect 2 {\"restriction\":\"detach\"}",
    "hud_fail.json: error expect-failed: expect 3 {\"state\":\"free\"}: the state is \"default\", not \"free\".",
    "hud_fail.json: error expect-failed: expect 4 {\"said\":\"Goodbye\"}: no chat line containing \"Goodbye\".",
    "hud_fail.json: error test-file: expect 5 {\"colour\":\"red\"}: unknown key \"colour\". Keys: said, not_said, exact, log, no_log, "
    "state, stopped, timer, listens, restriction, no_restriction, avatar, linkset_data, object, dialog_buttons, no_errors, max_memory, no_memory_warning, balance, note, owner, inventory.",
    "RESULT run: FAIL (2 of 5 expectations met, 3 errors) [simulated]",
])
# the memory report: the most memory a script used at any time (estimated code plus values), a warning near the limit
out = expect("run memory report", ["run", "memory.lsl", "--test", "memory.json"], 0, [
    "EXPECT ok expect 1 {\"said\":\"done\"}",
    "EXPECT ok expect 2 {\"max_memory\":62000}",
    "EXPECT ok expect 3 {\"no_errors\":true}",
    "memory.lsl: warning memory-near-limit: Script: about 60240 of 65536 bytes (92 percent) at its highest: close to the limit, so a little more "
    "in Second Life (a rough estimate, within 5 percentage points in the eight scripts measured in Second Life) can stop it with a Stack-Heap Collision.",
    "RESULT run: PASS (3 of 3 expectations met, 0 errors) [simulated]",
])
# 17 Dec 2026 measure log: llGetSPMaxMemory is above llGetUsedMemory for 15 seconds after an arrival (SL timing only)
for name, arrived in (("arrival_peak.json", "1"), ("arrival_peak_plain.json", "0")):
    expect("run arrival peak " + name, ["run", "arrival_peak.lsl", "--test", name], 0, [
        "EXPECT ok expect 1 {\"said\":\"start 0\"}",
        "EXPECT ok expect 2 {\"said\":\"arrived %s\"}" % arrived,
        "EXPECT ok expect 3 {\"said\":\"later 0\"}",
        "EXPECT ok expect 4 {\"no_errors\":true}",
        "RESULT run: PASS (4 of 4 expectations met, 0 errors) [simulated]",
    ])

line = "MEMORY Script peak=60240 limit=65536 percent=92 code=4208 values=56032 (an estimate, within 5 percentage points in the eight scripts measured in Second Life)"
if line not in out.splitlines():
    problems.append("run memory report: no line %r in:\n%s" % (line, out))
expect("run memory expectations that fail", ["run", "memory.lsl", "--test", "memory_fail.json"], 1, [
    "memory.lsl: warning memory-near-limit: Script: about 60240 of 65536 bytes (92 percent) at its highest: close to the limit, so a little more "
    "in Second Life (a rough estimate, within 5 percentage points in the eight scripts measured in Second Life) can stop it with a Stack-Heap Collision.",
    "memory_fail.json: error expect-failed: expect 1 {\"max_memory\":50000}: Script reached about 60240 bytes of memory, more than 50000.",
    "memory_fail.json: error expect-failed: expect 2 {\"no_memory_warning\":true}: Script came close to its memory limit (about 60240 of 65536 bytes "
    "(92 percent) at its highest: close to the limit, so a little more in Second Life (a rough estimate, within 5 percentage points in the eight scripts measured in Second Life) "
    "can stop it with a Stack-Heap Collision).",
    "memory_fail.json: error test-file: expect 3 {\"max_memory\":0}: \"max_memory\" must be a whole number of bytes, for example 52000.",
    "RESULT run: FAIL (0 of 3 expectations met, 3 errors) [simulated]",
])
expect("run two objects from files", ["run", "--test", "pair.json"], 0, [
    "EXPECT ok expect 1 {\"log\":{\"object\":\"cuffs\",\"text\":\"locked\",\"type\":\"owner_say\"}}",
    "EXPECT ok expect 2 {\"restriction\":\"detach\"}",
    "RESULT run: PASS (2 of 2 expectations met, 0 errors) [simulated]",
])
expect("run: rez, take and rez again (WP-09)", ["run", "--test", "rez.json"], 0, [
    "EXPECT ok expect 1 {\"said\":\"carrot SN-101 kind carrot rez 1 param 101\"}",
    "EXPECT ok expect 2 {\"said\":\"derez 1\"}",
    "EXPECT ok expect 3 {\"said\":\"items 2\"}",
    "EXPECT ok expect 4 {\"said\":\"carrot SN-101 kind carrot rez 2 param 5\"}",
    "EXPECT ok expect 5 {\"said\":\"carrot SN-101 kind carrot rez 3 param 0\"}",
    "EXPECT ok expect 6 {\"log\":{\"item\":\"Carrot 1\",\"object\":\"Carrot\",\"to\":\"Station\",\"type\":\"take\"}}",
    "EXPECT ok expect 7 {\"log\":{\"object\":\"Carrot\",\"to\":\"owner\",\"type\":\"take\"}}",
    "EXPECT ok expect 8 {\"log\":{\"by\":\"owner\",\"object\":\"Carrot\",\"state\":\"kept\",\"type\":\"rezzed\"}}",
    "EXPECT ok expect 9 {\"log\":{\"object\":\"Carrot\",\"type\":\"die\"}}",
    "EXPECT ok expect 10 {\"no_errors\":true}",
    "RESULT run: PASS (10 of 10 expectations met, 0 errors) [simulated]",
])
# 20 Dec 2026: two objects with the same name at once (rezzed copies); a test file may not list two with one name
expect("run: two objects with the same name (two Worker Buckets)", ["run", "--test", "same_name.json"], 0, [
    "EXPECT ok expect 1 {\"said\":\"Rezzed Worker Bucket c0ffee00\"}",
    "EXPECT ok expect 2 {\"said\":\"Heard 2 objects named Worker Bucket; different keys: yes\"}",
    "EXPECT ok expect 3 {\"said\":\"Sensor found 2, named Worker Bucket: 2\"}",
    "EXPECT ok expect 4 {\"not_said\":\"Key mismatch\"}",
    "EXPECT ok expect 5 {\"not_said\":\"Heard 1\"}",
    "EXPECT ok expect 6 {\"log\":{\"item\":\"Worker Bucket\",\"object\":\"Worker Bucket 2\",\"type\":\"rezzed\"}}",
    "EXPECT ok expect 7 {\"no_errors\":true}",
    "RESULT run: PASS (7 of 7 expectations met, 0 errors) [simulated]",
])
# 29 Dec 2026: a test file may list two objects with one name (two worn buckets); the second is "<name> 2" in the log and the inputs
out = expect("run: a test file with two objects of one name", ["run", "--test", "same_name_listed.json"], 0, [
    "EXPECT ok expect 1 {\"said\":\"Heard 2 objects named Worker Bucket; different keys: yes\"}",
    "EXPECT ok expect 2 {\"log\":{\"object\":\"Worker Bucket\",\"text\":\"first touched\",\"type\":\"owner_say\"}}",
    "EXPECT ok expect 3 {\"log\":{\"object\":\"Worker Bucket 2\",\"text\":\"second touched\",\"type\":\"owner_say\"}}",
    "EXPECT ok expect 4 {\"log\":{\"object\":\"Worker Bucket 2\",\"text\":\"different generated key: 1\",\"type\":\"owner_say\"}}",
    "EXPECT ok expect 5 {\"no_errors\":true}",
    "RESULT run: PASS (5 of 5 expectations met, 0 errors) [simulated]",
])
for line in ("SCRIPTS Counter count=2 reserved=81920 (each script reserves its whole limit; llSetMemoryLimit lowers it)",
             "SCRIPTS Worker Bucket 2 count=2 reserved=131072 (each script reserves its whole limit; llSetMemoryLimit lowers it)"):
    if line not in out.splitlines():
        problems.append("run: no line %r in:\n%s" % (line, out))
# 29 Dec 2026: an ordinary busy region (89 percent) and the worst one measured in Second Life (21): llGetRegionFPS stays 45, the scripts wait
expect("run: a busy region", ["run", "busy_region.lsl", "--test", "busy_region.json"], 0, [
    "EXPECT ok expect 1 {\"said\":\"scripts run 89 percent at 45 fps\"}",
    "EXPECT ok expect 2 {\"said\":\"quick job\"}",
    "EXPECT ok expect 3 {\"no_errors\":true}",
    "RESULT run: PASS (3 of 3 expectations met, 0 errors) [simulated]",
])
expect("run: the worst region measured", ["run", "busy_region.lsl", "--test", "overloaded_region.json"], 0, [
    "EXPECT ok expect 1 {\"said\":\"scripts run 21 percent at 45 fps\"}",
    "EXPECT ok expect 2 {\"said\":\"slow job\"}",
    "EXPECT ok expect 3 {\"no_errors\":true}",
    "RESULT run: PASS (3 of 3 expectations met, 0 errors) [simulated]",
])
# WP-09 parts 3 and 4: copy, give to a second avatar, a real owner change, and a buyer station that refuses a serial twice
expect("run: copy and give with a new owner (WP-09 parts 3 and 4)", ["run", "--test", "give.json"], 0, [
    "EXPECT ok expect 1 {\"said\":\"carrot SN-1 rez 1 owner Owner\"}",
    "EXPECT ok expect 2 {\"said\":\"carrot SN-1 rez 2 owner Owner\"}",
    "EXPECT ok expect 3 {\"log\":{\"from\":\"Carrot\",\"type\":\"copied\"}}",
    "EXPECT ok expect 4 {\"said\":\"carrot SN-1 rez 1 owner Buyer\"}",
    "EXPECT ok expect 5 {\"said\":\"new owner Buyer copy 0\"}",
    "EXPECT ok expect 6 {\"said\":\"accepted SN-1 from Buyer\"}",
    "EXPECT ok expect 7 {\"said\":\"refused SN-1 from Owner\"}",
    "EXPECT ok expect 8 {\"object\":\"Carrot 4\",\"owner\":\"Buyer\"}",
    "EXPECT ok expect 9 {\"object\":\"Carrot\",\"owner\":\"Owner\"}",
    "EXPECT ok expect 10 {\"avatar\":\"Owner\",\"inventory\":\"Carrot\"}",
    "EXPECT ok expect 11 {\"no_errors\":true}",
    "RESULT run: PASS (11 of 11 expectations met, 0 errors) [simulated]",
])
# WP-14: two avatars with their own RLV viewers, a script that sits without running, Linkset Data from the start, log_types
expect("run: two avatars with their own RLV viewers (WP-14)", ["run", "--test", "wp14_two_viewers.json"], 0, [
    "EXPECT ok expect 1 {\"restriction\":\"sendchat\"}",
    "EXPECT ok expect 2 {\"no_restriction\":\"touchall\"}",
    "EXPECT ok expect 3 {\"avatar\":\"Bob\",\"restriction\":\"touchall\"}",
    "EXPECT ok expect 4 {\"avatar\":\"bob-key\",\"no_restriction\":\"sendchat\"}",
    "EXPECT ok expect 5 {\"said\":\"heard Bob: from Bob\"}",
    "EXPECT ok expect 6 {\"not_said\":\"from the owner\"}",
    "EXPECT ok expect 7 {\"log\":{\"blocked\":\"touchall\",\"input\":\"touch\",\"type\":\"input\"}}",
    "EXPECT ok expect 8 {\"said\":\"touched by\"}",
    "EXPECT ok expect 9 {\"no_errors\":true}",
    "RESULT run: PASS (9 of 9 expectations met, 0 errors) [simulated]",
])
expect("run: a script that sits without running (WP-14)", ["run", "--test", "wp14_dormant.json"], 0, [
    "EXPECT ok expect 1 {\"log\":{\"object\":\"Box\",\"text\":\"updater running\",\"type\":\"owner_say\"}}",
    "EXPECT ok expect 2 {\"no_log\":{\"object\":\"Quiet box\",\"type\":\"owner_say\"}}",
    "EXPECT ok expect 3 {\"no_errors\":true}",
    "RESULT run: PASS (3 of 3 expectations met, 0 errors) [simulated]",
])
expect("run: Linkset Data from the start (WP-14)", ["run", "--test", "wp14_linkset_start.json"], 0, [
    "EXPECT ok expect 1 {\"exact\":true,\"said\":\"primary aaaa-1111\"}",
    "EXPECT ok expect 2 {\"exact\":true,\"said\":\"boxes [\\\"box-1\\\",\\\"box-2\\\"]\"}",
    "EXPECT ok expect 3 {\"not_said\":\"event\"}",
    "EXPECT ok expect 4 {\"linkset_data\":{\"Primary Owner\":\"aaaa-1111\"},\"object\":\"Updater box\"}",
    "EXPECT ok expect 5 {\"no_errors\":true}",
    "RESULT run: PASS (5 of 5 expectations met, 0 errors) [simulated]",
])
code, out = run("run", "--test", "wp14_log_types.json")
logs = [l for l in out.splitlines() if l.startswith("LOG ")]
if code != 0 or len(logs) != 3 or not logs[2].startswith("LOG (2 entries of other types left out by log_types)") or any("type" in l and "owner_say" not in l for l in logs[:2]):
    problems.append("run with log_types: wanted exit 0, two owner_say lines and the left-out line (exit %d):\n%s" % (code, "\n".join(logs)))
code, out = run("run", "--json", "--test", "wp14_log_types.json")
answer = json.loads(out).get("answer", {})
if [e.get("type") for e in answer.get("log", [])] != ["owner_say", "owner_say"] or answer.get("log_left_out") != 2:
    problems.append("run --json with log_types: wanted only owner_say entries and log_left_out 2:\n%s" % out[:1500])
# issues 647, 648 and 650 (Pingle-Works reports, 30 Nov): an empty text box answer, a lost dialog press fails the
# run unless a log expectation asks for the rejection, and rlv in a test file only shortens the --json answer
expect("run: an empty text box answer", ["run", "issue647_textbox.lsl", "--test", "issue647_textbox.json"], 0, [
    'EXPECT ok expect 1 {"log":{"input":"textbox","text":"","type":"input"}}',
    'EXPECT ok expect 2 {"exact":true,"said":"Kept Pony"}',
    'EXPECT ok expect 3 {"no_errors":true}',
    "RESULT run: PASS (3 of 3 expectations met, 0 errors) [simulated]",
])
expect("run: a text box answer without text", ["run", "issue647_textbox.lsl", "--test", "-"], 1, [
    '<stdin>: error run: Input 1: a text box answer needs "text": what the avatar types into the object\'s newest llTextBox ("" submits an empty box).',
    "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
], stdin='{"seconds": 2, "inputs": [{"at": 1, "type": "textbox"}]}')
expect("run: lost dialog and text box presses fail", ["run", "--test", "issue648_lost_press.json"], 1, [
    'issue648_lost_press.json: error input-rejected: The dialog input at t=1 for "Owner" was rejected: The object has not shown a dialog, so there is no button to press. If the test wants this, add the expectation {"log": {"type": "input", "error": "..."}}.',
    'issue648_lost_press.json: error input-rejected: The textbox input at t=2 for "Owner" was rejected: The object has not shown a text box (llTextBox), so there is nothing to answer. If the test wants this, add the expectation {"log": {"type": "input", "error": "..."}}.',
    'issue648_lost_press.json: error expect-failed: expect 1 {"no_errors":true}: the dialog input at t=1 was rejected: The object has not shown a dialog, so there is no button to press; the textbox input at t=2 was rejected: The object has not shown a text box (llTextBox), so there is nothing to answer.',
    "RESULT run: FAIL (0 of 1 expectations met, 3 errors) [simulated]",
])
expect("run: a rejection the test asks for", ["run", "--test", "issue648_expected_rejection.json"], 0, [
    'EXPECT ok expect 1 {"log":{"error":"has not shown a dialog","input":"dialog","type":"input"}}',
    'EXPECT ok expect 2 {"said":"Pressed Close"}',
    'EXPECT ok expect 3 {"not_said":"Pressed Lock"}',
    'EXPECT ok expect 4 {"no_errors":true}',
    "RESULT run: PASS (4 of 4 expectations met, 0 errors) [simulated]",
])
# ---- job 3 of the 6 Dec script checker list: Second Life's forced delays ----
expect("run: forced delays", ["run", "forced_delay.lsl", "--test", "forced_delay.json"], 0, [
    'EXPECT ok expect 1 {"log":{"forced":"llInstantMessage","seconds":2,"type":"sleep"}}',
    'EXPECT ok expect 2 {"log":{"forced":"llSetPos","seconds":0.2,"type":"sleep"}}',
    'EXPECT ok expect 3 {"said":"Done after 3.2"}',
    'EXPECT ok expect 4 {"no_errors":true}',
    "RESULT run: PASS (4 of 4 expectations met, 0 errors) [simulated]",
])
# ---- 15 Dec 2026: time like a real region (late timers, dips, a region crossing) ----
expect("run: the timing option and a region crossing", ["run", "sl_timing.lsl", "--test", "sl_timing.json"], 0, [
    'EXPECT ok expect 1 {"log":{"input":"cross","region":"East Side","type":"input"}}',
    'EXPECT ok expect 2 {"said":"Now in East Side"}',
    'EXPECT ok expect 3 {"no_log":{"text":"Now in Sandbox","type":"owner_say"},"note":"only a region change is a crossing"}',
    'EXPECT ok expect 4 {"log":{"t":79.008,"text":"Region is slow: 37 fps","type":"owner_say"},"note":"the first tick of a dip warns"}',
    'EXPECT ok expect 5 {"no_log":{"t":80.014,"type":"owner_say"},"note":"the second tick of the same dip does not warn again"}',
    'EXPECT ok expect 6 {"log":{"t":161.003,"text":"Region is slow: 37 fps","type":"owner_say"}}',
    'EXPECT ok expect 7 {"no_log":{"text":"Region is slow: 45 fps","type":"owner_say"},"note":"a healthy region never warns"}',
    'EXPECT ok expect 8 {"said":"Late ticks: 9"}',
    'EXPECT ok expect 9 {"no_errors":true}',
    "RESULT run: PASS (9 of 9 expectations met, 0 errors) [simulated]",
])
# ---- 18 Dec 2026, the owner's third chat log: relog, attach-logout, names after a login, channel and land ----
expect("run: a locked cuff after a relog (false alarm, no name)", ["run", "--test", "relog_cuff.json"], 0, [
    'EXPECT ok expect 1 {"log":{"input":"relog","type":"input","worn":1}}',
    'EXPECT ok expect 2 {"log":{"t":10,"text":"Your sub removed the cuff while locked.","type":"instant_message"},"note":"the false alarm: the owner only logged out"}',
    'EXPECT ok expect 3 {"exact":true,"note":"the name is not known yet right after the login","said":"Focusing on "}',
    'EXPECT ok expect 4 {"no_errors":true}',
    'RESULT run: PASS (4 of 4 expectations met, 0 errors) [simulated]',
])
expect("run: the same cuff done right after a relog", ["run", "--test", "relog_cuff_safe.json"], 0, [
    'EXPECT ok expect 1 {"log":{"input":"relog","type":"input","worn":1}}',
    'EXPECT ok expect 2 {"log":{"input":"relog_login","t":30,"type":"input"}}',
    'EXPECT ok expect 3 {"no_log":{"t":10,"type":"instant_message"},"note":"a logout is not a removal: no false alarm to the key holder"}',
    'EXPECT ok expect 4 {"log":{"t":30,"text":"Focusing on Key Holder","type":"owner_say"},"note":"the name is there although the login was just now"}',
    'EXPECT ok expect 5 {"log":{"t":45,"text":"Your sub removed the cuff while locked.","type":"instant_message"},"note":"a real removal while the wearer is there still warns the key holder"}',
    'EXPECT ok expect 6 {"no_errors":true}',
    'RESULT run: PASS (6 of 6 expectations met, 0 errors) [simulated]',
])
expect("run: the owner logged out and just logged in", ["run", "relog_presence.lsl", "--test", "relog_presence.json"], 0, [
    'EXPECT ok expect 1 {"note":"before the logout","said":"t=5 size=<0.45000, 0.60000, 1.80000> name=[Owner]"}',
    'EXPECT ok expect 2 {"exact":true,"note":"logged out: not in the region","said":"t=10 size=<0.00000, 0.00000, 0.00000> name=[] display=[] user=[] agents=0 info=0"}',
    'EXPECT ok expect 3 {"note":"just after the login: here, but no names yet","said":"t=25 size=<0.45000, 0.60000, 1.80000> name=[] display=[] user=[] agents=1"}',
    'EXPECT ok expect 4 {"said":"t=30 size=<0.45000, 0.60000, 1.80000> name=[Owner] display=[Owner] user=[owner] agents=1"}',
    'EXPECT ok expect 5 {"no_errors":true}',
    'RESULT run: PASS (5 of 5 expectations met, 0 errors) [simulated]',
])
expect("run: the Luau channel and an estate region", ["run", "region_channel.lsl", "--test", "region_luau.json"], 0, [
    'EXPECT ok expect 1 {"exact":true,"said":"Luau 2026-12-10.48634407012"}',
    'EXPECT ok expect 2 {"said":"SLua runs here"}',
    'EXPECT ok expect 3 {"exact":true,"said":"Estate / Full Region 30k, 110 avatars, 30000 prims, estate Sandbox Estate"}',
    'EXPECT ok expect 4 {"no_errors":true}',
    'RESULT run: PASS (4 of 4 expectations met, 0 errors) [simulated]',
])
expect("run: a mainland region on an RC channel", ["run", "region_channel.lsl", "--test", "region_mainland.json"], 0, [
    'EXPECT ok expect 1 {"exact":true,"said":"RC Magnum 2026-11-24.45447161591"}',
    'EXPECT ok expect 2 {"not_said":"SLua runs here"}',
    'EXPECT ok expect 3 {"exact":true,"said":"Mainland / Full Region, 44 avatars, 22500 prims, estate mainland"}',
    'EXPECT ok expect 4 {"no_errors":true}',
    'RESULT run: PASS (4 of 4 expectations met, 0 errors) [simulated]',
])
# 19 Dec 2026: several parcels (a 32 m grid misses the 512 m2 kiosk), a Full Region of 20000 or 30000, a sensor of 32
expect("run: a parcel survey with four parcels", ["run", "parcel_survey.lsl", "--test", "parcel_survey.json"], 0, [
    'EXPECT ok expect 1 {"exact":true,"said":"sensor: 32"}',
    'EXPECT ok expect 2 {"exact":true,"said":"grid 32 m, 64 points: 3 parcels, 18750 of 20000 land impact"}',
    'EXPECT ok expect 3 {"exact":true,"said":"not found: 1250 land impact"}',
    'EXPECT ok expect 4 {"exact":true,"said":"grid 8 m, 1024 points: 4 parcels, 18906 of 20000 land impact"}',
    'EXPECT ok expect 5 {"exact":true,"said":"not found: 1094 land impact"}',
    'EXPECT ok expect 6 {"no_errors":true}',
    'RESULT run: PASS (6 of 6 expectations met, 0 errors) [simulated]',
])
expect("run: a parcel survey of a whole Full Region 30k", ["run", "parcel_survey.lsl", "--test", "parcel_survey_whole.json"], 0, [
    'EXPECT ok expect 1 {"exact":true,"said":"sensor: 1"}',
    'EXPECT ok expect 2 {"exact":true,"said":"grid 32 m, 64 points: 1 parcels, 30000 of 30000 land impact"}',
    'EXPECT ok expect 3 {"not_said":"not found"}',
    'EXPECT ok expect 4 {"no_errors":true}',
    'RESULT run: PASS (4 of 4 expectations met, 0 errors) [simulated]',
])
expect("run: an estate's own avatar limit on RC BlueSteel", ["run", "region_channel.lsl", "--test", "region_estate_limit.json"], 0, [
    'EXPECT ok expect 1 {"exact":true,"said":"RC BlueSteel 2026-11-24.45447161591"}',
    'EXPECT ok expect 2 {"not_said":"SLua runs here"}',
    'EXPECT ok expect 3 {"exact":true,"said":"Estate / Full Region 30k, 50 avatars, 30000 prims, estate Sandbox Estate"}',
    'EXPECT ok expect 4 {"no_errors":true}',
    'RESULT run: PASS (4 of 4 expectations met, 0 errors) [simulated]',
])
expect("run: relog fields only for relog", ["run", "region_channel.lsl", "--test", "relog_bad.json"], 1, [
    'relog_bad.json: error run: Input 1: "offline" is only for relog (the owner logs out and in again).',
    'RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]',
])
expect("check: attach-logout (a locked cuff that cannot tell a logout from a detach)", ["check", "relog_cuff.lsl", "relog_cuff_safe.lsl"], 0, [
    'relog_cuff.lsl:12:5: warning attach-logout: When the object is taken off, the attach handler calls llInstantMessage, but it never checks whether the wearer is still in the region. attach(NULL_KEY) can also come at a logout, and an unfinished detach event finishes at the next login, so a locked restraint may tell its key holder "removed while locked" after a relog. Check llGetAgentSize(llGetOwner()) != ZERO_VECTOR first, or remember the lock and decide at the next attach.',
    'RESULT check: PASS (0 errors, 1 warning in 2 files) [syntax-checked]',
])
# ---- lint list of 19 Dec 2026 (lsl-lsp comparison, plan S5): thrown-away answers, old and god-mode calls, empty blocks, idle helpers ----
expect("check: must-use-result, deprecated, god-mode, empty-if-body and script-economy", ["check", "lint_new_checks.lsl", "lint_idle_helper.lsl"], 0, [
    'lint_new_checks.lsl:6:9: warning must-use-result: llListInsertList only gives back a new value and changes nothing, so the call does nothing when the answer is thrown away. Put the result in a variable: x = llListInsertList(...);',
    'lint_new_checks.lsl:7:9: warning deprecated: llSetLinkPrimitiveParams is deprecated in Second Life; use llSetLinkPrimitiveParamsFast instead.',
    'lint_new_checks.lsl:8:9: warning god-mode: llSetObjectPermMask works only for a Linden or a god: in a normal region the call does nothing (the script still compiles).',
    'lint_new_checks.lsl:9:42: warning empty-if-body: The if has an empty block: nothing happens when the condition is true.',
    "lint_idle_helper.lsl:3:5: warning script-economy: This script only waits for link messages from another script. Every script uses one of the region's script slots: if the object holds several scripts like this, merge them into the script that sends the messages.",
    'RESULT check: PASS (0 errors, 5 warnings in 2 files) [syntax-checked]',
])
# ---- item 6 of the 6 Dec script checker list: a test sets who made the object ----
expect("run: the object's creator from the test file", ["run", "creator_guard.lsl", "--test", "creator_set.json"], 0, [
    'EXPECT ok expect 1 {"said":"Genuine, serial ready"}',
    'EXPECT ok expect 2 {"no_errors":true}',
    "RESULT run: PASS (2 of 2 expectations met, 0 errors) [simulated]",
])
expect("run: without creator the owner made the object", ["run", "creator_guard.lsl", "--test", "creator_default.json"], 0, [
    'EXPECT ok expect 1 {"said":"Not genuine: made by a2e76fcd-9360-4f6d-a924-000000000001"}',
    'EXPECT ok expect 2 {"no_errors":true}',
    "RESULT run: PASS (2 of 2 expectations met, 0 errors) [simulated]",
])
# ---- sandbox gap item 3 (8 Dec 2026): a run stops at its seconds; scripts have their object's permissions ----
out = expect("run: the run stops at its seconds", ["run", "run_end.lsl", "--test", "run_end.json"], 0, [
    'EXPECT ok expect 1 {"said":"menu 11"}',
    'EXPECT ok expect 2 {"not_said":"menu 12"}',
    'EXPECT ok expect 3 {"no_errors":true}',
    "RESULT run: PASS (3 of 3 expectations met, 0 errors) [simulated]",
])
# the last menu started at t=20 and its llDialog second ends at 21; 29 touches wait (before 8 Dec the log ran on to t=50)
if "END time=21.000 stopped=false state=default timer=0 listens=0 waiting=29" not in out.splitlines():
    problems.append("run_end: wrong END line:\n" + out[-400:])
expect("run: a full-permission object and its script", ["run", "perms_full.lsl", "--test", "perms_full.json"], 0, [
    'EXPECT ok expect 1 {"said":"check done"}',
    'EXPECT ok expect 2 {"not_said":"not mod/copy/trans"}',
    'EXPECT ok expect 3 {"not_said":"cannot modify"}',
    'EXPECT ok expect 4 {"no_errors":true}',
    "RESULT run: PASS (4 of 4 expectations met, 0 errors) [simulated]",
])
expect("run: without permissions the next owner may only transfer", ["run", "perms_full.lsl", "--test", "perms_default.json"], 0, [
    'EXPECT ok expect 1 {"said":"next owner cannot modify the object"}',
    'EXPECT ok expect 2 {"said":"next owner script not mod/copy/trans"}',
    'EXPECT ok expect 3 {"no_errors":true}',
    "RESULT run: PASS (3 of 3 expectations met, 0 errors) [simulated]",
])
expect("run: a script with its own permissions", ["run", "--test", "perms_scripts.json"], 0, [
    'EXPECT ok expect 1 {"said":"check done"}',
    'EXPECT ok expect 2 {"not_said":"cannot modify"}',
    'EXPECT ok expect 3 {"said":"next owner script not mod/copy/trans"}',
    'EXPECT ok expect 4 {"no_errors":true}',
    "RESULT run: PASS (4 of 4 expectations met, 0 errors) [simulated]",
])
# ---- job 1 of the 6 Dec script checker list: an error on the debug channel is a script error ----
expect("run: a debug channel error fails the run", ["run", "debug_menu.lsl", "--test", "debug_fail.json"], 1, [
    'EXPECT ok expect 1 {"said":"Menu sent"}',
    'debug_menu.lsl:9:9: error runtime-debug: At t=1 the script showed an error on the debug channel: llDialog: button list too long, must be 12 or fewer entries. If the test wants this, add the expectation {"log": {"type": "debug", "text": "..."}}.',
    'debug_fail.json: error expect-failed: expect 2 {"no_errors":true}: a script error was shown on the debug channel at t=1 (line 9): llDialog: button list too long, must be 12 or fewer entries.',
    "RESULT run: FAIL (1 of 2 expectations met, 2 errors) [simulated]",
])
expect("run: a debug channel error the test asks for", ["run", "debug_menu.lsl", "--test", "debug_expected.json"], 0, [
    'EXPECT ok expect 1 {"log":{"text":"button list too long","type":"debug"}}',
    'EXPECT ok expect 2 {"no_errors":true}',
    "RESULT run: PASS (2 of 2 expectations met, 0 errors) [simulated]",
])
# ---- one shared world (WP-08 task 29; code review of 8 Dec 2026, A1, A5, A6, A9) ----
expect("run: llAdjustDamage outside on_damage fails no_errors", ["run", "--test", "shared_adjust_outside.json"], 1, [
    'EXPECT ok expect 1 {"said":"health 90.000000"}',
    'shared_adjust_outside.json (object Worn):10:9: error runtime-debug: At t=0 the script showed an error on the debug channel: llAdjustDamage can only be called in the on_damage event. If the test wants this, add the expectation {"log": {"type": "debug", "text": "..."}}.',
    'shared_adjust_outside.json: error expect-failed: expect 2 {"no_errors":true}: a script error was shown on the debug channel at t=0 (line 10): llAdjustDamage can only be called in the on_damage event.',
    "RESULT run: FAIL (1 of 2 expectations met, 2 errors) [simulated]",
])
expect("run: more than 10 llDamage in 30 seconds fails no_errors", ["run", "--test", "shared_rapid_fire.json"], 1, [
    'EXPECT ok expect 1 {"said":"hit 10"}',
    'EXPECT ok expect 2 {"not_said":"hit 11"}',
    'shared_rapid_fire.json (object Gun):7:34: error runtime-debug: At t=0 the script showed an error on the debug channel: llDamage: too many damage requests for aaaaaaaa-0000-4000-8000-0000000000a2: at most 10 in 30 seconds per receiver. If the test wants this, add the expectation {"log": {"type": "debug", "text": "..."}}.',
    'shared_rapid_fire.json (object Gun):7:34: error runtime-debug: At t=0 the script showed an error on the debug channel: llDamage: too many damage requests for aaaaaaaa-0000-4000-8000-0000000000a2: at most 10 in 30 seconds per receiver. If the test wants this, add the expectation {"log": {"type": "debug", "text": "..."}}.',
    'shared_rapid_fire.json: error expect-failed: expect 3 {"no_errors":true}: a script error was shown on the debug channel at t=0 (line 7): llDamage: too many damage requests for aaaaaaaa-0000-4000-8000-0000000000a2: at most 10 in 30 seconds per receiver; a script error was shown on the debug channel at t=0 (line 7): llDamage: too many damage requests for aaaaaaaa-0000-4000-8000-0000000000a2: at most 10 in 30 seconds per receiver.',
    "RESULT run: FAIL (2 of 3 expectations met, 3 errors) [simulated]",
])
expect("run: two scripts in one object share the hit", ["run", "--test", "shared_two_scripts.json"], 0, [
    'EXPECT ok expect 1 {"said":"shield sees 0.000000 health 100.000000"}',
    'EXPECT ok expect 2 {"said":"plain sees 0.000000 health 100.000000"}',
    'EXPECT ok expect 3 {"no_errors":true}',
    "RESULT run: PASS (3 of 3 expectations met, 0 errors) [simulated]",
])
expect("run: a test file reads only scripts", ["run", "--test", "shared_path_absolute.json"], 1, [
    'shared_path_absolute.json: error test-file: objects 1: /etc/hostname: "file" must be a script (.lsl, .luau, .slua or .lua).',
    "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
])
expect("run: a test file reads only scripts, also next to the test file", ["run", "--test", "shared_path_not_script.json"], 1, [
    'shared_path_not_script.json: error test-file: objects 1: lines.txt: "file" must be a script (.lsl, .luau, .slua or .lua).',
    "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
])
expect("run: a test file reads no script two folders up", ["run", "--test", "shared_path_outside.json"], 1, [
    'shared_path_outside.json: error test-file: objects 1: ../../examples/sit/furniture.lsl: "file" must be in the test file\'s folder or the folder above it, not elsewhere on the computer.',
    "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
])
# ---- crawl (WP-29, Pingle-Works issue 651): every button of every menu; crawler 2.0 presses many in one run ----
NO_CLOSE = "has no button of its own that closes it (such as Close or Cancel). The viewer's Ignore button still closes every dialog in Second Life."
expect("crawl: a HUD menu", ["crawl", "crawl_menu.lsl", "--test", "crawl_menu.json"], 1, [
    'DIALOG (open): "Main menu" [Settings, Hover, Say hi, Silent,  , Crash, Close]',
    'DIALOG (open) > Settings: "Settings" [[ ] Sound, Name, ◀ Back]',
    'DIALOG (open) > Hover: "Hover 1.500000 cm" [+, -, Close]',
    'DIALOG (open) > Settings > Name: "Type your name" [text box]',
    'crawl_menu.json: warning dialog-no-back: The dialog "Hover 1.500000 cm" [+, -, Close] is below the first menu but has no button back (such as Back). At: (open) > Hover',
    'crawl_menu.json: warning button-silent: The button "Silent" gives no answer: nothing is said or shown after it is pressed. At: (open) > Silent',
    'crawl_menu.json: warning blank-slot: The blank button " " closes the menu instead of showing the same dialog again. At: (open) > " "',
    'crawl_menu.json: error runtime-error: line 51: Math error: division by zero. At: (open) > Crash',
    'crawl_menu.json: warning dialog-no-close: The dialog "Settings" [[ ] Sound, Name, ◀ Back] ' + NO_CLOSE + ' At: (open) > Settings',
    "SNAPSHOT crawl: the world started once and each run began from a copy at t=1 (checked against 2 fresh runs)",
    "COVERAGE crawl: 14 of 14 buttons pressed (100 %)",
    "RESULT crawl: FAIL (4 dialogs, 4 runs, 1 error, 4 warnings) [simulated]",
])
# "chain": 1 starts the world again for every press (15 runs, as before 2.0); "no_close": "each" names every dialog
expect("crawl: one press per run", ["crawl", "crawl_menu.lsl", "--test", "crawl_menu_each.json"], 1, [
    'DIALOG (open): "Main menu" [Settings, Hover, Say hi, Silent,  , Crash, Close]',
    'DIALOG (open) > Settings: "Settings" [[ ] Sound, Name, ◀ Back]',
    'DIALOG (open) > Hover: "Hover 1.500000 cm" [+, -, Close]',
    'DIALOG (open) > Settings > Name: "Type your name" [text box]',
    'crawl_menu_each.json: warning dialog-no-close: The dialog "Settings" [[ ] Sound, Name, ◀ Back] has no button that closes it (such as Close or Cancel). At: (open) > Settings',
    'crawl_menu_each.json: warning dialog-no-back: The dialog "Hover 1.500000 cm" [+, -, Close] is below the first menu but has no button back (such as Back). At: (open) > Hover',
    'crawl_menu_each.json: warning button-silent: The button "Silent" gives no answer: nothing is said or shown after it is pressed. At: (open) > Silent',
    'crawl_menu_each.json: warning blank-slot: The blank button " " closes the menu instead of showing the same dialog again. At: (open) > " "',
    'crawl_menu_each.json: error runtime-error: line 51: Math error: division by zero. At: (open) > Crash',
    "SNAPSHOT crawl: the world started once and each run began from a copy at t=1 (checked against 2 fresh runs)",
    "COVERAGE crawl: 14 of 14 buttons pressed (100 %)",
    "RESULT crawl: FAIL (4 dialogs, 15 runs, 1 error, 4 warnings) [simulated]",
])
# a lock button changes the main menu and most buttons close it: still every button, in 11 runs instead of 16
expect("crawl: a menu that changes", ["crawl", "crawl_lock.lsl"], 0, [
    'DIALOG (open): "Collar menu, locked 0" [□ Lock, Bell, Poses, Wave, Close]',
    'DIALOG (open) > □ Lock: "Collar menu, locked 1" [Weld, ■ Lock, Bell, Poses, Wave, Close]',
    'DIALOG (open) > Poses: "Poses" [Sit, Kneel, Stand, Back]',
    'crawl_lock.lsl: warning dialog-no-back: The dialog "Collar menu, locked 1" [Weld, ■ Lock, Bell, Poses, Wave, Close] is below the first menu but has no button back (such as Back). At: (open) > □ Lock',
    'crawl_lock.lsl: warning dialog-no-close: The dialog "Poses" [Sit, Kneel, Stand, Back] ' + NO_CLOSE + ' At: (open) > Poses',
    "SNAPSHOT crawl: the world started once and each run began from a copy at t=1 (checked against 2 fresh runs)",
    "COVERAGE crawl: 15 of 15 buttons pressed (100 %)",
    "RESULT crawl: PASS (3 dialogs, 11 runs, 0 errors, 2 warnings) [simulated]",
])
expect("crawl: two objects", ["crawl", "--test", "crawl_two.json"], 0, [
    'DIALOG (open): hud: "HUD" [Board, Close]',
    'DIALOG (open) > Board: board: "Board" [Start, Back, Close]',
    'crawl_two.json: warning button-silent: The button "Back" gives no answer: nothing is said or shown after it is pressed. At: (open) > Board > Back',
    "SNAPSHOT crawl: the world started once and each run began from a copy at t=1 (checked against 2 fresh runs)",
    "COVERAGE crawl: 5 of 5 buttons pressed (100 %)",
    "RESULT crawl: PASS (2 dialogs, 5 runs, 0 errors, 1 warning) [simulated]",
])
out = expect("crawl: the run limit", ["crawl", "crawl_menu.lsl", "--test", "crawl_menu.json", "--max-runs", "2"], 1, [
    'DIALOG (open): "Main menu" [Settings, Hover, Say hi, Silent,  , Crash, Close]',
    'DIALOG (open) > Settings: "Settings" [[ ] Sound, Name, ◀ Back]',
    'DIALOG (open) > Hover: "Hover 1.500000 cm" [+, -, Close]',
    'crawl_menu.json: warning dialog-no-back: The dialog "Hover 1.500000 cm" [+, -, Close] is below the first menu but has no button back (such as Back). At: (open) > Hover',
    'crawl_menu.json: warning button-silent: The button "Silent" gives no answer: nothing is said or shown after it is pressed. At: (open) > Silent',
    'crawl_menu.json: warning blank-slot: The blank button " " closes the menu instead of showing the same dialog again. At: (open) > " "',
    'crawl_menu.json: error runtime-error: line 51: Math error: division by zero. At: (open) > Crash',
    "crawl_menu.json: warning crawl-incomplete: The crawl stopped at the limit of 2 runs (max_runs); some buttons were not pressed.",
    'crawl_menu.json: warning dialog-no-close: The dialog "Settings" [[ ] Sound, Name, ◀ Back] ' + NO_CLOSE + ' At: (open) > Settings',
    "NOT PRESSED (open): Close",
    "NOT PRESSED (open) > Settings: [ ] Sound, Name, ◀ Back",
    "NOT PRESSED (open) > Hover: +, -, Close",
    "SNAPSHOT crawl: the world started once and each run began from a copy at t=1 (checked against 2 fresh runs)",
    "COVERAGE crawl: 6 of 13 buttons pressed (46 %)",
    "RESULT crawl: FAIL (3 dialogs, 2 runs, 1 error, 5 warnings, incomplete) [simulated]",
])
expect("crawl: no menu", ["crawl", "-"], 1, [
    "<stdin>: error no-dialog: The entry inputs opened no dialog (llDialog or llTextBox), so there is no menu to press. At: (open)",
    "SNAPSHOT crawl: not used, the world started for every run: the crawl ended before the snapshot was checked",
    "COVERAGE crawl: 0 of 0 buttons pressed (0 %)",
    "RESULT crawl: FAIL (0 dialogs, 1 run, 1 error, 0 warnings) [simulated]",
], stdin='default { touch_start(integer n) { llOwnerSay("no menu"); } }\n')
expect("crawl: a wrong entry", ["crawl", "--entry", "bogus", "crawl_menu.lsl"], 2, [
    'usage error: --entry must be touch, touch:<object name> or an input as JSON, such as {"type":"chat","channel":5,"text":"menu"}.',
    'Run "pinglyscript help" for the commands.',
])
code, out = run("crawl", "--json", "--test", "crawl_two.json")
try:
    data = json.loads(out)
except ValueError:
    data = {}
if code != 0 or not data.get("passed") or data.get("level") != "simulated" or data.get("runs") != 5 or len(data.get("dialogs", [])) != 2 \
        or [f["code"] for f in data.get("findings", [])] != ["button-silent"] \
        or data["findings"][0]["path"] != [{"button": "Board", "object": "hud"}, {"button": "Back", "object": "board"}] \
        or data.get("coverage", {}).get("buttons") != {"total": 5, "pressed": 5, "not_pressed": 0, "percent": 100} \
        or data["dialogs"][1].get("pressed") != ["Start", "Back", "Close"] or data["dialogs"][1].get("not_pressed") != []:
    problems.append("crawl --json: wrong answer (exit %d):\n%s" % (code, out))
# the inputs of the run that found it, when that run pressed other buttons first (the menu opened again in between)
code, out = run("crawl", "--json", "crawl_menu.lsl", "--test", "crawl_menu.json")
try:
    silent = [f for f in json.loads(out).get("findings", []) if f["code"] == "button-silent"]
except ValueError:
    silent = []
if code != 1 or len(silent) != 1 or silent[0]["path"] != [{"button": "Silent"}] \
        or silent[0].get("run_path") != [{"button": "Settings"}, {"open": True}, {"button": "Hover"}, {"open": True}, {"button": "Say hi"}, {"open": True}, {"button": "Silent"}]:
    problems.append("crawl --json run_path: wrong answer (exit %d):\n%s" % (code, out))

for rlv, kept in (('"used"', False), ("false", False), ("true", True)):
    text = open(os.path.join(HERE, "issue650_rlv.json")).read().replace('"rlv": "used"', '"rlv": %s' % rlv)
    code, out = run("run", "--json", "--test", "-", stdin=text.replace('"file": "', '"file": "%s/' % HERE.replace("\\", "/")))
    try:
        answer = json.loads(out).get("answer", {})
    except ValueError:
        answer = {}
    if code != 0 or ("rlv" in answer) != kept or answer.get("log") != [] or answer.get("log_left_out") != 3:
        problems.append("run --json with rlv %s: wanted exit 0, rlv %s, an empty log and log_left_out 3 (exit %d):\n%s" % (rlv, "kept" if kept else "left out", code, out[:1500]))
expect("run: rlv must be true, false or used", ["run", "--test", "-"], 1, [
    '<stdin>: error test-file: "rlv" must be true (the whole rlv block, the default), false (left out) or "used" (only when a script sent an RLV line or something is held).',
    "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
], stdin='{"rlv": "some", "objects": [{"name": "A", "source": "default { state_entry() { } }"}]}')
# WP-15 (Pingle-Works report after WP-14): L$ balances, a script that starts late, the whole log in long runs
expect("run: L$ balances", ["run", "wp15_pay.lsl", "--test", "wp15_balance.json"], 0, [
    'BALANCE Owner L$35 (simulated)',
    'BALANCE Bob L$35 (simulated)',
    'EXPECT ok expect 1 {"log":{"amount":30,"result":"ok","type":"give_money"}}',
    'EXPECT ok expect 2 {"log":{"amount":50,"result":"LINDENDOLLAR_INSUFFICIENTFUNDS","type":"give_money"}}',
    'EXPECT ok expect 3 {"said":"Paid 5"}',
    'EXPECT ok expect 4 {"not_said":"Paid 500"}',
    'EXPECT ok expect 5 {"log":{"error":"cannot pay L$500","input":"money","type":"input"}}',
    'EXPECT ok expect 6 {"balance":35}',
    'EXPECT ok expect 7 {"avatar":"Bob","balance":35}',
    "RESULT run: PASS (7 of 7 expectations met, 0 errors) [simulated]",
])
expect("run: a script that starts late misses the first message", ["run", "--test", "wp15_start_delay.json"], 0, [
    'EXPECT ok expect 1 {"log":{"delay":1,"script":"Receiver","type":"script_start"}}',
    'EXPECT ok expect 2 {"said":"started"}',
    'EXPECT ok expect 3 {"not_said":"got hello"}',
    'EXPECT ok expect 4 {"said":"got again"}',
    "RESULT run: PASS (4 of 4 expectations met, 0 errors) [simulated]",
])
expect("run: a long run keeps its whole log", ["run", "wp15_chatty.lsl", "--test", "wp15_long_log.json"], 0, [
    'EXPECT ok expect 1 {"said":"line 3999"}',
    'EXPECT ok expect 2 {"no_errors":true}',
    "RESULT run: PASS (2 of 2 expectations met, 0 errors) [simulated]",
])
code, out = run("run", "wp15_chatty.lsl", "--test", "wp15_short_log.json")
if code != 0 or "LOG (cut after 2000 entries, at t=49.95: the log was too long)" not in out:
    problems.append("run with log_limit 2000: wanted exit 0 and the cut line (exit %d):\n%s" % (code, out[-800:]))
code, out = run("run", "--json", "wp15_chatty.lsl", "--test", "wp15_short_log.json")
answer = json.loads(out).get("answer", {})
if not answer.get("log_truncated") or answer.get("log_limit") != 2000 or answer.get("log_cut_after") != 49.95:
    problems.append("run --json with log_limit 2000: wanted log_truncated, log_limit 2000 and log_cut_after 49.95:\n%s" % json.dumps({k: answer.get(k) for k in ("log_truncated", "log_limit", "log_cut_after")}))
expect("run: start_delay out of range", ["run", "--test", "-"], 1, [
    '<stdin>: error run: Object 1: script 1: "start_delay" must be the simulated seconds before the script starts, 0 to 60.',
    "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
], stdin='{"objects":[{"name":"A","scripts":[{"name":"S","source":"default{state_entry(){}}","start_delay":99}]}]}')
expect("run: balance must be whole L$", ["run", "--test", "-"], 1, [
    '<stdin>: error run: "balance" must be a whole number of L$ from 0 to 1000000000.',
    "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
], stdin='{"objects":[{"name":"A","source":"default{state_entry(){}}"}],"balance":-5}')
expect("run: expect balance needs balances", ["run", "--test", "-"], 1, [
    '<stdin>: error test-file: expect 1 {"balance":5}: "balance" needs balances in the run: give "balance" (the owner\'s L$) or an avatar\'s "balance".',
    "RESULT run: FAIL (0 of 1 expectations met, 1 error) [simulated]",
], stdin='{"objects":[{"name":"A","source":"default{state_entry(){}}"}],"expect":[{"balance":5}]}')
expect("run: log_limit range", ["run", "--test", "-"], 1, [
    '<stdin>: error run: "log_limit" must be a whole number of log entries from 2000 (the default) to 200000.',
    "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
], stdin='{"objects":[{"name":"A","source":"default{state_entry(){}}"}],"log_limit":10}')
SMALL = '"objects":[{"name":"A","source":"default{state_entry(){}}"}]'
expect("run: avatar rlv must be true, rlv or rlva", ["run", "--test", "-"], 1, [
    '<stdin>: error run: Avatar 1: "rlv" must be true (the avatar wears its own RLV viewer), "rlv" or "rlva" (the viewer\'s dialect), or false.',
    "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
], stdin='{%s,"avatars":[{"name":"B","rlv":"yes"}]}' % SMALL)
expect("run: expect avatar needs a viewer", ["run", "--test", "-"], 1, [
    '<stdin>: error test-file: expect 1 {"avatar":"Nobody","restriction":"sendchat"}: no avatar "Nobody" wears an RLV viewer in this run (give it "rlv": true in "avatars").',
    "RESULT run: FAIL (0 of 1 expectations met, 1 error) [simulated]",
], stdin='{%s,"expect":[{"restriction":"sendchat","avatar":"Nobody"}]}' % SMALL)
expect("run: expect avatar alone checks nothing", ["run", "--test", "-"], 1, [
    '<stdin>: error test-file: expect 1 {"avatar":"Bob"}: "avatar" goes with "restriction", "no_restriction" (whose RLV viewer to look at), "balance" (whose L$) or "inventory" (whose inventory).',
    "RESULT run: FAIL (0 of 1 expectations met, 1 error) [simulated]",
], stdin='{%s,"expect":[{"avatar":"Bob"}]}' % SMALL)
expect("run: running must be true or false", ["run", "--test", "-"], 1, [
    '<stdin>: error run: Object 1: script 1: "running" must be true or false.',
    "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
], stdin='{"objects":[{"name":"A","scripts":[{"name":"s","source":"default{state_entry(){}}","running":"no"}]}]}')
expect("run: linkset_data values are text", ["run", "--test", "-"], 1, [
    '<stdin>: error run: Object 1: "linkset_data": the value of "k" must be text.',
    "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
], stdin='{"objects":[{"name":"A","source":"default{state_entry(){}}","linkset_data":{"k":1}}]}')
expect("run: log_types must be a list", ["run", "--test", "-"], 1, [
    '<stdin>: error test-file: "log_types" must be a list of 1 to 64 log entry types, such as ["owner_say", "dialog", "error"].',
    "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
], stdin='{%s,"log_types":"owner_say"}' % SMALL)
expect("run the Kokua folder fixture", ["run", "--test", "kokua_folders.json"], 0, [
    "EXPECT ok expect 1 {\"exact\":true,\"said\":\"1 getinv -> [PinglyTest]\"}",
    "EXPECT ok expect 2 {\"exact\":true,\"said\":\"2 getinv:PinglyTest -> [Sub]\"}",
    "EXPECT ok expect 3 {\"exact\":true,\"said\":\"3 getinvworn -> [|01,PinglyTest|01]\"}",
    "EXPECT ok expect 4 {\"exact\":true,\"said\":\"4 getinvworn:PinglyTest -> [|01,Sub|10]\"}",
    "EXPECT ok expect 5 {\"exact\":true,\"said\":\"5 findfolder:PinglyTest -> [PinglyTest]\"}",
    "EXPECT ok expect 6 {\"exact\":true,\"said\":\"6 findfolder:Sub -> [PinglyTest/Sub]\"}",
    "EXPECT ok expect 7 {\"exact\":true,\"said\":\"7 getpath -> []\"}",
    "EXPECT ok expect 8 {\"exact\":true,\"said\":\"9 getinvworn:PinglyTest -> [|01,Sub|10]\"}",
    "EXPECT ok expect 9 {\"exact\":true,\"said\":\"11 getinvworn -> [|03,PinglyTest|03]\"}",
    "EXPECT ok expect 10 {\"exact\":true,\"said\":\"12 getinvworn:PinglyTest -> [|03,Sub|30]\"}",
    "EXPECT ok expect 11 {\"exact\":true,\"said\":\"14 getinvworn:PinglyTest -> [|01,Sub|10]\"}",
    "EXPECT ok expect 12 {\"exact\":true,\"said\":\"done\"}",
    "EXPECT ok expect 13 {\"no_errors\":true}",
    "RESULT run: PASS (13 of 13 expectations met, 0 errors) [simulated]",
])
# the same object rezzed: the run still works, with one warning that RLV objects are worn
code, out = run("run", "--json", "--test", "kokua_folders_rezzed.json")
if code != 0 or "rlv-rezzed" not in out:
    problems.append("run a rezzed RLV object: wanted exit 0 and an rlv-rezzed warning (exit %d):\n%s" % (code, out[:2000]))
expect("run with a time jump", ["run", "daily_quota.lsl", "--test", "daily_quota.json"], 0, [
    "EXPECT ok expect 1 {\"exact\":true,\"said\":\"Use 3 of 3\"}",
    "EXPECT ok expect 2 {\"exact\":true,\"said\":\"Quota used up\"}",
    "EXPECT ok expect 3 {\"log\":{\"skipped\":86400,\"type\":\"time_jump\"}}",
    "EXPECT ok expect 4 {\"no_errors\":true}",
    "RESULT run: PASS (4 of 4 expectations met, 0 errors) [simulated]",
])
expect("check a script with a pathfinding character", ["check", "guard_patrol.lsl"], 0, [
    "RESULT check: PASS (0 errors, 0 warnings in 1 file) [syntax-checked]",
])
expect("run a pathfinding guard", ["run", "guard_patrol.lsl", "--test", "guard_patrol.json"], 0, [
    "EXPECT ok expect 1 {\"exact\":true,\"said\":\"Guard on patrol\"}",
    "EXPECT ok expect 2 {\"exact\":true,\"said\":\"Guard coming\"}",
    "EXPECT ok expect 3 {\"exact\":true,\"said\":\"Halt!\"}",
    "EXPECT ok expect 4 {\"log\":{\"function\":\"llPursue\",\"type\":\"pathfinding\"}}",
    "EXPECT ok expect 5 {\"no_errors\":true}",
    "RESULT run: PASS (5 of 5 expectations met, 0 errors) [simulated]",
])
expect("run a script that does not compile", ["run", "bad.lsl"], 1, [
    "bad.lsl:6:21: error compile: Cannot set the integer x to a string.",
    "bad.lsl:7:9: error compile: There is no function named llFoo.",
    "RESULT run: FAIL (0 of 0 expectations met, 2 errors) [syntax-checked]",
])
# Which limit is hit first (list length or real time) depends on how fast the machine is
# (slower under the sanitizers), so only the code and the result line are checked.
code, out = run("run", "loop.lsl", "--seconds", "1")
if code != 1 or " error runtime-limit: " not in out or "RESULT run: FAIL (0 of 0 expectations met, 1 error) [simulated]" not in out:
    problems.append("run a script that breaks a limit: exit %d\n%s" % (code, out[:1000]))
# a misspelt field in no_log would match nothing and pass for nothing: it is an error instead
code, out = run("run", "hud.lsl", "--test", "typo_nolog.json")
if code != 1 or 'error test-file' not in out or 'names the field "buttns"' not in out:
    problems.append("no_log with a misspelt field must fail: exit %d\n%s" % (code, out[:1000]))
expect("run a broken test file", ["run", "hud.lsl", "--test", "broken.json"], 1, [
    "broken.json:6:1: error test-file: Not valid JSON: unterminated array.",
    "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
])
code, out = run("run", "--json", "hud.lsl", "--test", "hud.json")
data = json.loads(out)
if code != 0 or not data["passed"] or data["expects"] != 10 or data["expects_passed"] != 10 or "not Second Life" not in data["simulation"] \
        or data["answer"]["state"] != "free":
    problems.append("run --json: wrong answer (exit %d):\n%s" % (code, out[:2000]))

# ---- scenario (the same .rlvtest files as pinglymotion_rlvtest) ----
# the tool joins a folder and its files with "/" on every system, so the folder is given with "/" too
FAILING = "tests/rlvtest/failing"
code, out = run("scenario", os.path.join(ROOT, "scenarios"), cwd=ROOT)
if code != 0 or not out.rstrip("\n").splitlines()[-1].startswith("RESULT scenario: PASS") or SIMULATION not in out:
    problems.append("scenario scenarios/: must pass (exit %d):\n%s" % (code, out))
expect("scenario failing", ["scenario", FAILING], 1, [
    "FAIL " + FAILING + "/no_expect.rlvtest",
    "FAIL " + FAILING + "/unknown_fact.rlvtest",
    "FAIL " + FAILING + "/wrong_state.rlvtest",
    FAILING + "/no_expect.rlvtest" + ": error scenario-empty: The scenario has no expect line, so it tests nothing.",
    FAILING + "/unknown_fact.rlvtest" + ":3:1: error scenario-file: Line 3: \"blocked:nonsense\" is not an action "
    "that can be blocked. Some actions: sendim, recvim, sendchat, recvchat, sendchannel, tplm, tploc, tplure ...",
    FAILING + "/wrong_state.rlvtest" + ":4:1: error expect-failed: Line 4: expected blocked:sendim not to be true, "
    "but Send instant messages is blocked.",
    FAILING + "/wrong_state.rlvtest" + ":5:1: error expect-failed: Line 5: expected blocked:sendim with \"allowed\", "
    "but Send instant messages is blocked.",
    "RESULT scenario: FAIL (0 of 3 scenarios passed) [simulated]",
], cwd=ROOT)

# ---- cover, mutate and states (WP-08 item 31; the details are in tests/tst_lslcoverage.cpp) ----
code, out = run("cover", "--test", "cover_door_once.json")
if code != 0 or out.splitlines()[-1] != "RESULT cover: lines 6 of 14 (42.9 %) in 1 script [simulated]":
    problems.append("cover: exit %d\n%s" % (code, out))
code, out = run("mutate", "--test", "cover_door_once.json", "--max", "5")
if code != 0 or not out.splitlines()[-1].startswith("RESULT mutate: ") or "not tried (--max 5)" not in out:
    problems.append("mutate: exit %d\n%s" % (code, out))
code, out = run("states", "cover_door.lsl")
if code != 0 or out.splitlines()[-1] != "RESULT states: 1 script, 1 unreachable state [source-checked]":
    problems.append("states: exit %d\n%s" % (code, out))

# ---- the command line itself ----
expect("no such command", ["bogus"], 2, [
    "usage error: unknown command \"bogus\". Commands: check, run, rlv, scenario, crawl, compare, suite, cover, mutate, states, relay-check, stranger, capabilities, version, help.",
    "Run \"pinglyscript help\" for the commands.",
])
expect("unknown option", ["check", "--nope", "x.lsl"], 2, [
    "usage error: Unknown option --nope for this command. Options: --json, --strict, --language.",
    "Run \"pinglyscript help\" for the commands.",
])
expect("seconds out of range", ["run", "hud.lsl", "--seconds", "99999"], 2, [
    "usage error: --seconds must be a number from 0 to 3600 (simulated seconds).",
    "Run \"pinglyscript help\" for the commands.",
])
# ---- the OpenCollar stress test of 6 Dec 2026 (items 1, 3, 4, 12 and 13) ----
expect("run: each avatar answers its own dialog", ["run", "--test", "oc_two_menus.json"], 0, [
    'EXPECT ok expect 1 {"said":"Owner pressed Lock on -100"}',
    'EXPECT ok expect 2 {"said":"Guest pressed Hello on -200"}',
    'EXPECT ok expect 3 {"log":{"error":"showed no dialog to Stranger","type":"input"}}',
    'EXPECT ok expect 4 {"no_errors":true}',
    "RESULT run: PASS (4 of 4 expectations met, 0 errors) [simulated]",
])
expect("run: refused RLV lines fail no_errors", ["run", "--test", "oc_rlv_refused.json"], 1, [
    'oc_rlv_refused.json: warning rlv-refused: At t=0 the viewer refused the RLV line "@4=n": @4=n: unknown behaviour "4". If the test wants this, add the expectation {"log": {"type": "rlv_command", "text": "..."}}.',
    'oc_rlv_refused.json: warning rlv-refused: At t=0 the viewer refused the RLV line "@detach=yes": @detach=yes: parameter must be n, add, y, rem, force or a channel number from 1 to 2147483647. If the test wants this, add the expectation {"log": {"type": "rlv_command", "text": "..."}}.',
    'oc_rlv_refused.json: error expect-failed: expect 1 {"no_errors":true}: the RLV line "@4=n" at t=0 was refused; the RLV line "@detach=yes" at t=0 was refused.',
    "RESULT run: FAIL (0 of 1 expectations met, 1 error) [simulated]",
])
expect("run: refused RLV lines the test wants", ["run", "--test", "oc_rlv_refused_expected.json"], 0, [
    'EXPECT ok expect 1 {"log":{"text":"@4=n","type":"rlv_command"}}',
    'EXPECT ok expect 2 {"log":{"text":"@detach=yes","type":"rlv_command"}}',
    'EXPECT ok expect 3 {"restriction":"editobj:00000000-0000-0000-0000-000000000000"}',
    'EXPECT ok expect 4 {"no_errors":true}',
    "RESULT run: PASS (4 of 4 expectations met, 0 errors) [simulated]",
])
expect("rlv: an exception without a key and setrot in RLVa", ["rlv", "oc_rlv_lines.txt"], 0, [
    'oc_rlv_lines.txt:1:2: warning rlv-no-key: @editobj=n: editobj without a key is accepted (the viewer reads it as the null key) but blocks nothing. Put the key of an avatar or object after ":". Example: @editobj:a1b2c3d4-0000-4000-8000-000000000001=n',
    "RESULT rlv (rlva): PASS (0 errors, 1 warning in 1 file) [source-checked]",
])
expect("rlv on a script: the missing key stays a warning", ["rlv", "oc_rlv_refused.lsl"], 1, [
    'oc_rlv_refused.lsl:6:20: warning rlv-no-key: @editobj=n: editobj without a key is accepted (the viewer reads it as the null key) but blocks nothing. Put the key of an avatar or object after ":". Example: @editobj:a1b2c3d4-0000-4000-8000-000000000001=n',
    "oc_rlv_refused.lsl:7:20: error rlv-unknown: @4=n: 4 is not an RLV command. Check the spelling.",
    "oc_rlv_refused.lsl:8:20: error rlv-syntax: @detach=yes: yes is not valid. Use n, y or force.",
    "RESULT rlv (rlva): FAIL (2 errors, 1 warning in 1 file) [source-checked]",
])

# ---- the four new checks after the OpenCollar stress test (6 Dec 2026) ----
expect("check: a key without a start value against NULL_KEY", ["check", "oc_key_start.lsl"], 0, [
    'oc_key_start.lsl:8:22: warning key-not-null: g_kOwner has no start value, so it starts as an empty key (""), not NULL_KEY: until it is set, g_kOwner == NULL_KEY is FALSE. Declare it as key g_kOwner = NULL_KEY; or test it with if (g_kOwner), which is FALSE for both.',
    "RESULT check: PASS (0 errors, 1 warning in 1 file) [syntax-checked]",
])
expect("run: listeners that only grow", ["run", "oc_listen_grow.lsl", "--test", "oc_listen_grow.json"], 0, [
    'oc_listen_grow.lsl: warning listen-growing: Script "Script" opened 12 listeners and closed none in this run (llListenRemove, a reset or a state change). If the number keeps growing, llListen fails at 65 in Second Life: remove the old listener before a new one.',
    "RESULT run: PASS (0 of 0 expectations met, 0 errors) [simulated]",
])
# ---- sandbox gap item 5 (8 Dec 2026): Second Life's chat throttle ----
expect("run: too much chat on channel 0 is dropped", ["run", "chat_spam.lsl", "--test", "chat_spam.json"], 0, [
    'EXPECT ok expect 1 {"said":"line 200"}',
    'EXPECT ok expect 2 {"not_said":"line 201"}',
    'EXPECT ok expect 3 {"log":{"function":"llSay","text":"line 250","type":"chat_throttled"}}',
    'EXPECT ok expect 4 {"said":"after the pause"}',
    "chat_spam.lsl: warning chat-throttled: 50 messages were dropped, the first at t=0.022: the objects sent more than 200 messages on channel 0 or DEBUG_CHANNEL in 10 seconds, and Second Life drops chat past that. Say less, or use another channel for messages between objects.",
    "RESULT run: PASS (4 of 4 expectations met, 0 errors) [simulated]",
])
code, out = run("run", "--test", "pair.json")
if "MEMORY highest " not in out:
    problems.append("run with several scripts must print one MEMORY highest line:\n" + out)
code, out = run("run", "--json", "--test", "pair.json")
try:
    high = json.loads(out)["answer"]["memory_highest"]
    if not high.get("script") or "memory_percent" not in high:
        problems.append("run --json: memory_highest lacks script or memory_percent: %r" % high)
except (ValueError, KeyError) as e:
    problems.append("run --json must have answer.memory_highest (%s):\n%s" % (e, out[:400]))
expect("compare two versions", ["compare", "oc_boot_old.lsl", "oc_boot_new.lsl", "--seconds", "5"], 0, [
    "COMPARE old=oc_boot_old.lsl new=oc_boot_new.lsl",
    "COMPARE startup_seconds: 3 | 0 (-3)",
    "COMPARE events: 2 | 1 (-1)",
    "COMPARE chat_lines: 1 | 1 (same)",
    "COMPARE link_messages: 2 | 0 (-2)",
    "COMPARE rlv_lines: 0 | 0 (same)",
    "COMPARE dialogs: 0 | 0 (same)",
    "COMPARE scripts: 1 | 1 (same)",
    "COMPARE memory_total: 3958 | 3547 (-411)",
    "COMPARE memory_highest: Script 6% (3958 bytes) | Script 5% (3547 bytes)",
    "COMPARE errors: 0 | 0 (same)",
    "COMPARE warnings: 0 | 0 (same)",
    "RESULT compare: both ran [simulated]",
])
# ---- OpenCollar test round 2 (7 Dec 2026): the checker's own gaps ----
# gap 1: llRegionSayTo to the avatar on a channel other than 0 reaches what the avatar wears (an RLV relay)
expect("run: llRegionSayTo to the avatar reaches the worn relay", ["run", "--test", "relay_worn.json"], 0, [
    "EXPECT ok expect 1 {\"log\":{\"object\":\"relay\",\"text\":\"relay heard trap\",\"type\":\"owner_say\"}}",
    "EXPECT ok expect 2 {\"no_errors\":true}",
    "RESULT run: PASS (2 of 2 expectations met, 0 errors) [simulated]",
])
# 7 Dec 2026, the owner's four gaps (pinglyscript 0.3.0-beta.4-102)
# gap 1: a touch input says where it hit (face, st, uv, normal, touch_pos); face -1 gives the invalid values
expect("run: a touch hits a face at a place", ["run", "touch_face.lsl", "--test", "touch_face.json"], 0, [
    "EXPECT ok expect 1 {\"said\":\"face 0 left st <0.50000, 0.50000, 0.00000> uv <0.50000, 0.50000, 0.00000> pos <128.00000, 128.00000, 20.00000> normal <0.00000, 0.00000, 1.00000>\"}",
    "EXPECT ok expect 2 {\"said\":\"face 3 right st <0.75000, 0.25000, 0.00000> uv <1.50000, 0.25000, 0.00000> pos <128.50000, 127.75000, 21.00000> normal <0.00000, -1.00000, 0.00000>\"}",
    "EXPECT ok expect 3 {\"said\":\"no face\"}",
    "EXPECT ok expect 4 {\"log\":{\"face\":3,\"input\":\"touch\",\"type\":\"input\"}}",
    "EXPECT ok expect 5 {\"no_errors\":true}",
    "RESULT run: PASS (5 of 5 expectations met, 0 errors) [simulated]",
])
# gap 2: in RLVa mode @versionnew names RLVa, word for word as Firestorm
expect("run: @versionnew names RLVa in rlva mode", ["run", "rlva_version.lsl", "--test", "rlva_version.json"], 0, [
    "EXPECT ok expect 1 {\"said\":\"RLVa found: RestrainedLove viewer v3.4.3 (RLVa 2.4.2)\"}",
    "EXPECT ok expect 2 {\"no_errors\":true}",
    "RESULT run: PASS (2 of 2 expectations met, 0 errors) [simulated]",
])
# gap 3: llRegionSayTo to an avatar reaches what that avatar wears, and nobody else's attachments
expect("run: llRegionSayTo reaches the attachments of the avatar spoken to", ["run", "--test", "worn_feed.json"], 0, [
    "EXPECT ok expect 1 {\"log\":{\"object\":\"Bob belly\",\"text\":\"Bob belly heard Feeder: feed Bob\",\"type\":\"owner_say\"}}",
    "EXPECT ok expect 2 {\"no_log\":{\"object\":\"Own belly\",\"type\":\"owner_say\"}}",
    "EXPECT ok expect 3 {\"no_errors\":true}",
    "RESULT run: PASS (3 of 3 expectations met, 0 errors) [simulated]",
])
# gap 4: "mode" in the test file picks the dialect; --mode on the command line wins; a wrong value is a test-file error
expect("run: the test file's mode rlv answers as Kokua", ["run", "rlva_version.lsl", "--test", "rlv_mode.json"], 0, [
    "EXPECT ok expect 1 {\"said\":\"plain RLV: RestrainedLove viewer v2.09.35.00 (26.4.0)\"}",
    "EXPECT ok expect 2 {\"no_errors\":true}",
    "RESULT run: PASS (2 of 2 expectations met, 0 errors) [simulated]",
])
expect("run: --mode wins over the test file's mode", ["run", "rlva_version.lsl", "--test", "rlv_mode.json", "--mode", "rlva"], 1, [
    "EXPECT ok expect 2 {\"no_errors\":true}",
    "rlv_mode.json: error expect-failed: expect 1 {\"said\":\"plain RLV: RestrainedLove viewer v2.09.35.00 (26.4.0)\"}: no chat line containing \"plain RLV: RestrainedLove viewer v2.09.35.00 (26.4.0)\".",
    "RESULT run: FAIL (1 of 2 expectations met, 1 error) [simulated]",
])
expect("run: a wrong mode in the test file", ["run", "rlva_version.lsl", "--test", "rlv_mode_bad.json"], 1, [
    "rlv_mode_bad.json: error test-file: \"mode\" must be \"rlva\" (RLVa as in Firestorm, the default) or \"rlv\" (the RLV specification and Kokua).",
    "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
])
# gap 4: the viewer's answer to @versionnew at t=0 is not a test input, so the start-up runs on to "ready"
expect("compare: a viewer answer does not end the start-up", ["compare", "oc_boot_rlv.lsl", "oc_boot_new.lsl", "--seconds", "10"], 0, [
    "COMPARE old=oc_boot_rlv.lsl new=oc_boot_new.lsl",
    "COMPARE startup_seconds: 4 | 0 (-4)",
    "COMPARE events: 4 | 1 (-3)",
    "COMPARE chat_lines: 1 | 1 (same)",
    "COMPARE link_messages: 1 | 0 (-1)",
    "COMPARE rlv_lines: 1 | 0 (-1)",
    "COMPARE dialogs: 0 | 0 (same)",
    "COMPARE scripts: 1 | 1 (same)",
    "COMPARE memory_total: 5035 | 3547 (-1488)",
    "COMPARE memory_highest: Script 8% (5035 bytes) | Script 5% (3547 bytes)",
    "COMPARE errors: 0 | 0 (same)",
    "COMPARE warnings: 0 | 0 (same)",
    "RESULT compare: both ran [simulated]",
])
code, out = run("run", "oc_boot_rlv.lsl", "--seconds", "1")
if 'from="viewer"' not in out:
    problems.append("run: the viewer's answer must be logged with from=\"viewer\":\n" + out)
# gap 3: far over the limit without "script_memory" is not "close to the limit"
expect("run: memory over the limit without script_memory", ["run", "memory_over.lsl", "--test", "memory_over.json"], 0, [
    "EXPECT ok expect 1 {\"said\":\"done\"}",
    "memory_over.lsl: warning memory-near-limit: Script: about 201196 of 65536 bytes (307 percent) at its highest: over the limit, so Second Life would stop it "
    "with a Stack-Heap Collision; this run did not stop it, so what came after may not happen in Second Life. Add \"script_memory\": 65536 to the test "
    "to stop it as Second Life does (a rough estimate, within 5 percentage points in the eight scripts measured in Second Life).",
    "RESULT run: PASS (1 of 1 expectations met, 0 errors) [simulated]",
])
# gap 6: @sit:=force without a key is a ground sit in RLVa
expect("rlv: sit without a key", ["rlv", "oc_sit_nokey.txt"], 0, [
    'oc_sit_nokey.txt:1:2: warning rlv-no-key: @sit:=force: sit without a key (or with the null key) makes the avatar sit on the ground in RLVa (Firestorm), '
    'not on an object. Put the key of the object after ":", or use @sitground=force for a ground sit.',
    'oc_sit_nokey.txt:2:2: warning rlv-no-key: @sit:00000000-0000-0000-0000-000000000000=force: sit without a key (or with the null key) makes the avatar sit '
    'on the ground in RLVa (Firestorm), not on an object. Put the key of the object after ":", or use @sitground=force for a ground sit.',
    "RESULT rlv (rlva): PASS (0 errors, 2 warnings in 1 file) [source-checked]",
])
# gap 5: a key tested for both start values is not a key-not-null mistake
expect("check: key tested for NULL_KEY and empty", ["check", "oc_key_both.lsl"], 0, [
    "RESULT check: PASS (0 errors, 0 warnings in 1 file) [syntax-checked]",
])

# ---- OpenCollar test round 3 (19 Dec 2026): gaps found in the checker ----
expect("check: a key also set to \"\" and tested against NULL_KEY", ["check", "oc3_key_mixed.lsl"], 0, [
    'oc3_key_mixed.lsl:13:23: warning key-not-null: g_kCaptor has no start value and the script also sets it to "" (g_kCaptor = ""), so it can be an empty key, not NULL_KEY: then g_kCaptor != NULL_KEY is TRUE. Use one empty value everywhere (NULL_KEY), or test it with if (g_kCaptor), which is FALSE for both.',
    "RESULT check: PASS (0 errors, 1 warning in 1 file) [syntax-checked]",
])
expect("check: a list length check is fine", ["check", "oc3_quiet.lsl"], 0, [
    "RESULT check: PASS (0 errors, 0 warnings in 1 file) [syntax-checked]",
])
expect("run: a trap that stays behind at a teleport", ["run", "--test", "oc3_stays.json"], 0, [
    'EXPECT ok expect 1 {"said":"Trap heard before"}',
    'EXPECT ok expect 2 {"log":{"input":"cross","left_behind":["Trap"],"teleport":true,"type":"input"}}',
    'EXPECT ok expect 3 {"said":"Teleported to Far Away"}',
    'EXPECT ok expect 4 {"no_log":{"text":"Trap heard away","type":"owner_say"},"note":"the trap is in another region"}',
    'EXPECT ok expect 5 {"no_log":{"text":"Trap heard worn Far Away","type":"owner_say"}}',
    'EXPECT ok expect 6 {"log":{"back_in_reach":["Trap"],"input":"cross","type":"input"}}',
    'EXPECT ok expect 7 {"said":"Crossed to Sandbox"}',
    'EXPECT ok expect 8 {"said":"Trap heard worn Sandbox"}',
    'EXPECT ok expect 9 {"said":"Trap heard back"}',
    'EXPECT ok expect 10 {"no_log":{"text":"Trap moved region","type":"owner_say"},"note":"a left object gets no changed event"}',
    'EXPECT ok expect 11 {"no_errors":true}',
    "RESULT run: PASS (11 of 11 expectations met, 0 errors) [simulated]",
])
expect("crawl: a late answer is not silent, and skip", ["crawl", "--test", "crawl_oc3_late.json"], 0, [
    'DIALOG (open): Collar: "Tools" [Wait, Quiet, Back, Close]',
    'crawl_oc3_late.json: warning button-silent: The button "Quiet" gives no answer: nothing is said or shown after it is pressed. At: (open) > Quiet',
    "SNAPSHOT crawl: the world started once and each run began from a copy at t=1 (checked against 2 fresh runs)",
    'COVERAGE crawl: 3 of 3 buttons pressed (100 %), 1 left out ("skip")',
    "RESULT crawl: PASS (1 dialog, 2 runs, 0 errors, 1 warning) [simulated]",
])
expect("run: stays only for a rezzed object", ["run", "--test", "oc3_stays_bad.json"], 1, [
    'oc3_stays_bad.json: error run: Object 1: "stays" is only for a rezzed object: a worn object always goes with its avatar.',
    "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
])

expect("compare needs two files", ["compare", "oc_boot_old.lsl"], 2, [
    "usage error: compare needs two files: two .lsl scripts or two test files (.json), the old version first.",
    'Run "pinglyscript help" for the commands.',
])

code, out = run("capabilities", "--json")
data = json.loads(out)
fn = data["lsl_functions"]
if code != 0 or data["tool"] != "pinglyscript" or data["live_verified"] or data["slua"] != (data["languages"] == ["lsl", "slua"]) or "not Second Life" not in data["simulation"] \
        or fn["total"] != fn["run_in_sandbox"] + fn["not_yet"] or fn["run_in_sandbox"] < 400 or "runtime-unsupported" not in data["codes"] \
        or "said" not in data["expect_keys"] or "note" in data["expect_keys"] or data["levels"] != ["syntax-checked", "source-checked", "simulated"]:
    problems.append("capabilities --json: wrong answer (exit %d):\n%s" % (code, out))

# ---- version: one full version string with commit and build time (docs/SCRIPT_CLI.md, "Which version is this?") ----
# a release "0.3.0-beta.3", a later build "0.3.0-beta.3-12-e92f9e2", without tags "0.3.0-dev-e92f9e2"
VERSION = re.compile(r"^pinglyscript (\d+\.\d+\.\d+(?:-beta\.\d+)?(?:-\d+-[0-9a-f]{7}|-dev-(?:[0-9a-f]{7}|unknown))?)$")
STAMP = re.compile(r"^Commit: ([0-9a-f]{7}|unknown)\. Built: \d{4}-\d\d-\d\d \d\d:\d\d:\d\d UTC\. From: .+\.$")
code, out = run("--version")
lines = out.splitlines()
if code != 0 or len(lines) != 2 or not VERSION.match(lines[0]) or not STAMP.match(lines[1]):
    problems.append("--version: wanted 'pinglyscript <full version>' and 'Commit: ... Built: ... From: ...' (exit %d):\n%s" % (code, out))
else:
    full = VERSION.match(lines[0]).group(1)
    commit = STAMP.match(lines[1]).group(1)
    tail = re.search(r"-(?:\d+|dev)-([0-9a-f]{7}|unknown)$", full)
    if tail and tail.group(1) != commit:
        problems.append("--version: the commit at the end of %s is not the commit %s" % (full, commit))
    for alias in (["version"], ["-V"]):
        if run(*alias) != (0, out):
            problems.append("%s must print the same as --version" % alias[0])
    code, vj = run("version", "--json")
    vj = json.loads(vj)
    if code != 0 or vj.get("version") != full or vj.get("commit") != commit or vj.get("tool") != "pinglyscript" \
            or not vj.get("built", "").endswith(" UTC") or not vj.get("build_source"):
        problems.append("version --json: wrong answer:\n%s" % vj)
    code, cap = run("capabilities")
    if cap.splitlines()[:2] != lines:
        problems.append("capabilities must start with the same two lines as --version:\n%s" % cap)
    if data.get("version") != full or data.get("commit") != commit or "version" not in data.get("commands", []):
        problems.append("capabilities --json must carry the same version and commit as --version and list the version command")
expect("version takes no file", ["version", "x.lsl"], 2, [
    "usage error: version takes no file.",
    "Run \"pinglyscript help\" for the commands.",
])

code, out = run("help")
if code != 0 or "SIMULATION" not in out or "NOT\nSecond Life" not in out:
    problems.append("help must say clearly that the sandbox is a simulation, not Second Life:\n" + out)

# a console tool: it loads QtCore and nothing of Qt's window parts (F1 of the Script Lab test report: the .exe
# stopped with "Qt6Gui.dll was not found"). objdump lists NEEDED (Linux) or "DLL Name" (Windows); skipped without it.
try:
    dump = subprocess.run(["objdump", "-p", TOOL], capture_output=True, text=True, timeout=60).stdout
except (OSError, subprocess.SubprocessError):
    dump = ""
if dump:
    loaded = [l.split()[-1] for l in dump.splitlines() if l.strip().startswith(("NEEDED", "DLL Name:"))]
    window_parts = [n for n in loaded if any(q in n for q in ("Qt6Gui", "Qt6Widgets", "Qt6OpenGL", "Qt6Network"))]
    if not any("Qt6Core" in n for n in loaded) or window_parts:
        problems.append("pinglyscript must load QtCore only, not: %s (all: %s)" % (", ".join(window_parts), ", ".join(loaded)))

if problems:
    print("\n\n".join(problems))
    sys.exit(1)
print("pinglyscript: all checks passed")
