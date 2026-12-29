#!/usr/bin/env python3
"""WP-20: SLua scripts (.luau, Second Life's Lua) in the command-line tool pinglyscript (docs/SCRIPT_CLI.md, "SLua"):
check (Linden Lab's engine compiles, the SLua lint warns) and run (the same sandbox, test files and expectations as LSL),
with exact lines and exit codes on the files in tests/pinglyscript/slua_*. A build without the SLua engine must say so.
Usage: test_pinglyscript_slua.py <path of pinglyscript>
Licensed under the GNU General Public License version 2 or later."""
import json
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.abspath(sys.argv[1])
HERE = os.path.join(ROOT, "tests", "pinglyscript")
env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
problems = []
SIMULATION = "Simulation: a sandbox with a simulated clock, not Second Life. Test the final script in Second Life too."


def run(*args, stdin=None):
    p = subprocess.run([TOOL, *args], capture_output=True, text=True, timeout=120, env=env, cwd=HERE, input=stdin)
    return p.returncode, p.stdout.replace("\r\n", "\n")


def findings(out):
    return [l for l in out.splitlines() if not l.startswith(("LOG ", "END ", "MEMORY ", "SCRIPTS ", "RLV held: ")) and l != SIMULATION]


def expect(name, args, code, lines, stdin=None):
    got_code, out = run(*args, stdin=stdin)
    got = findings(out)
    if got_code != code or got != lines:
        problems.append("%s: exit %d (wanted %d)\n  got:\n    %s\n  wanted:\n    %s"
                        % (name, got_code, code, "\n    ".join(got), "\n    ".join(lines)))
    return out


def expect_run(name, args, count):
    """a run that meets all its expectations: the EXPECT lines (checked by their start) and the RESULT line"""
    code, out = run(*args)
    got = findings(out)
    starts = ["EXPECT ok expect %d " % (i + 1) for i in range(count)]
    ok = code == 0 and len(got) == count + 1 and all(g.startswith(s) for g, s in zip(got, starts)) \
        and got[-1] == "RESULT run: PASS (%d of %d expectations met, 0 errors) [simulated]" % (count, count)
    if not ok:
        problems.append("%s: exit %d\n  got:\n    %s" % (name, code, "\n    ".join(got)))
    return out


code, out = run("capabilities", "--json")
caps = json.loads(out)

if not caps["slua"]:
    # a build without the engine (PINGLYMOTION_LUA off): every SLua file gets one clear error
    if caps["languages"] != ["lsl"] or caps["slua_lint_ids"] != []:
        problems.append("capabilities without SLua: wrong answer:\n" + out)
    expect("check without the engine", ["check", "slua_hello.luau"], 1, [
        "slua_hello.luau:1:1: error compile: SLua is not in this build of the script checker (it was built without the SLua engine, PINGLYMOTION_LUA).",
        "RESULT check: FAIL (1 error, 0 warnings in 1 file) [syntax-checked]",
    ])
    expect("a .lua file is SLua without the flag", ["check", "slua_ext.lua"], 1, [
        "slua_ext.lua:1:1: error compile: SLua is not in this build of the script checker (it was built without the SLua engine, PINGLYMOTION_LUA).",
        "RESULT check: FAIL (1 error, 0 warnings in 1 file) [syntax-checked]",
    ])
    expect("run without the engine", ["run", "slua_hello.luau"], 1, [
        "slua_hello.luau: error run: \"language\": \"slua\" needs the SLua engine, and this build was made without it (PINGLYMOTION_LUA).",
        "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
    ])
else:
    if caps["languages"] != ["lsl", "slua"] or len(caps["slua_engine"]) != 40 \
            or caps["slua_lint_ids"] != ["slua-unknown-function", "slua-removed", "slua-arguments", "slua-unknown-event", "slua-nil-iterate", "slua-type"]:
        problems.append("capabilities with SLua: wrong answer:\n" + out)

    # ---- check ----
    expect("check", ["check", "slua_lint.luau", "slua_bad.luau", "slua_hello.luau"], 1, [
        "slua_lint.luau:1:12: warning slua-removed: TRUE does not exist in SLua (it is nil there). Write true.",
        "slua_lint.luau:2:4: warning slua-removed: ll.SetTimerEvent is not in SLua's ll table: use LLTimers:every(seconds, function) or LLTimers:once(...), or llcompat.SetTimerEvent.",
        "slua_lint.luau:3:1: warning slua-arguments: ll.OwnerSay takes 1 argument (Text), but gets 2.",
        "slua_lint.luau:4:4: warning slua-unknown-function: There is no function ll.NoSuchThing in SLua.",
        "slua_lint.luau:5:13: warning slua-removed: SLua has no state_entry event: the code at the top of the script runs when the script starts.",
        "slua_lint.luau:6:13: warning slua-unknown-event: SLua's LLEvents has no event named \"tuch_start\". Did you mean \"touch_start\"?",
        "slua_bad.luau:2:16: error compile: Expected ')' (to close '(' at column 12), got <eof>",
        "RESULT check: FAIL (1 error, 6 warnings in 3 files) [syntax-checked]",
    ])
    expect("nil to pairs, ipairs and a loop", ["check", "slua_nil.luau"], 0, [
        "slua_nil.luau:3:19: warning slua-nil-iterate: pairs gets nil here, so it fails when it runs.",
        "slua_nil.luau:5:20: warning slua-nil-iterate: ipairs gets nil here, so it fails when it runs.",
        "slua_nil.luau:6:19: warning slua-nil-iterate: pairs gets nil here, so it fails when it runs.",
        "slua_nil.luau:8:13: warning slua-nil-iterate: This loop goes over nil, so it fails when it runs.",
        "RESULT check: PASS (0 errors, 4 warnings in 1 file) [syntax-checked]",
    ])
    expect("did you mean", ["check", "slua_typo.luau"], 0, [
        "slua_typo.luau:2:4: warning slua-unknown-function: There is no function ll.ownersay in SLua. Did you mean ll.OwnerSay?",
        "slua_typo.luau:3:4: warning slua-unknown-function: There is no function ll.OwnrSay in SLua. Did you mean ll.OwnerSay?",
        "slua_typo.luau:5:4: warning slua-unknown-function: There is no function ll.NoSuchThing in SLua.",
        "slua_typo.luau:6:13: warning slua-unknown-event: SLua's LLEvents has no event named \"touch_strat\". Did you mean \"touch_start\"?",
        "slua_typo.luau:7:13: warning slua-unknown-event: SLua's LLEvents has no event named \"tuch_start\". Did you mean \"touch_start\"?",
        "slua_typo.luau:8:13: warning slua-unknown-event: SLua's LLEvents has no event named \"Listen\". Did you mean \"listen\"?",
        "slua_typo.luau:9:13: warning slua-unknown-event: SLua's LLEvents has no event named \"zzzzzzzzzz\".",
        "RESULT check: PASS (0 errors, 7 warnings in 1 file) [syntax-checked]",
    ])
    # an untyped parameter that a call leaves out is no fault; a typed one is (never "at least N arguments" for the first)
    expect("no false argument count", ["check", "slua_count.luau"], 0, [
        "slua_count.luau:6:1: warning slua-type: Argument count mismatch. Function 'typed' expects 3 arguments, but only 2 are specified",
        "RESULT check: PASS (0 errors, 1 warning in 1 file) [syntax-checked]",
    ])
    expect("check stdin with --language", ["check", "--language", "slua", "-"], 0,
           ["RESULT check: PASS (0 errors, 0 warnings in 1 file) [syntax-checked]"], stdin='ll.OwnerSay("hi")\n')
    expect("a .lua file is SLua without the flag", ["check", "slua_ext.lua"], 0,
           ["RESULT check: PASS (0 errors, 0 warnings in 1 file) [syntax-checked]"])
    expect("an SLua file read as LSL", ["check", "--language", "lsl", "slua_hello.luau"], 1, [
        "slua_hello.luau:1:23: error compile: Unexpected character ':'.",
        "RESULT check: FAIL (1 error, 0 warnings in 1 file) [syntax-checked]",
    ])
    expect("bad --language", ["check", "--language", "python", "slua_hello.luau"], 2, [
        "usage error: --language must be lsl or slua (Second Life's Lua). Without it .luau, .slua and .lua files are SLua.",
        "Run \"pinglyscript help\" for the commands.",
    ])
    code, out = run("check", "--json", "slua_lint.luau")
    data = json.loads(out)
    f = data["files"][0]
    if code != 0 or f["language"] != "slua" or f["warnings"] != 6 or f["findings"][2] != {
            "file": "slua_lint.luau", "line": 3, "column": 1, "severity": "warning", "code": "slua-arguments",
            "message": "ll.OwnerSay takes 1 argument (Text), but gets 2."}:
        problems.append("check --json: wrong answer (exit %d):\n%s" % (code, out))

    # ---- the type check (Luau's own, with Linden Lab's definitions) ----
    expect("type check", ["check", "slua_types.luau"], 0, [
        "slua_types.luau:2:13: warning slua-type: Expected this to be 'string', but got 'number'",
        "slua_types.luau:3:27: warning slua-type: Expected this to be 'string', but got 'boolean'",
        "slua_types.luau:4:11: warning slua-type: Expected this to be 'vector', but got 'number'",
        "slua_types.luau:5:11: warning slua-type: Expected this to be 'vector', but got 'number'",
        "slua_types.luau:7:1: warning slua-type: Key 'a' not found in table 't'",
        "slua_types.luau:8:11: warning slua-type: Unknown global 'cout'; consider assigning to it first",
        "RESULT check: PASS (0 errors, 6 warnings in 1 file) [syntax-checked]",
    ])
    code, out = run("check", "--strict", "slua_types.luau")
    if code != 1 or "RESULT check: FAIL" not in out:
        problems.append("type check --strict: the warnings must fail it (exit %d):\n%s" % (code, out))
    expect("type check, a script asks for no check", ["check", "--language", "slua", "-"], 0,
           ["RESULT check: PASS (0 errors, 0 warnings in 1 file) [syntax-checked]"], stdin="--!nocheck\nll.OwnerSay(42)\n")
    # the measured probes: every type warning must be on a call that Second Life (Aditi) answered with an error
    code, out = run("check", "--json", "slua_measured.luau")
    warned = {f["line"] for f in json.loads(out)["files"][0]["findings"] if f["code"] == "slua-type"}
    with open(os.path.join(HERE, "slua_measured.json"), encoding="utf-8") as fh:
        said = [e["said"] for e in json.load(fh)["expect"] if "said" in e]
    with open(os.path.join(HERE, "slua_measured.luau"), encoding="utf-8") as fh:
        source = fh.read().splitlines()
    wrong = []
    for number, text in enumerate(source, 1):
        if not text.startswith('show("'):
            continue
        probe = text.split('"')[1] + (" compat " if text.rstrip().endswith(", true)") else " ")
        answers = [x for x in said if x.startswith(probe)]
        failed = any(x[len(probe):].startswith("!!") for x in answers)
        if number in warned and not failed:
            wrong.append("line %d (%s): a type warning, but Second Life ran it: %s" % (number, probe.strip(), answers))
    if not warned or wrong:
        problems.append("type check of the measured probes:\n  " + "\n  ".join(wrong or ["no type warning at all:\n" + out]))

    # ---- run ----
    out = expect_run("run hello", ["run", "slua_hello.luau", "--test", "slua_hello.json"], 8)
    for line in ['LOG t=1.000 event args=["1"] name="touch_start"', 'LOG t=1.000 say channel=0 text="Touched by Owner (1)"',
                 'LOG t=0.000 timer_set by="LLTimers" seconds=2']:
        if line not in out.splitlines():
            problems.append("run hello: missing log line %s\n%s" % (line, out))
    expect_run("run values", ["run", "slua_values.luau", "--test", "slua_values.json"], 14)
    # 81 probes the rezless project measured in Second Life (Aditi) for SLua: the sandbox must answer each the same
    expect_run("run the measured probes", ["run", "slua_measured.luau", "--test", "slua_measured.json"], 82)
    expect_run("run LSL and SLua in one object", ["run", "--test", "slua_pair.json"], 5)
    # a link message sent by an LSL script in the root as it starts reaches the SLua script of a child prim, which starts
    # after it (the message waits until the SLua script's top-level code has registered its handler)
    expect_run("run start order", ["run", "--test", "slua_order.json"], 4)
    expect_run("run reset", ["run", "slua_reset.luau", "--test", "slua_reset.json"], 4)
    expect("run error", ["run", "slua_error.luau", "--test", "slua_error.json"], 1, [
        "EXPECT ok expect 1 {\"said\":\"start\"}",
        "EXPECT ok expect 2 {\"stopped\":true}",
        "slua_error.luau:4:1: error runtime-error: SLua error in the touch_start event: attempt to index nil with 'x'",
        "RESULT run: FAIL (2 of 2 expectations met, 1 error) [simulated]",
    ])
    expect("run memory", ["run", "slua_memory.luau"], 1, [
        "slua_memory.luau: error runtime-limit: Stack-Heap Collision: the script used more memory than it may have (262144 bytes for an SLua script) in the start of the script, so it was stopped.",
        "RESULT run: FAIL (0 of 0 expectations met, 1 error) [simulated]",
    ])
    expect("run endless loop", ["run", "--language", "slua", "-"], 1, [
        "<stdin>:1:1: error runtime-limit: One event of the script ran more than 500000 steps and was stopped (an endless loop? A limit of the sandbox, not of Second Life).",
        "RESULT run: FAIL (0 of 0 expectations met, 1 error) [simulated]",
    ], stdin="while true do end\n")
    expect("run compile error", ["run", "slua_bad.luau"], 1, [
        "slua_bad.luau:2:16: error compile: Expected ')' (to close '(' at column 12), got <eof>",
        "RESULT run: FAIL (0 of 0 expectations met, 1 error) [syntax-checked]",
    ])

if problems:
    print("\n\n".join(problems))
    sys.exit(1)
print("pinglyscript SLua: all checks passed" + ("" if caps["slua"] else " (this build has no SLua engine)"))
