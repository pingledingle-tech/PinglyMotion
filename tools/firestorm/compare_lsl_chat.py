#!/usr/bin/env python3
"""Compares the chat of the Second Life question script with the PinglyMotion sandbox (WP-08, part 5).

  python3 tools/firestorm/compare_lsl_chat.py <chat.txt | recorded.lslref> --pinglyscript <path> \
      [--script tools/firestorm/lsl_questions_<part>.lsl | --test tools/firestorm/lsl_questions_lifecycle.json] [--known reference/lsl/known.txt] [--save reference/lsl/firestorm_<date>.lslref] \
      [--viewer "Firestorm 7.1.14"] [--date 2026-11-30]

The input is the text copied from nearby chat after tools/firestorm/lsl_questions.lsl ran in Second Life,
or a .lslref file made earlier with --save. --script names the question script that ran in Second Life
(default tools/firestorm/lsl_questions.lsl; the other parts are lsl_questions_pathfinding.lsl,
lsl_questions_misc.lsl, lsl_questions_events.lsl and lsl_questions_limits.lsl). The SAME script runs in the sandbox (pinglyscript run, one
touch), and every answer is compared. A question script with several steps by hand (lsl_questions_lifecycle.lsl:
take, rez again, copy, reset) comes with a pinglyscript test file that does the same steps; --test names it
instead of --script, and the answers of every object in that run are read:

  SAME        the same answer
  DIFFERENT   Second Life and the sandbox answer differently (both are printed)
  ONLY-SL     Second Life answered, the sandbox did not (the script stopped there, or a function is missing)
  ONLY-BOX    the sandbox answered, the chat has no such line (the copy is incomplete)
  KNOWN       a difference that --known lists with a state: fixed, deliberate or unresolved, and a reason
  STALE       --known lists a difference that does not exist any more (fix the list)

The exit code is 1 for a DIFFERENT, ONLY-SL, ONLY-BOX or STALE line that --known does not cover, and for
input that must not be written. A chat line is "<time> <object name>: LSLREF|<id>|<value>"; only the text
from "LSLREF|" on is kept. The answers "long_<n>" are the length of the received line (from "LSLREF|" to its
end): it shows where Second Life cuts a message. The answers "count_<name>_<n>" (lsl_questions_limits.lsl: many lines
sent as fast as the script can) are counted, not compared one by one: they become one answer "count_<name>", the
number of lines that arrived (Second Life drops chat above its throttle). Lines said on channel 0 (llSay) are read
from the sandbox as well as llOwnerSay lines. With --save the recorded answers are written as a .lslref
file (source recorded; comment lines, then one "<id>|<value>" per line).

Nothing private is written: a line that looks like an e-mail address, a web address or a key (UUID) is
refused, so the user looks at the chat text before it goes into the public repository. The text from outside
is only read, never run. A pass or a difference here says what the sandbox does against what Second Life did
on one day with one viewer; it is not a verdict on any other script.
Licensed under the GNU General Public License version 2 or later."""
import argparse
import collections
import datetime
import json
import os
import re
import subprocess
import sys
import tempfile

MARK = "LSLREF|"
SCRIPT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "lsl_questions.lsl")
SUSPECT = re.compile(r"[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+\.[A-Za-z]{2,}|https?://|secondlife://|"
                     r"[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}")
STATES = ("fixed", "deliberate", "unresolved")
COUNTED = re.compile(r"^(count_[a-z0-9_]+?)_([0-9]+)$")
# simulated seconds the sandbox runs a question script after the touch (the limits script takes about 85)
SECONDS = {"lsl_questions_limits.lsl": 180}
MAX_INPUT = 2 * 1024 * 1024


def answers_from_lines(lines):
    """{id: value} from texts that start with LSLREF| (the "long_<n>" answers become the length received)"""
    out = {}
    counted = collections.OrderedDict()   # count_<name> -> the numbers <n> that arrived
    for line in lines:
        text = line.replace("\r", "")
        i = text.find(MARK)
        if i < 0:
            continue
        body = text[i:]
        ident, _, value = body[len(MARK):].partition("|")
        if not ident or ident == "#":
            continue
        if SUSPECT.search(value):
            raise ValueError("The answer %r looks like an e-mail address, a web address or a key. Look at the chat text before it goes into the repository." % ident)
        if ident.startswith("long_"):
            value = "received %d characters" % len(body.rstrip("\n"))
        many = COUNTED.match(ident)
        if many:
            counted.setdefault(many.group(1), set()).add(many.group(2))
            out.setdefault(many.group(1), None)   # keeps the place of the first line
            continue
        out.setdefault(ident, value)
    for ident, numbers in counted.items():
        out[ident] = "received %d lines" % len(numbers)
    return out


def read_input(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        text = f.read(MAX_INPUT + 1)
    if len(text) > MAX_INPUT:
        raise ValueError("The input is too large.")
    if not path.endswith(".lslref"):
        return answers_from_lines(text.split("\n"))
    out = {}  # a .lslref file
    for n, raw in enumerate(text.split("\n"), 1):
        line = raw.rstrip("\r")
        if not line.strip() or line.startswith("#"):
            continue
        ident, sep, value = line.partition("|")
        if not sep or not ident:
            raise ValueError("%s line %d: not an \"<id>|<value>\" line." % (path, n))
        out[ident] = value
    return out


def sandbox_answers(tool, script=SCRIPT, test=None):
    if test:  # the steps by hand, as a pinglyscript test file with its own objects
        p = subprocess.run([tool, "run", "--test", test, "--json"], capture_output=True, text=True, timeout=300)
    else:
        with tempfile.TemporaryDirectory() as tmp:
            touch = os.path.join(tmp, "touch.json")
            with open(touch, "w", encoding="utf-8") as f:
                json.dump({"seconds": SECONDS.get(os.path.basename(script), 60), "inputs": [{"at": 1, "type": "touch"}]}, f)
            p = subprocess.run([tool, "run", script, "--test", touch, "--json"], capture_output=True, text=True, timeout=300)
    try:
        data = json.loads(p.stdout)
    except ValueError:
        raise ValueError("pinglyscript gave no answer:\n" + p.stdout[:500])
    log = data.get("answer", {}).get("log", [])
    # what the owner sees in nearby chat: llOwnerSay and llSay on channel 0 (lsl_questions_limits.lsl)
    lines = [e.get("text", "") for e in log
             if e.get("type") == "owner_say" or (e.get("type") == "say" and e.get("channel") == 0)]
    out = answers_from_lines(lines)
    if not out:
        raise ValueError("The sandbox did not answer. Findings: " + json.dumps(data.get("findings", []))[:500])
    stopped = [e for e in log if e.get("type") in ("error", "limit", "unsupported")]
    return out, stopped


def read_known(path):
    known = {}
    if not path or not os.path.isfile(path):
        return known
    with open(path, encoding="utf-8") as f:
        for n, raw in enumerate(f, 1):
            line = raw.strip()
            if not line or line.startswith("#"):
                continue
            parts = line.split(None, 2)
            if len(parts) < 3 or parts[1] not in STATES:
                raise ValueError("%s line %d: write \"<id> <%s> <reason>\"." % (path, n, "|".join(STATES)))
            known[parts[0]] = (parts[1], parts[2])
    return known


def compare(sl, box, known):
    """(lines, number of failures)"""
    lines, bad = [], 0
    for ident in list(sl) + [i for i in box if i not in sl]:
        if ident in sl and ident in box:
            if sl[ident] == box[ident]:
                state, text = "SAME", "%s = %s" % (ident, sl[ident])
            else:
                state, text = "DIFFERENT", "%s: Second Life says %r, the sandbox says %r" % (ident, sl[ident], box[ident])
        elif ident in sl:
            state, text = "ONLY-SL", "%s: Second Life says %r, the sandbox gave no answer" % (ident, sl[ident])
        else:
            state, text = "ONLY-BOX", "%s: the sandbox says %r, the chat has no such line" % (ident, box[ident])
        if state != "SAME" and ident in known:
            lines.append("KNOWN %s (%s: %s) %s" % (ident, known[ident][0], known[ident][1], text.split(": ", 1)[-1]))
            continue
        if state == "SAME" and ident in known:
            lines.append("STALE %s: listed in the known differences but Second Life and the sandbox now agree" % ident)
            bad += 1
            continue
        lines.append("%s %s" % (state, text))
        if state != "SAME":
            bad += 1
    for ident in known:
        if ident not in sl and ident not in box:
            lines.append("STALE %s: listed in the known differences but no question has this id" % ident)
            bad += 1
    return lines, bad


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("input")
    ap.add_argument("--pinglyscript", required=True)
    ap.add_argument("--script", default=SCRIPT)
    ap.add_argument("--test")
    ap.add_argument("--known")
    ap.add_argument("--save")
    ap.add_argument("--viewer", default="not named")
    ap.add_argument("--date", default=datetime.date.today().isoformat())
    args = ap.parse_args(argv[1:])
    try:
        sl = read_input(args.input)
        if not sl:
            raise ValueError("No %s line in the input." % MARK.rstrip("|"))
        box, stopped = sandbox_answers(args.pinglyscript, args.script, args.test)
        known = read_known(args.known)
    except (ValueError, OSError) as e:
        print("FAIL " + str(e))
        return 1
    lines, bad = compare(sl, box, known)
    print("Second Life against the PinglyMotion sandbox (a simulation, not Second Life):")
    for line in lines:
        print(line)
    for e in stopped:
        print("NOTE the sandbox script stopped: %s" % e.get("message", ""))
    counts = {k: sum(1 for l in lines if l.startswith(k + " ")) for k in ("SAME", "DIFFERENT", "ONLY-SL", "ONLY-BOX", "KNOWN", "STALE")}
    print("RESULT: %s" % ", ".join("%d %s" % (v, k) for k, v in counts.items()))
    if args.save:
        with open(args.save, "w", encoding="utf-8", newline="\n") as f:
            name = os.path.basename(args.test)[:-len(".json")] + ".lsl" if args.test else os.path.basename(args.script)
            f.write("# Recorded answers of Second Life to tools/firestorm/%s (WP-08, part 5).\n" % name)
            f.write("# viewer: %s\n# date: %s\n# source: recorded\n" % (args.viewer.replace("\n", " "), args.date))
            for ident, value in sl.items():
                f.write("%s|%s\n" % (ident, value))
        print("saved " + args.save)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
