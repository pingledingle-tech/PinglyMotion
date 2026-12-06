#!/usr/bin/env python3
"""Watch for new or changed Linden function definitions (item 7 of the 6 Dec script checker list).

    lsl_definitions_watch.py                   compare our copy with the newest commit of Linden Lab's lsl-definitions
    lsl_definitions_watch.py --old A --new B   compare two lsl_definitions.yaml files (no network)
    lsl_definitions_watch.py --fetch DIR       also save the newer lsl_definitions.yaml in DIR (for the job that updates)

The script checker (Script Lab and pinglyscript) knows Second Life's LSL from a pinned copy of
https://github.com/secondlife/lsl-definitions (Linden Research, Inc., MIT licence) in tests/data/lsl-definitions/:
the signatures, the help texts, the forced delays (tools/gen_lsl_delays.py) and the definition check
(tools/lsl_definition_check.py). When Linden adds a function or changes one, nothing told us. This tool asks GitHub
for the newest commit of that repository (GET only, through `gh api`, or api.github.com without gh), compares its
lsl_definitions.yaml with our copy and lists, in plain words:

  - functions and events that are new, gone, or have another signature (return type, argument types);
  - functions whose forced delay (sleep, mono-sleep) changed;
  - functions newly marked deprecated, god-mode or private;
  - constants that are new, gone, or have another value or type;
  - new functions the sandbox does not run yet.

It only reports: it never changes the copy, the generated files or the repository. Updating stays a normal job with
tests (copy the files, change the commit in tests/data/lsl-definitions/README.md, run the generators and their tests).
The nightly report (tools/weekly_report.py, .github/workflows/weekly-report.yml) prints its lines.
SLua (slua_definitions.yaml) is left out on purpose. Standard-library Python only; exit code 0 unless the
command line is wrong or a file cannot be read (a network failure is reported as a line, exit code 0).
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import gen_lsl_delays  # noqa: E402
import lsl_definition_check as defcheck  # noqa: E402

ROOT = os.path.normpath(os.path.join(HERE, ".."))
COPY_DIR = os.path.join(ROOT, "tests", "data", "lsl-definitions")
COPY = os.path.join(COPY_DIR, "lsl_definitions.yaml")
COPY_README = os.path.join(COPY_DIR, "README.md")
UPSTREAM = "secondlife/lsl-definitions"
BRANCH = "main"
# a long list is cut in the report; the full list is printed with --all
MAX_NAMES = 25


# ---------------------------------------------------------------- comparing two copies

def pinned_commit(path=None):
    """The commit our copy came from, as tests/data/lsl-definitions/README.md names it."""
    with open(path or COPY_README, encoding="utf-8") as f:
        m = re.search(r"`([0-9a-f]{40})`", f.read())
    return m.group(1) if m else None


def _signature(entry):
    return "%s(%s)" % (entry.get("return", "void"), ", ".join(entry["args"]))


def compare(old_path, new_path):
    """What changed from the old lsl_definitions.yaml to the new one, as plain data (lists of names and texts)."""
    old, new = defcheck.read_definitions(old_path), defcheck.read_definitions(new_path)
    old_sleep, new_sleep = gen_lsl_delays.read(old_path), gen_lsl_delays.read(new_path)
    out = {}
    for kind in ("functions", "events"):
        a, b = old[kind], new[kind]
        out[kind + "_added"] = sorted(set(b) - set(a))
        out[kind + "_removed"] = sorted(set(a) - set(b))
        changed = []
        for name in sorted(set(a) & set(b)):
            if _signature(a[name]) != _signature(b[name]):
                changed.append("%s: %s -> %s" % (name, _signature(a[name]), _signature(b[name])))
        out[kind + "_changed"] = changed
        flagged = []
        for name in sorted(set(a) & set(b)):
            for flag in sorted(b[name]["flags"] - a[name]["flags"]):
                flagged.append("%s: now %s" % (name, flag))
        out[kind + "_flagged"] = flagged
    delays = []
    for name in sorted((set(old_sleep) | set(new_sleep)) & set(old["functions"]) & set(new["functions"])):
        before, after = old_sleep.get(name, 0.0), new_sleep.get(name, 0.0)
        if before != after:
            delays.append("%s: %g s -> %g s" % (name, before, after))
    out["delays_changed"] = delays
    a, b = old["constants"], new["constants"]
    out["constants_added"] = sorted(set(b) - set(a))
    out["constants_removed"] = sorted(set(a) - set(b))
    out["constants_changed"] = ["%s: %s %s -> %s %s" % (name, a[name].get("type", "?"), a[name].get("value", "?"),
                                                        b[name].get("type", "?"), b[name].get("value", "?"))
                                for name in sorted(set(a) & set(b))
                                if (a[name].get("type"), a[name].get("value")) != (b[name].get("type"), b[name].get("value"))]
    try:
        supported = set(defcheck.read_supported_functions())
    except (OSError, SystemExit):
        supported = None
    out["not_run"] = None if supported is None else [n for n in out["functions_added"] if n not in supported]
    return out


def any_change(diff):
    return any(value for key, value in diff.items() if key != "not_run")


LABELS = [
    ("functions_added", "New functions"),
    ("functions_removed", "Functions that are gone"),
    ("functions_changed", "Functions with another signature"),
    ("functions_flagged", "Functions newly marked"),
    ("delays_changed", "Forced delays that changed"),
    ("events_added", "New events"),
    ("events_removed", "Events that are gone"),
    ("events_changed", "Events with another signature"),
    ("constants_added", "New constants"),
    ("constants_removed", "Constants that are gone"),
    ("constants_changed", "Constants with another value"),
    ("not_run", "New functions the sandbox does not run yet"),
]


def _names(items, cut):
    if cut and len(items) > MAX_NAMES:
        return ", ".join(items[:MAX_NAMES]) + " and %d more" % (len(items) - MAX_NAMES)
    return ", ".join(items)


def diff_lines(diff, cut=True):
    """Markdown list lines for a comparison; one line per kind that has something."""
    lines = []
    for key, label in LABELS:
        items = diff.get(key)
        if items:
            lines.append("- %s (%d): %s." % (label, len(items), _names(items, cut)))
    return lines


# ---------------------------------------------------------------- GitHub (GET only)

def _get(path, raw=False):
    """GET an api.github.com path: through `gh api` when gh is there, else with urllib (GH_TOKEN if set)."""
    accept = "application/vnd.github.raw" if raw else "application/vnd.github+json"
    if shutil.which("gh"):
        result = subprocess.run(["gh", "api", "-H", "Accept: " + accept, path], capture_output=True, check=True)
        return result.stdout
    request = urllib.request.Request("https://api.github.com/" + path, headers={"Accept": accept, "User-Agent": "lsl-definitions-watch"})
    token = os.environ.get("GH_TOKEN") or os.environ.get("GITHUB_TOKEN")
    if token:
        request.add_header("Authorization", "Bearer " + token)
    with urllib.request.urlopen(request, timeout=60) as reply:   # nosec: a fixed https host
        return reply.read()


def newest_commit(get=_get):
    """(sha, date) of the newest commit on the upstream branch."""
    data = json.loads(get("repos/%s/commits/%s" % (UPSTREAM, BRANCH)))
    return data["sha"], data.get("commit", {}).get("committer", {}).get("date", "")[:10]


def report(get=_get, fetch_dir=None, cut=True):
    """The report lines: our copy against the newest upstream commit. Never raises for a network problem."""
    ours = pinned_commit()
    try:
        sha, date = newest_commit(get)
    except Exception as e:  # noqa: BLE001  the rest of a report is still worth reading
        return ["- Could not ask GitHub for the newest lsl-definitions commit (%s)." % type(e).__name__]
    if ours and sha == ours:
        return ["- Our copy is the newest commit (%s, %s): nothing new from Linden." % (sha[:7], date)]
    try:
        text = get("repos/%s/contents/lsl_definitions.yaml?ref=%s" % (UPSTREAM, sha), raw=True)
    except Exception as e:  # noqa: BLE001
        return ["- Linden has a newer commit (%s, %s), but its lsl_definitions.yaml could not be read (%s)." % (sha[:7], date, type(e).__name__)]
    folder = fetch_dir or tempfile.mkdtemp(prefix="lsl-definitions-")
    os.makedirs(folder, exist_ok=True)
    newer = os.path.join(folder, "lsl_definitions.yaml")
    with open(newer, "wb") as f:
        f.write(text)
    try:
        diff = compare(COPY, newer)
    except SystemExit as e:
        return ["- Linden has a newer commit (%s, %s), but its lsl_definitions.yaml could not be read: %s." % (sha[:7], date, e)]
    finally:
        if not fetch_dir:
            shutil.rmtree(folder, ignore_errors=True)
    head = "- Linden has a newer commit (%s, %s) than our copy (%s)." % (sha[:7], date, (ours or "unknown")[:7])
    if not any_change(diff):
        return [head + " Its LSL definitions are the same as ours (only other files changed)."]
    return [head + " Update the copy in a job with tests (tests/data/lsl-definitions/README.md):"] + \
        ["  " + line for line in diff_lines(diff, cut)]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--old", help="an lsl_definitions.yaml (default: our copy)")
    parser.add_argument("--new", help="another lsl_definitions.yaml; with it nothing is fetched")
    parser.add_argument("--fetch", metavar="DIR", help="save the newer lsl_definitions.yaml in DIR")
    parser.add_argument("--all", action="store_true", help="every name, not only the first %d" % MAX_NAMES)
    args = parser.parse_args(argv)
    if args.new:
        for path in (args.old or COPY, args.new):
            if not os.path.isfile(path):
                parser.error("no such file: %s" % path)
        diff = compare(args.old or COPY, args.new)
        print("\n".join(diff_lines(diff, not args.all)) or "- The LSL definitions are the same.")
        return 0
    print("\n".join(report(fetch_dir=args.fetch, cut=not args.all)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
