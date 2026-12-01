#!/usr/bin/env python3
"""Runs the measurements taken from the rezless project in the PinglyMotion sandbox (WP-08, part 5).

  python3 tools/firestorm/check_rezless_cases.py --pinglyscript <path> [--cases reference/lsl/rezless.cases]
      [--known reference/lsl/rezless_known.txt]

reference/lsl/rezless.cases lists LSL expressions and the answer the rezless project (MIT licence) reports for
Second Life. The answers are rezless's, not measured by us. This tool builds one LSL script from the expressions,
runs it with `pinglyscript run`, and lists every case as SAME or DIFFERENT, or NO-ANSWER when the sandbox
stopped before it. A difference that is understood is listed in the known file as fixed, deliberate or
unresolved (same format and states as reference/lsl/known.txt); STALE means the known file lists a case that
now agrees or does not exist. Exit code 1 for a DIFFERENT, NO-ANSWER or STALE line that is not covered, and for a
bad file. A pass says the sandbox agrees with what rezless wrote down, not that Second Life agrees today.
Licensed under the GNU General Public License version 2 or later."""
import argparse
import json
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
STATES = ("fixed", "deliberate", "unresolved")
MARK = "REZ|"


def read_cases(path):
    cases = []
    seen = set()
    with open(path, encoding="utf-8") as f:
        for n, raw in enumerate(f, 1):
            line = raw.rstrip("\n").rstrip("\r")
            if not line.strip() or line.startswith("#"):
                continue
            parts = line.split("\t")
            if len(parts) != 4 or not parts[0] or not parts[1]:
                raise ValueError("%s line %d: write \"<id> TAB <expression> TAB <answer> TAB <source>\"." % (path, n))
            ident, expr, expected, source = parts
            if not all(c.isalnum() or c == "_" for c in ident) or ident in seen:
                raise ValueError("%s line %d: the id %r is not unique letters, digits and _." % (path, n, ident))
            seen.add(ident)
            cases.append((ident, expr, expected, source))
    return cases


def lsl_string(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def build_script(cases):
    """One script; every case is its own function so a stopped case does not hide the others"""
    out = ["say(string id, string value) { llOwnerSay(\"%s\" + id + \"|\" + value); }" % MARK]
    for i, (ident, expr, _, _) in enumerate(cases):
        out.append("c%d() { say(%s, (string)(%s)); }" % (i, lsl_string(ident), expr))
    calls = " ".join("c%d();" % i for i in range(len(cases)))
    out.append("default { touch_start(integer n) { %s llOwnerSay(\"%s#|done\"); } }" % (calls, MARK))
    return "\n".join(out) + "\n"


def run_one_by_one(tool, cases, tmp):
    """each case in its own script: slow but a compile error in one does not hide the others"""
    answers, notes = {}, {}
    test = os.path.join(tmp, "touch.json")
    json.dump({"seconds": 10, "inputs": [{"at": 1, "type": "touch"}]}, open(test, "w"))
    for ident, expr, _, _ in cases:
        path = os.path.join(tmp, "case.lsl")
        with open(path, "w", encoding="utf-8") as f:
            f.write(build_script([(ident, expr, "", "")]))
        p = subprocess.run([tool, "run", path, "--test", test, "--json"], capture_output=True, text=True, timeout=120)
        try:
            data = json.loads(p.stdout)
        except ValueError:
            notes[ident] = "pinglyscript gave no answer"
            continue
        log = data.get("answer", {}).get("log", [])
        for e in log:
            t = e.get("text", "")
            if e.get("type") == "owner_say" and t.startswith(MARK + ident + "|"):
                answers[ident] = t[len(MARK + ident + "|"):]
        if ident not in answers:
            f = data.get("findings", [])
            msg = f[0].get("message") if f and isinstance(f[0], dict) else ""
            err = [e.get("message", "") for e in log if e.get("type") in ("error", "limit", "unsupported")]
            notes[ident] = (msg or (err[0] if err else "no answer"))[:160]
    return answers, notes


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


def compare(cases, answers, notes, known):
    lines, bad = [], 0
    ids = set()
    for ident, _, expected, source in cases:
        ids.add(ident)
        if ident not in answers:
            state, text = "NO-ANSWER", "%s: rezless says %r (%s), the sandbox gave no answer: %s" % (ident, expected, source, notes.get(ident, ""))
        elif answers[ident] == expected:
            state, text = "SAME", "%s = %s" % (ident, expected)
        else:
            state, text = "DIFFERENT", "%s: rezless says %r (%s), the sandbox says %r" % (ident, expected, source, answers[ident])
        if state != "SAME" and ident in known:
            lines.append("KNOWN %s (%s: %s) %s" % (ident, known[ident][0], known[ident][1], text.split(": ", 1)[-1]))
        elif state == "SAME" and ident in known:
            lines.append("STALE %s: listed in the known differences but the sandbox now agrees" % ident)
            bad += 1
        else:
            lines.append("%s %s" % (state, text))
            if state != "SAME":
                bad += 1
    for ident in known:
        if ident not in ids:
            lines.append("STALE %s: listed in the known differences but no case has this id" % ident)
            bad += 1
    return lines, bad


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--pinglyscript", required=True)
    ap.add_argument("--cases", default=os.path.join(ROOT, "reference", "lsl", "rezless.cases"))
    ap.add_argument("--known", default=os.path.join(ROOT, "reference", "lsl", "rezless_known.txt"))
    args = ap.parse_args(argv[1:])
    try:
        cases = read_cases(args.cases)
        known = read_known(args.known)
        with tempfile.TemporaryDirectory() as tmp:
            test = os.path.join(tmp, "touch.json")
            json.dump({"seconds": 60, "inputs": [{"at": 1, "type": "touch"}]}, open(test, "w"))
            path = os.path.join(tmp, "all.lsl")
            with open(path, "w", encoding="utf-8") as f:
                f.write(build_script(cases))
            p = subprocess.run([args.pinglyscript, "run", path, "--test", test, "--json"], capture_output=True, text=True, timeout=300)
            try:
                data = json.loads(p.stdout)
            except ValueError:
                data = {}
            log = data.get("answer", {}).get("log", [])
            said = [e.get("text", "") for e in log if e.get("type") == "owner_say"]
            answers = {}
            for t in said:
                if t.startswith(MARK) and not t.startswith(MARK + "#|"):
                    ident, _, value = t[len(MARK):].partition("|")
                    answers.setdefault(ident, value)
            finished = (MARK + "#|done") in said
            notes = {}
            if not finished:
                # the one script stopped or did not compile: ask again one case at a time
                answers, notes = run_one_by_one(args.pinglyscript, cases, tmp)
    except (ValueError, OSError, subprocess.SubprocessError) as e:
        print("FAIL " + str(e))
        return 1
    lines, bad = compare(cases, answers, notes, known)
    print("rezless measurements against the PinglyMotion sandbox (answers are rezless's, not measured by us):")
    for line in lines:
        print(line)
    counts = {k: sum(1 for l in lines if l.startswith(k + " ")) for k in ("SAME", "DIFFERENT", "NO-ANSWER", "KNOWN", "STALE")}
    print("RESULT: %s" % ", ".join("%d %s" % (v, k) for k, v in counts.items()))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
