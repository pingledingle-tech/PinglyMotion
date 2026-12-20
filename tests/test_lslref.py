#!/usr/bin/env python3
"""tools/firestorm/compare_lsl_chat.py and tools/firestorm/lsl_questions.lsl (WP-08, part 5): the question script
compiles and answers in the sandbox, the comparison tells SAME, DIFFERENT, ONLY-SL, ONLY-BOX, KNOWN and STALE
apart, and refuses private-looking text.
Usage: test_lslref.py <path of pinglyscript>
Licensed under the GNU General Public License version 2 or later."""
import json
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.abspath(sys.argv[1])
SCRIPT = os.path.join(ROOT, "tools", "firestorm", "lsl_questions.lsl")
COMPARE = os.path.join(ROOT, "tools", "firestorm", "compare_lsl_chat.py")
env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
problems = []


def want(cond, text):
    if not cond:
        problems.append(text)


def compare_full(chat_lines, *extra, name="chat.txt"):
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, name)
        with open(path, "w", encoding="utf-8") as f:
            f.write("\n".join(chat_lines) + "\n")
        p = subprocess.run([sys.executable, COMPARE, path, "--pinglyscript", TOOL, *extra], capture_output=True, text=True, timeout=300, env=env)
        saved = None
        if "--save" in extra:
            saved = open(extra[extra.index("--save") + 1], encoding="utf-8").read()
    return p.returncode, p.stdout.replace("\r\n", "\n").splitlines(), saved


def compare(chat_lines, *extra):
    code, out, _ = compare_full(chat_lines, *extra)
    return code, out


# the script compiles without findings and answers in the sandbox
p = subprocess.run([TOOL, "check", SCRIPT], capture_output=True, text=True, env=env)
want(p.returncode == 0 and "0 errors, 0 warnings" in p.stdout, "lsl_questions.lsl must check clean:\n" + p.stdout)
with tempfile.TemporaryDirectory() as tmp:
    test = os.path.join(tmp, "touch.json")
    json.dump({"seconds": 60, "inputs": [{"at": 1, "type": "touch"}]}, open(test, "w"))
    p = subprocess.run([TOOL, "run", SCRIPT, "--test", test, "--json"], capture_output=True, text=True, env=env)
log = json.loads(p.stdout)["answer"]["log"]
said = [e["text"] for e in log if e.get("type") == "owner_say"]
want("LSLREF|#|done" in said, "the question script must end with LSLREF|#|done in the sandbox")
want(len([s for s in said if s.startswith("LSLREF|")]) >= 40, "the question script must ask at least 40 questions")
want(all(len(s) <= 1024 for s in said if s.startswith("LSLREF|long_1022")), "long_1022 must fit")
chat = ["[12:00]  Test box: " + s for s in said]

# every answer the same: exit 0
code, out = compare(chat)
want(code == 0 and out[-1].startswith("RESULT: ") and " 0 DIFFERENT, 0 ONLY-SL, 0 ONLY-BOX, 0 KNOWN, 0 STALE" in out[-1], "all the same must pass (exit %d):\n%s" % (code, "\n".join(out)))
want("SAME float_0.1 = 0.100000" in out, "float_0.1 must be listed as SAME:\n" + "\n".join(out))
want(any(l.startswith("SAME long_1024 = received ") for l in out), "long answers are the length received:\n" + "\n".join(out))

# a different answer, a missing one, an extra one
edited = [l.replace("LSLREF|wait_sleep_0.5|0.500000", "LSLREF|wait_sleep_0.5|0.6") for l in chat if "LSLREF|md5|" not in l]
edited.append("[12:01]  Test box: LSLREF|only_in_sl|42")
code, out = compare(edited)
want(code == 1, "a difference must fail, exit %d" % code)
want("DIFFERENT wait_sleep_0.5: Second Life says '0.6', the sandbox says '0.500000'" in out, "DIFFERENT line:\n" + "\n".join(out))
want(any(l.startswith("ONLY-BOX md5:") for l in out), "ONLY-BOX line:\n" + "\n".join(out))
want("ONLY-SL only_in_sl: Second Life says '42', the sandbox gave no answer" in out, "ONLY-SL line:\n" + "\n".join(out))

# the known list covers a difference, and a stale line fails
with tempfile.TemporaryDirectory() as tmp:
    known = os.path.join(tmp, "known.txt")
    open(known, "w").write("# c\nwait_sleep_0.5 deliberate a test reason\nmd5 unresolved not asked in the copy\nonly_in_sl unresolved test\n")
    code, out = compare(edited, "--known", known)
    want(code == 0, "known differences must pass, exit %d:\n%s" % (code, "\n".join(out)))
    want(any(l.startswith("KNOWN wait_sleep_0.5 (deliberate: a test reason)") for l in out), "KNOWN line:\n" + "\n".join(out))
    code, out = compare(chat, "--known", known)
    want(code == 1 and any(l.startswith("STALE wait_sleep_0.5") for l in out), "a stale known line must fail:\n" + "\n".join(out))
    open(known, "w").write("wait_sleep_0.5 maybe no good state\n")
    code, out = compare(chat, "--known", known)
    want(code == 1 and out[0].startswith("FAIL ") and "<fixed|deliberate|unresolved>" in out[0], "a bad known line must fail:\n" + "\n".join(out))

    # --save writes a recorded file that can be compared again
    saved = os.path.join(tmp, "rec.lslref")
    code, out, text = compare_full(chat, "--save", saved, "--viewer", "Test viewer 1", "--date", "2026-11-30")
    want(code == 0 and text and text.startswith("# Recorded answers of Second Life") and "# viewer: Test viewer 1\n# date: 2026-11-30\n# source: recorded\n" in text and "float_0.1|0.100000\n" in text, "save:\n" + str(text))
    p = subprocess.run([sys.executable, COMPARE, saved, "--pinglyscript", TOOL], capture_output=True, text=True, timeout=300, env=env)
    want(p.returncode == 0, "the saved file must compare as the same:\n" + p.stdout)

# nothing private is written
for bad in ("LSLREF|x|mail me at someone" + "@" + "example.org", "LSLREF|x|see https://example.org/page", "LSLREF|x|a2e76fcd-9360-4f6d-a924-000000000001"):
    code, out = compare(chat + ["[12:02]  Test box: " + bad])
    want(code == 1 and out[0].startswith("FAIL ") and "looks like an e-mail address, a web address or a key" in out[0], "private-looking text must be refused: %r\n%s" % (bad, "\n".join(out)))
code, out = compare(["nothing here"])
want(code == 1 and out[0] == "FAIL No LSLREF line in the input.", "an input without answers must fail:\n" + "\n".join(out))

# the other question scripts (pathfinding; god mode, protected linkset data, materials, day offset): each checks
# clean, ends with done in the sandbox, and compares as the same with --script
for part, least in (("lsl_questions_pathfinding.lsl", 15), ("lsl_questions_misc.lsl", 20)):
    other = os.path.join(ROOT, "tools", "firestorm", part)
    p = subprocess.run([TOOL, "check", other], capture_output=True, text=True, env=env)
    # the three god-mode functions of the misc script are asked on purpose: the lint says so (19 Dec 2026), nothing else
    clean = "0 errors, 3 warnings" in p.stdout and p.stdout.count("god-mode") == 3 if part.endswith("misc.lsl") else "0 errors, 0 warnings" in p.stdout
    want(p.returncode == 0 and clean, part + " must check clean:\n" + p.stdout)
    with tempfile.TemporaryDirectory() as tmp:
        test = os.path.join(tmp, "touch.json")
        json.dump({"seconds": 60, "inputs": [{"at": 1, "type": "touch"}]}, open(test, "w"))
        p = subprocess.run([TOOL, "run", other, "--test", test, "--json"], capture_output=True, text=True, env=env)
    said = [e["text"] for e in json.loads(p.stdout)["answer"]["log"] if e.get("type") == "owner_say"]
    want("LSLREF|#|done" in said, part + " must end with LSLREF|#|done in the sandbox")
    want(len([s for s in said if s.startswith("LSLREF|")]) >= least, "%s must ask at least %d questions" % (part, least))
    code, out = compare(["[12:00]  Test box: " + s for s in said], "--script", other)
    want(code == 0 and " 0 DIFFERENT, 0 ONLY-SL, 0 ONLY-BOX, 0 KNOWN, 0 STALE" in out[-1], "%s must compare as the same (exit %d):\n%s" % (part, code, "\n".join(out)))
    code, out = compare(["[12:00]  Test box: " + s for s in said])
    want(code == 1, part + " answers against the first question script must not pass")

# the event and time questions: check without errors (one warning: the 0.01 s timer is the question), compare as
# the same with --script, and stop on the 66th listen with the sandbox's run-time error (a test file cannot ask for
# that, so tools/firestorm/lsl_questions_events.pinglytest.json ends before it)
events = os.path.join(ROOT, "tools", "firestorm", "lsl_questions_events.lsl")
p = subprocess.run([TOOL, "check", events], capture_output=True, text=True, env=env)
want(p.returncode == 0 and "0 errors, 3 warnings" in p.stdout and "timer-too-fast" in p.stdout and p.stdout.count("warning deprecated:") == 2, "lsl_questions_events.lsl must check with the timer warning and its two deprecated calls:\n" + p.stdout)
with tempfile.TemporaryDirectory() as tmp:
    test = os.path.join(tmp, "touch.json")
    json.dump({"seconds": 60, "inputs": [{"at": 1, "type": "touch"}]}, open(test, "w"))
    p = subprocess.run([TOOL, "run", events, "--test", test, "--json"], capture_output=True, text=True, env=env)
log = json.loads(p.stdout)["answer"]["log"]
said = [e["text"] for e in log if e.get("type") == "owner_say"]
asked = [s for s in said if s.startswith("LSLREF|")]
want(len(asked) >= 25, "lsl_questions_events.lsl must ask at least 25 questions, asked %d" % len(asked))
for line in ("LSLREF|link_order|abc", "LSLREF|state_order|exit_default,entry_second", "LSLREF|listen_65|65"):
    want(line in said, "lsl_questions_events.lsl must say " + line)
want(not any(s.startswith("LSLREF|listen_66") for s in said) and "LSLREF|#|done" not in said,
     "lsl_questions_events.lsl must stop at the 66th listen in the sandbox")
want(any(e.get("type") == "error" and "Too many listens" in e.get("message", "") for e in log),
     "the 66th listen must stop lsl_questions_events.lsl with the run-time error")
code, out = compare(["[12:00]  Test box: " + s for s in said], "--script", events)
want(code == 0 and " 0 DIFFERENT, 0 ONLY-SL, 0 ONLY-BOX, 0 KNOWN, 0 STALE" in out[-1] and any(o.startswith("NOTE the sandbox script stopped") for o in out),
     "lsl_questions_events.lsl must compare as the same and note the stop (exit %d):\n%s" % (code, "\n".join(out)))
# the answers recorded in Second Life on 10 Dec 2026 compare as the same (the two differences found are fixed)
code, out, _ = compare_full(open(os.path.join(ROOT, "reference", "lsl", "firestorm_2026-12-10_events.lslref"), encoding="utf-8").read().split("\n"),
                         "--script", events, "--known", os.path.join(ROOT, "reference", "lsl", "known_events.txt"), name="rec.lslref")
want(code == 0 and "RESULT: 29 SAME, 0 DIFFERENT" in out[-1], "the recorded event answers must compare as the same (exit %d):\n%s" % (code, "\n".join(out)))
p = subprocess.run([TOOL, "run", "--test", os.path.join(ROOT, "tools", "firestorm", "lsl_questions_events.pinglytest.json")], capture_output=True, text=True, env=env)
want(p.returncode == 0 and "RESULT run: PASS" in p.stdout, "lsl_questions_events.pinglytest.json must pass:\n" + p.stdout[-800:])

# the limits questions (forced delays not measured before, llDialog limits, chat throttles; 18 Dec 2026): check
# with only the deprecation warnings, end with done, compare as the same, and count the flood lines instead of
# comparing them one by one (the sandbox drops llSay lines above 200 in 10 seconds, llOwnerSay lines it keeps)
limits = os.path.join(ROOT, "tools", "firestorm", "lsl_questions_limits.lsl")
p = subprocess.run([TOOL, "check", limits], capture_output=True, text=True, env=env)
want(p.returncode == 0 and "0 errors, 9 warnings" in p.stdout and "not-simulated" in p.stdout,
     "lsl_questions_limits.lsl must check with only the deprecation warnings:\n" + p.stdout)
with tempfile.TemporaryDirectory() as tmp:
    test = os.path.join(tmp, "touch.json")
    json.dump({"seconds": 180, "inputs": [{"at": 1, "type": "touch"}]}, open(test, "w"))
    p = subprocess.run([TOOL, "run", limits, "--test", test, "--json"], capture_output=True, text=True, env=env)
log = json.loads(p.stdout)["answer"]["log"]
said = [e["text"] for e in log if e.get("type") == "owner_say" or (e.get("type") == "say" and e.get("channel") == 0)]
asked = {s.split("|")[1] for s in said if s.startswith("LSLREF|") and "|count_" not in s}
want(len(asked) >= 40, "lsl_questions_limits.lsl must ask at least 40 questions, asked %d" % len(asked))
for line in ("LSLREF|wait_dialog_ok|1.000000", "LSLREF|wait_dialog_13_buttons|0.000000", "LSLREF|wait_instant_message|2.000000", "LSLREF|#|done"):
    want(line in said, "lsl_questions_limits.lsl must say " + line)
code, out = compare(["[12:00]  Test box: " + s for s in said], "--script", limits)
want(code == 0 and " 0 DIFFERENT, 0 ONLY-SL, 0 ONLY-BOX, 0 KNOWN, 0 STALE" in out[-1], "lsl_questions_limits.lsl must compare as the same (exit %d):\n%s" % (code, "\n".join(out)))
want("SAME count_owner_say = received 250 lines" in out and "SAME count_say = received 200 lines" in out,
     "the flood lines must be counted:\n" + "\n".join(out))
# fewer lines arriving in Second Life is a difference in the count, not 50 missing answers
fewer = ["[12:00]  Test box: " + s for s in said if not s.startswith("LSLREF|count_say_1")]
code, out = compare(fewer, "--script", limits)
want(code == 1 and "DIFFERENT count_say: Second Life says 'received 89 lines', the sandbox says 'received 200 lines'" in out and "ONLY-BOX" not in out[-1].split(",")[2],
     "a smaller count must be one DIFFERENT line:\n" + "\n".join(out))
p = subprocess.run([TOOL, "run", "--test", os.path.join(ROOT, "tools", "firestorm", "lsl_questions_limits.pinglytest.json")], capture_output=True, text=True, env=env)
want(p.returncode == 0 and "RESULT run: PASS" in p.stdout, "lsl_questions_limits.pinglytest.json must pass:\n" + p.stdout[-800:])

# the object lifecycle questions (WP-09): steps by hand in Second Life, the same steps in a test file (--test)
life = os.path.join(ROOT, "tools", "firestorm", "lsl_questions_lifecycle.lsl")
life_test = os.path.join(ROOT, "tools", "firestorm", "lsl_questions_lifecycle.json")
life_known = os.path.join(ROOT, "reference", "lsl", "known_lifecycle.txt")
p = subprocess.run([TOOL, "check", life], capture_output=True, text=True, env=env)
want(p.returncode == 0 and "0 errors, 0 warnings" in p.stdout, "lsl_questions_lifecycle.lsl must check clean:\n" + p.stdout)
p = subprocess.run([TOOL, "run", "--test", life_test, "--json"], capture_output=True, text=True, env=env)
said = [e["text"] for e in json.loads(p.stdout)["answer"]["log"] if e.get("type") == "owner_say"]
for line in ("LSLREF|rez_avatar_key|new", "LSLREF|rez_avatar_global_touches|1",
             "LSLREF|touch2_same_key|same", "LSLREF|start2_global_touches|0", "LSLREF|start2_had_listen|0",
             "LSLREF|start2_lsd_touches|1", "LSLREF|rez_object_global_touches|1", "LSLREF|rez_object_had_listen|1",
             "LSLREF|rez_object_param|7", "LSLREF|rez_object_start_string|[SN-1]", "LSLREF|object_rez|1",
             "LSLREF|rez_new_owner_key|new", "LSLREF|rez_new_owner_global_touches|1", "LSLREF|rez_new_owner_copy|0",
             "LSLREF|rez_new_owner_transfer|1", "LSLREF|changed_owner|same"):
    want(line in said, "the lifecycle steps must answer %s in the sandbox:\n%s" % (line, "\n".join(said)))
# the shift-copy restarts the copy's script (the owner's run, 5 Dec 2026): no answer comes from a copy that kept its state
want(not any(s.startswith("LSLREF|touch2_new_") for s in said), "a copy must restart its script, not keep the old key:\n" + "\n".join(said))
chat = ["[07:00]  Q box: " + s for s in said if not s.startswith("LSLREF|rez_at_start_")]  # Second Life has no such line
# the sandbox against itself: only the deliberate lines of the known list apply (the others are Second Life's answers)
life_known_all = life_known
life_known = os.path.join(tempfile.mkdtemp(), "known_deliberate.txt")
with open(life_known, "w", encoding="utf-8") as f:
    f.writelines(l for l in open(life_known_all, encoding="utf-8") if " deliberate " in l)
code, out = compare(chat, "--test", life_test, "--known", life_known)
want(code == 0 and " 0 DIFFERENT, 0 ONLY-SL, 0 ONLY-BOX, 6 KNOWN, 0 STALE" in out[-1], "the lifecycle answers must compare as the same (exit %d):\n%s" % (code, "\n".join(out)))
code, out = compare([c.replace("rez_object_global_touches|1", "rez_object_global_touches|0") for c in chat], "--test", life_test, "--known", life_known)
want(code == 1 and "DIFFERENT rez_object_global_touches: Second Life says '0', the sandbox says '1'" in out, "a changed global must show as DIFFERENT:\n" + "\n".join(out))

# the first lifecycle recording in Second Life (Firestorm, 5 Dec 2026): only the listed differences
recorded = os.path.join(ROOT, "reference", "lsl", "firestorm_lifecycle_2026-12-05.lslref")
p = subprocess.run([sys.executable, COMPARE, recorded, "--pinglyscript", TOOL, "--test", life_test, "--known", life_known_all], capture_output=True, text=True, timeout=300, env=env)
want(p.returncode == 0 and "0 DIFFERENT, 0 ONLY-SL, 0 ONLY-BOX" in p.stdout, "firestorm_lifecycle_2026-12-05.lslref must compare clean:\n" + p.stdout)
want("0 STALE" in p.stdout, "known_lifecycle.txt must have no stale line:\n" + p.stdout)
# the owner's measured answers the sandbox now gives too: an object rezzed by another object keeps its state
for line in ("SAME rez_avatar_global_touches = 1", "SAME rez_new_owner_global_touches = 1", "SAME changed_owner = same", "SAME rez_new_owner_copy = 0",
             "SAME rez_object_param = 7", "SAME rez_object_start_string = [SN-1]", "SAME rez_object_key = new",
             "SAME rez_object_global_touches = 1", "SAME rez_object_lsd_touches = 1", "SAME rez_object_had_listen = 1", "SAME object_rez = 1"):
    want(line in p.stdout.splitlines(), "the Firestorm answer must be SAME: %s\n%s" % (line, p.stdout))

# the first recording in Second Life (Firestorm, 4 Dec 2026) compares with no unexplained difference
recorded = os.path.join(ROOT, "reference", "lsl", "firestorm_2026-12-04.lslref")
known_real = os.path.join(ROOT, "reference", "lsl", "known.txt")
p = subprocess.run([sys.executable, COMPARE, recorded, "--pinglyscript", TOOL, "--known", known_real], capture_output=True, text=True, timeout=300, env=env)
want(p.returncode == 0 and "0 DIFFERENT, 0 ONLY-SL, 0 ONLY-BOX" in p.stdout, "firestorm_2026-12-04.lslref must compare clean:\n" + p.stdout)
for line in ("SAME float_big = 100000000000000000000.000000", "SAME float_equal = 0", "SAME wait_dialog = 1.000000",
             "SAME list_csv = 1, 2.500000, a, <1.000000, 2.000000, 3.000000>"):
    want(line in p.stdout.splitlines(), "the Firestorm answer must be SAME: %s\n%s" % (line, p.stdout))

# the rules behind those fixes, worked out by hand: 7 significant digits, then the decimals; float sums held wide
# until stored; llList2CSV with 6 decimals for vectors; llDialog sleeps 1 second
RULES = r"""default { touch_start(integer n) {
    llOwnerSay("A|" + (string)123456.789);
    llOwnerSay("B|" + (string)16777217.0);
    llOwnerSay("C|" + (string)-1.0e20);
    llOwnerSay("D|" + (string)0.9999999);
    llOwnerSay("E|" + (string)<123456.789, 0.5, -0.0000001>);
    float a = 0.1; float b = 0.2; float c = a + b;
    llOwnerSay("F|" + (string)(a + b == 0.3) + "," + (string)(c == 0.3) + "," + (string)(a + b > 0.3));
    llOwnerSay("G|" + llList2CSV([ZERO_ROTATION]) + "|" + llDumpList2String([<1.0, 2.0, 3.0>], ";"));
    float t = llGetTime(); llDialog(llGetOwner(), "x", ["ok"], -5); llOwnerSay("H|" + (string)(llGetTime() - t));
} }"""
with tempfile.TemporaryDirectory() as tmp:
    script = os.path.join(tmp, "rules.lsl")
    open(script, "w", encoding="utf-8").write(RULES)
    test = os.path.join(tmp, "touch.json")
    json.dump({"seconds": 10, "inputs": [{"at": 1, "type": "touch"}]}, open(test, "w"))
    p = subprocess.run([TOOL, "run", script, "--test", test, "--json"], capture_output=True, text=True, env=env)
said = [e["text"] for e in json.loads(p.stdout)["answer"]["log"] if e.get("type") == "owner_say"]
for line in ("A|123456.800000", "B|16777220.000000", "C|-100000000000000000000.000000", "D|1.000000",
             "E|<123456.80000, 0.50000, 0.00000>", "F|0,1,0", "G|<0.000000, 0.000000, 0.000000, 1.000000>|<1.00000, 2.00000, 3.00000>",
             "H|1.000000"):
    want(line in said, "rule answer %s, the sandbox said:\n%s" % (line, "\n".join(said)))

if problems:
    print("\n\n".join(problems))
    sys.exit(1)
print("lslref: ok")
