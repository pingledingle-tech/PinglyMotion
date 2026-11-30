#!/usr/bin/env python3
"""Runs pinglyscript on every script of a folder and writes the findings as GitHub annotations.

  pinglyscript_annotate.py <pinglyscript> <folder> [--strip <prefix>] [--strict]

  - every *.lsl file below <folder> goes through "pinglyscript check";
  - every *.pinglytest.json file goes through "pinglyscript run --test": next to a file <name>.lsl it is the
    test of that script (<name>.pinglytest.json), otherwise it must give "objects" with their own "file" entries
    (docs/SCRIPT_CLI.md, "Test files for run").

An error becomes "::error file=...,line=...,col=...,title=<code>::<message>", a warning "::warning ...", so
GitHub shows them on the right line of the pull request. Warnings fail the run only with --strict. The text of
every finding is also printed as plain lines, and a summary line at the end says how many files were checked.
Exit code: 0 all passed, 1 an error (or a warning with --strict), 2 the command line was wrong.
A pass is a result in the sandbox, never a result in Second Life (the tool says so itself).
Used by .github/workflows/rlv-scenarios.yml; tested by tests/test_pinglyscript_annotate.py.

Licensed under the GNU General Public License version 2 or later."""
import json
import os
import re
import subprocess
import sys

FINDING = re.compile(r"^(?P<file>.+?)(?::(?P<line>\d+):(?P<col>\d+))?: (?P<sev>error|warning) (?P<code>[A-Za-z0-9_-]+): (?P<msg>.*)$")


def escape(text, prop=False):
    """GitHub's escaping of a workflow command (the message, or a property)"""
    text = text.replace("%", "%25").replace("\r", "%0D").replace("\n", "%0A")
    if prop:
        text = text.replace(":", "%3A").replace(",", "%2C")
    return text


def annotation(finding, name_of):
    """one finding line of pinglyscript as a workflow command, or None when the line is not a finding"""
    m = FINDING.match(finding)
    if not m:
        return None
    file = name_of(m.group("file"))
    props = ["file=" + escape(file, True)]
    if m.group("line"):
        props += ["line=" + m.group("line"), "col=" + m.group("col")]
    props.append("title=" + escape("pinglyscript " + m.group("code"), True))
    return "::%s %s::%s" % (m.group("sev"), ",".join(props), escape(m.group("msg")))


def collect(folder):
    scripts, tests = [], []
    for dirpath, dirnames, names in os.walk(folder):
        dirnames[:] = sorted(d for d in dirnames if not d.startswith("."))
        for n in sorted(names):
            path = os.path.join(dirpath, n)
            if n.endswith(".lsl"):
                scripts.append(path)
            elif n.endswith(".pinglytest.json"):
                tests.append(path)
    return scripts, tests


def main(argv):
    args = argv[1:]
    strict = "--strict" in args
    args = [a for a in args if a != "--strict"]
    strip = ""
    if "--strip" in args:
        i = args.index("--strip")
        if i + 1 >= len(args):
            print("usage error: --strip needs a prefix")
            return 2
        strip = args[i + 1]
        del args[i:i + 2]
    if len(args) != 2 or not os.path.isdir(args[1]):
        print("usage: pinglyscript_annotate.py <pinglyscript> <folder> [--strip <prefix>] [--strict]")
        return 2
    tool, folder = args
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
    for var in ("DISPLAY", "WAYLAND_DISPLAY"):
        env.pop(var, None)

    def name_of(path):
        # GitHub wants "/" in a file name, also for a Windows runner
        path = path.replace("\\", "/")
        prefix = strip.replace("\\", "/").rstrip("/")
        if prefix and path.startswith(prefix + "/"):
            path = path[len(prefix) + 1:]
        return path

    scripts, tests = collect(folder)
    errors = warnings = 0
    jobs = [("check", [tool, "check", s]) for s in scripts]
    for t in tests:
        own = t[:-len(".pinglytest.json")] + ".lsl"
        jobs.append(("run", [tool, "run", own, "--test", t] if os.path.isfile(own) else [tool, "run", "--test", t]))
    for kind, cmd in jobs:
        p = subprocess.run(cmd, capture_output=True, text=True, timeout=300, env=env)
        if p.returncode == 2:
            print("::error title=pinglyscript::%s" % escape(" ".join(os.path.basename(c) for c in cmd[1:]) + ": " + p.stdout.strip()))
            errors += 1
        for line in p.stdout.splitlines():
            m = FINDING.match(line)
            if not m:
                if line.startswith("RESULT"):
                    print(line)
                continue
            print(line)
            note = annotation(line, name_of)
            if note:
                print(note)
            if m.group("sev") == "error":
                errors += 1
            else:
                warnings += 1
    print("pinglyscript: %d scripts checked, %d test files run, %d errors, %d warnings (a simulation, not Second Life)"
          % (len(scripts), len(tests), errors, warnings))
    return 1 if errors or (strict and warnings) else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
