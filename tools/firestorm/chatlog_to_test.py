#!/usr/bin/env python3
"""Turns the chat of tools/firestorm/recorder/pingly_recorder.lsl into a pinglyscript test file (WP-08 task 38).

  python3 tools/firestorm/chatlog_to_test.py chat.txt --out my_hud.pinglytest.json \
      [--object "My HUD"] [--script my_hud.lsl ...] [--date 2026-12-09]

The input is the local chat copied from the viewer after the recorder ran in an object in Second Life. Lines with
"PINGLYREC|" become the test: a touch, a chat line, a change, attach and detach become inputs at the same second
(a person who is not the owner becomes the avatar "Visitor"), and each link message becomes an expectation that the
same link message is sent. With --object, the lines the object's own scripts said to the owner ("My HUD: text")
become "said" expectations. With --script the test file names the object's scripts ("file", next to the test file),
so `pinglyscript run --test my_hud.pinglytest.json` runs it; without it, give the script on the command line.

What Second Life did is the answer: when the sandbox does something else, the sandbox is wrong (or the difference
goes into a known list), the test method's rule 5 (docs/SCRIPT_CLI.md, "The test method").

Rules, so nothing private is written:
  - the recorder writes no names or keys of people ("owner", "other"); the converter keeps it that way;
  - the text from outside is only read, never run; a line that is not a recorder line is left out and counted;
  - a line that looks like an e-mail address, a web address or a key (UUID) other than the null key is refused,
    so the user looks at the chat text before it goes into a public repository.
Licensed under the GNU General Public License version 2 or later."""
import argparse
import datetime
import json
import re
import sys

MARK = "PINGLYREC|"
NULL_KEY = "00000000-0000-0000-0000-000000000000"
VISITOR_KEY = "11111111-2222-4333-8444-555555555555"
SUSPECT = re.compile(r"[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+\.[A-Za-z]{2,}|https?://|secondlife://|"
                     r"[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}")
# "[2026/12/09 18:22:11]  My HUD: text" or "[18:22] My HUD: text"; the time is thrown away
TIME = re.compile(r"^\s*\[[^\]]*\]\s*")
MAX_INPUTS = 5000   # pinglyscript's limit with generated inputs (src/scriptlab/lsl/generate.h)


def check_private(text):
    found = SUSPECT.search(text.replace(NULL_KEY, ""))
    if found:
        raise ValueError("a line looks like private data (%r); look at the chat text first: %s" % (found.group(0)[:12] + "...", text[:40]))


def records(text):
    """The recorder lines in order, as lists of fields after the mark."""
    out = []
    for raw in text.replace("\r", "").split("\n"):
        i = raw.find(MARK)
        if i >= 0:
            out.append(raw[i + len(MARK):].split("|"))
    return out


def said_lines(text, name):
    """What the object called 'name' said in chat, without the recorder's own lines."""
    out = []
    prefix = name + ": "
    for raw in text.replace("\r", "").split("\n"):
        line = TIME.sub("", raw)
        if line.startswith(prefix) and MARK not in line:
            out.append(line[len(prefix):])
    return out


def convert(text, object_name=None, scripts=None, date=None):
    """Returns (test dict, notes). Raises ValueError for text that must not be written or is not recorder chat."""
    notes = []
    inputs, expects = [], [{"no_errors": True}]
    started = False
    name = ""
    last = 0.0
    left_out = 0
    visitor = False
    for fields in records(text):
        check_private("|".join(fields))
        if len(fields) < 2:
            left_out += 1
            continue
        try:
            at = float(fields[0])
        except ValueError:
            left_out += 1
            continue
        what = fields[1]
        if what == "start":
            if started and (inputs or len(expects) > 1):
                notes.append("The recording started again at a later point; only the first part is used.")
                break
            started = True
            name = fields[2] if len(fields) > 2 else ""
            continue
        if not started:
            continue
        if what == "stop":
            break
        last = max(last, at)
        if what == "touch" and len(fields) >= 4:
            entry = {"type": "touch", "at": at}
            if fields[2] == "other":
                entry["id"] = VISITOR_KEY
                visitor = True
            if fields[3] not in ("0", "1"):
                entry["link"] = int(fields[3])
            inputs.append(entry)
        elif what == "chat" and len(fields) >= 5:
            if fields[3] == "object":
                notes.append("At %s an object said \"%s\" on channel %s: objects are not made in the test, add one by hand if needed." % (fields[0], fields[4], fields[2]))
                continue
            entry = {"type": "chat", "at": at, "channel": int(fields[2]), "text": "|".join(fields[4:])}
            if fields[3] == "other":
                entry["id"] = VISITOR_KEY
                visitor = True
            inputs.append(entry)
        elif what == "link" and len(fields) >= 4:
            expects.append({"log": {"type": "message_linked", "num": int(fields[2]), "text": "|".join(fields[3:])}})
        elif what == "changed" and len(fields) >= 3:
            inputs.append({"type": "changed", "at": at, "change": int(fields[2])})
        elif what in ("attach", "detach"):
            inputs.append({"type": what, "at": at})
        else:
            left_out += 1
    if not started:
        raise ValueError("no PINGLYREC start line found: is this the chat of pingly_recorder.lsl?")
    if len(inputs) > MAX_INPUTS:
        raise ValueError("more than %d inputs: copy a shorter part of the chat." % MAX_INPUTS)
    if object_name:
        for line in said_lines(text, object_name):
            check_private(line)
            expects.append({"said": line, "exact": True})
    # the recorder's slashes stand for "|" in a text it heard (it cannot write the separator)
    test = {
        "note": "Recorded in Second Life%s with tools/firestorm/recorder/pingly_recorder.lsl in the object \"%s\" and made into a test by "
                "tools/firestorm/chatlog_to_test.py. A \"/\" in a heard text may have been a \"|\" in Second Life." % (" on " + date if date else "", name),
        "seconds": round(last + 10.0, 1),
        "inputs": inputs,
        "expect": expects,
    }
    if visitor:
        test["avatars"] = [{"name": "Visitor", "key": VISITOR_KEY}]
    if scripts:
        test["objects"] = [{"name": name or "Object", "scripts": [{"name": s.rsplit("/", 1)[-1].rsplit(".", 1)[0], "file": s} for s in scripts]}]
        for entry in inputs:
            if entry["type"] != "chat":
                entry.setdefault("object", name or "Object")
    if left_out:
        notes.append("%d recorder line(s) could not be read and were left out." % left_out)
    return test, notes


def main(argv):
    p = argparse.ArgumentParser(description="Turn the chat of pingly_recorder.lsl into a pinglyscript test file.")
    p.add_argument("chat", help="the copied local chat (a text file), or - for standard input")
    p.add_argument("--out", help="the test file to write (default: print it)")
    p.add_argument("--object", help="the object's name in chat: its lines to the owner become \"said\" expectations")
    p.add_argument("--script", action="append", help="a script of the object, relative to the test file (repeat for more)")
    p.add_argument("--date", help="the day it was recorded (default today)")
    a = p.parse_args(argv)
    text = sys.stdin.read() if a.chat == "-" else open(a.chat, encoding="utf-8", errors="replace").read()
    try:
        test, notes = convert(text, a.object, a.script, a.date or datetime.date.today().isoformat())
    except ValueError as e:
        print("chatlog_to_test: " + str(e), file=sys.stderr)
        return 1
    out = json.dumps(test, indent=2, ensure_ascii=False) + "\n"
    if a.out:
        with open(a.out, "w", encoding="utf-8") as f:
            f.write(out)
    else:
        sys.stdout.write(out)
    for n in notes:
        print("note: " + n, file=sys.stderr)
    print("%d inputs and %d expectations; run it with pinglyscript run --test <file>." % (len(test["inputs"]), len(test["expect"])), file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
