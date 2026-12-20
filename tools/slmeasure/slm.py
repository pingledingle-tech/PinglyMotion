#!/usr/bin/env python3
"""SL measure reader (tools/slmeasure/README.md): takes what the loggers printed in Second Life and keeps it in
a folder of your own, compares the memory tests with the script checker's estimate, and writes a report.

    python3 slm.py read <chat log or CSV file>... --store <folder> [--date YYYY-MM-DD] [--tag NAME] [--commit] [--push]
        Finds every SLM| line (a saved chat log, a pasted dump, or a CSV file of rows), and adds it to the folder:
        logs/<tag>.csv (one file per logger, rows that are already there are not added twice), memtests/<date>.csv,
        and raw/<date>-<time>.txt with only the SLM lines (the rest of the chat is never kept). With --commit the
        folder, when it is a git repository, gets a commit; --push also pushes it.
    python3 slm.py compare --store <folder> [--pinglyscript <path>] [--date YYYY-MM-DD]
        Runs the memory test scripts in the sandbox and writes fasit/memfasit-<date>.json: per test what Second Life
        measured (the median of every run) and what the script checker estimates, each also as the difference to
        the empty test.
    python3 slm.py scan <chat log>... [--store <folder>] [--target N] [--cut N] [--top N] [--out file.md] [--map file.html]
        Joins the Sim Analyzer HUD's exports (tools/slmeasure/FORMAT.md, "Sim analyser lines"), removes repeats, and
        writes a report: totals, an estimate with its range, land impact not seen, room not found, what the rest must hold
        to reach N scripts, the models that give the most per removal and how many objects reach a cut of N scripts,
        and a coverage map (one HTML page, no names). Without files it reads raw/ of --store (slm.py read keeps the
        lines there).
    python3 slm.py report --store <folder> [--out <file>]
        A report over every log in the folder: region crossings (how long the timer stopped, how long until the
        speed was back, resets, lost link messages), lag per region, memory over time and the memory tests.

The folder must be outside the PinglyMotion repository: the logs hold region names and are private. It can be a
plain folder or a private git repository. Nothing is sent anywhere unless you use --push. Before --push reads or
writes anything, it checks where the push goes: a folder on this PC, or a GitHub repository that GitHub does not show
to everyone (it asks api.github.com for the repository's name, without logging in). Anything else is refused.
Licensed under the GNU General Public License version 2 or later."""
import argparse
import csv
import datetime
import glob
import json
import os
import re
import statistics
import subprocess
import sys
import urllib.error
import urllib.parse
import urllib.request

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from slmformat import FIELDS, KINDS, MEM_FIELDS, parse_lines, parse_scan  # noqa: E402
import slmscan  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
STORE_README = """# SL measurements (private)

This folder holds logs from the SL measure kit of PinglyMotion (`tools/slmeasure/`). They name regions and
times, so keep the folder private: never put it in the PinglyMotion repository or anywhere public.

- `logs/<tag>.csv`: every row of one logger, oldest first.
- `memtests/<date>.csv`: the memory test results read that day.
- `raw/`: the SLM lines exactly as they were read (no other chat).
- `fasit/memfasit-<date>.json`: Second Life against the script checker's estimate.
- `reports/report-<date>.md`: the report.
"""


def fail(text):
    print("slm.py: " + text, file=sys.stderr)
    sys.exit(2)


def inside(path, folder):
    path, folder = os.path.realpath(path), os.path.realpath(folder)
    return path == folder or path.startswith(folder + os.sep)


def check_store(store):
    """The store must not be this repository or inside it, nor a clone of it."""
    if inside(store, REPO) or inside(REPO, store):
        fail("the folder %s is inside the PinglyMotion repository (or holds it): the logs are private. "
             "Give a folder outside it, for example a private git repository of your own." % store)
    if os.path.isdir(os.path.join(store, ".git")):
        out = subprocess.run(["git", "-C", store, "remote", "-v"], capture_output=True, text=True).stdout
        if re.search(r"pinglymotion(\.git)?\b", out, re.I):
            fail("the folder %s is a clone of PinglyMotion: the logs are private. Use a private repository of your own." % store)


def git(store, *args):
    return subprocess.run(["git", "-C", store, *args], capture_output=True, text=True)


def push_remote(store):
    """The remote a plain git push in the store would use."""
    def cfg(key):
        return git(store, "config", "--get", key).stdout.strip()
    branch = git(store, "symbolic-ref", "-q", "--short", "HEAD").stdout.strip()
    return ((branch and cfg("branch.%s.pushRemote" % branch)) or cfg("remote.pushDefault")
            or (branch and cfg("branch.%s.remote" % branch)) or "origin")


def github_repo(url):
    """(owner, name) when the URL names a repository on github.com itself, else None."""
    if re.search(r"[\s#?\\]", url):
        return None
    m = re.match(r"^[A-Za-z0-9._-]+@github\.com:([\w.-]+)/([\w.-]+?)(?:\.git)?/?$", url, re.I)
    if not m:
        u = urllib.parse.urlsplit(url)
        if u.scheme.lower() not in ("https", "http", "ssh", "git") or (u.hostname or "").lower() != "github.com":
            return None
        m = re.match(r"^/([\w.-]+)/([\w.-]+?)(?:\.git)?/?$", u.path)
        if not m:
            return None
    owner, name = m.groups()
    return (owner, name) if owner.strip(".") and name.strip(".") else None


def local_path(url):
    """A remote that is a folder on this PC (git's own rule: no scheme, and no host: before the first slash);
    never a network share."""
    if url.startswith(("\\\\", "//", "-")):
        return False
    if url.lower().startswith("file://"):
        return url[7:].startswith("/")
    if re.match(r"^[A-Za-z]:[\\/]", url):
        return True
    return "://" not in url and not re.match(r"^[^/]*:", url)


def github_public(owner, name):
    """True when anyone can see the GitHub repository: it answers without logging in and is not private."""
    req = urllib.request.Request("https://api.github.com/repos/%s/%s" % (owner, name),
                                 headers={"Accept": "application/vnd.github+json", "User-Agent": "slm.py"})
    try:
        with urllib.request.urlopen(req, timeout=20) as r:
            return json.load(r).get("private") is not True
    except urllib.error.HTTPError as e:
        if e.code == 404 and json.loads(e.read() or b"{}").get("message") == "Not Found":
            return False  # GitHub's own answer for a repository it does not show
        raise


def check_push(store, is_public=github_public):
    """--push only to a folder on this PC or a GitHub repository that is not public; anything else is refused."""
    remote = push_remote(store)
    if remote.startswith("-") or git(store, "config", "--get", "remote.%s.vcs" % remote).stdout.strip():
        fail("--push cannot check the remote %s. Leave out --push and push by hand if you are sure it is private." % remote)
    p = git(store, "remote", "get-url", "--push", "--all", remote)
    urls = p.stdout.splitlines() if p.returncode == 0 else [remote]
    for url in urls:
        if local_path(url):
            continue
        repo = github_repo(url)
        if not repo:
            fail("--push can only check a GitHub repository or a folder on this PC, not %s. "
                 "Leave out --push and push by hand if you are sure it is private." % url)
        try:
            public = is_public(*repo)
        except Exception as e:  # no network, rate limit, an answer that is not GitHub's: refuse rather than guess
            fail("--push could not check that %s/%s is private (%s). Nothing was pushed." % (repo[0], repo[1], e))
        if public:
            fail("--push refused: %s/%s is a public repository, and the logs are private." % repo)
    return remote


def row_key(r):
    return (r.get("unix", ""), r.get("seq", ""), r.get("kind", ""))


def safe_tag(tag):
    return re.sub(r"[^A-Za-z0-9_.-]+", "_", tag).strip("_") or "logger"


def read_csv(path):
    if not os.path.isfile(path):
        return []
    with open(path, encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f))


def write_csv(path, fields, rows):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="") as f:
        w = csv.DictWriter(f, fieldnames=fields, extrasaction="ignore", lineterminator="\n")
        w.writeheader()
        w.writerows(rows)


def cmd_read(args):
    check_store(args.store)
    remote = None
    if args.push:
        if not os.path.isdir(os.path.join(args.store, ".git")):
            fail("--push needs a git repository in %s (git init, or clone your private repository there)" % args.store)
        remote = check_push(args.store)
    date = args.date or datetime.date.today().isoformat()
    os.makedirs(args.store, exist_ok=True)
    readme = os.path.join(args.store, "README.md")
    if not os.path.isfile(readme):
        with open(readme, "w", encoding="utf-8", newline="\n") as f:
            f.write(STORE_README)
    all_rows, all_mems, all_raw = [], [], []
    for path in args.files:
        if path == "-":
            text = sys.stdin.read()
        else:
            with open(path, encoding="utf-8", errors="replace") as f:
                text = f.read()
        tag = args.tag or (os.path.splitext(os.path.basename(path))[0] if path != "-" else "logger")
        rows, mems, raw = parse_lines(text, tag)
        all_rows += rows
        all_mems += mems
        all_raw += raw
    scan_lines = [l for l in all_raw if l.startswith("SLM|S")]
    if not all_rows and not all_mems and not scan_lines:
        fail("no SLM lines found: say /9 dump in Second Life, then save or copy the chat")
    added = {}
    for tag in sorted({r["tag"] for r in all_rows}):
        path = os.path.join(args.store, "logs", safe_tag(tag) + ".csv")
        old = read_csv(path)
        keys = {row_key(r) for r in old}
        new = [r for r in all_rows if r["tag"] == tag and row_key(r) not in keys]
        uniq = {}
        for r in new:
            uniq.setdefault(row_key(r), r)
        merged = old + list(uniq.values())
        merged.sort(key=lambda r: (int(r["unix"] or 0), int(r["seq"] or 0)))
        write_csv(path, ["tag"] + FIELDS, merged)
        added[tag] = (len(uniq), len(merged))
    if all_mems:
        path = os.path.join(args.store, "memtests", date + ".csv")
        old = read_csv(path)
        keys = {(m["tag"], m["when"], m["name"], m["run"]) for m in old}
        for m in all_mems:
            m["date"] = date
        new = [m for m in all_mems if (m["tag"], m["when"], m["name"], m["run"]) not in keys]
        write_csv(path, MEM_FIELDS, old + new)
    stamp = datetime.datetime.now().strftime("%H%M%S")
    raw_path = os.path.join(args.store, "raw", "%s-%s.txt" % (date, stamp))
    os.makedirs(os.path.dirname(raw_path), exist_ok=True)
    with open(raw_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(all_raw) + "\n")
    for tag, (new, total) in sorted(added.items()):
        print("%s: %d new rows, %d in all (logs/%s.csv)" % (tag, new, total, safe_tag(tag)))
    if all_mems:
        print("memory tests: %d measurements (memtests/%s.csv)" % (len(all_mems), date))
    if scan_lines:
        print("sim analyser: %d lines kept in %s (read them with: slm.py scan --store ...)" % (len(scan_lines), os.path.relpath(raw_path, args.store)))
    if args.commit or args.push:
        if not os.path.isdir(os.path.join(args.store, ".git")):
            fail("--commit needs a git repository in %s (git init, or clone your private repository there)" % args.store)
        subprocess.run(["git", "-C", args.store, "add", "-A"], check=True)
        done = subprocess.run(["git", "-C", args.store, "commit", "-q", "-m", "SL measurements read %s" % date])
        if done.returncode == 0:
            print("committed in %s" % args.store)
        if args.push:
            subprocess.run(["git", "-C", args.store, "push", "-q", "--", remote], check=True)
            print("pushed")
    return 0


def median(values):
    values = [v for v in values if v is not None]
    return statistics.median(values) if values else None


def load_mem(store, date=None):
    files = sorted(glob.glob(os.path.join(store, "memtests", "*.csv")))
    if date:
        files = [f for f in files if os.path.basename(f).startswith(date)]
    out = []
    for f in files:
        out += read_csv(f)
    return out


def sandbox_memory(tool):
    """Runs the memory tests in the sandbox: {name: {peak, code, values, used}} and the tool's version."""
    folder = os.path.join(HERE, "memtests")
    p = subprocess.run([tool, "run", "--test", "memtests.pinglytest.json"], cwd=folder, capture_output=True, text=True, timeout=600)
    out = {}
    for m in re.finditer(r"^MEMORY slm_mem_(\S+) peak=(\d+) limit=\d+ percent=\d+ code=(\d+) values=(\d+)", p.stdout, re.M):
        out[m.group(1)] = {"peak": int(m.group(2)), "code": int(m.group(3)), "values": int(m.group(4))}
    for m in re.finditer(r"SLM\|M\|memtest\|([^|]+)\|\d+\|(\d+)/(\d+)/", p.stdout):
        out.setdefault(m.group(1), {})["used"] = int(m.group(2))
    v = subprocess.run([tool, "--version"], capture_output=True, text=True).stdout.splitlines()
    return out, (v[0].split()[-1] if v else "unknown")


def tests_list():
    sys.path.insert(0, HERE)
    import gen_memtests
    return {t[0]: (t[1], t[2]) for t in gen_memtests.TESTS}


def cmd_compare(args):
    check_store(args.store)
    rows = load_mem(args.store, args.date)
    if not rows:
        fail("no memory test results in %s/memtests: read a dump with the memory tests first" % args.store)
    sl = {}
    seen = set()
    for r in rows:
        # a memory test's own line and the logger's dump of it hold the same runs: count each run once
        key = (r["date"], r["name"], r["when"], r["run"])
        if key in seen:
            continue
        seen.add(key)
        d = sl.setdefault(r["name"], {"start": [], "inner": [], "free": [], "after_crossing": []})
        if r["when"] == "start":
            d["start"].append(int(r["used"]))
            d["inner"].append(int(r["inner"]))
            d["free"].append(int(r["free"]))
        else:
            d["after_crossing"].append(int(r["used"]))
    box, version = sandbox_memory(args.pinglyscript)
    known = tests_list()
    base_sl = median(sl.get("empty", {}).get("start", []))
    base_box = box.get("empty", {}).get("peak")
    result = {"date": args.date or datetime.date.today().isoformat(), "pinglyscript": version,
              "note": "sl: llGetUsedMemory in Second Life (median of every run); sandbox: the script checker's estimate "
                      "(peak = code + values). delta: the difference to the empty test.", "tests": {}}
    print("%-16s %8s %8s %8s %8s %7s" % ("test", "SL", "SL d", "box", "box d", "off"))
    for name in [n for n in known if n in sl] + sorted(n for n in sl if n not in known):
        d = sl[name]
        used = median(d["start"])
        entry = {"family": known.get(name, ("?", 0))[0], "size": known.get(name, ("?", 0))[1],
                 "sl": {"used": used, "inner": median(d["inner"]), "free": median(d["free"]), "runs": len(d["start"]),
                        "min": min(d["start"]) if d["start"] else None, "max": max(d["start"]) if d["start"] else None,
                        "after_crossing": median(d["after_crossing"])},
                 "sandbox": box.get(name, {})}
        sl_d = used - base_sl if used is not None and base_sl is not None else None
        box_peak = box.get(name, {}).get("peak")
        box_d = box_peak - base_box if box_peak is not None and base_box is not None else None
        entry["delta_sl"], entry["delta_sandbox"] = sl_d, box_d
        off = None
        if sl_d and box_d is not None:
            off = round(100.0 * (box_d - sl_d) / sl_d, 1)
        entry["delta_off_percent"] = off
        result["tests"][name] = entry
        print("%-16s %8s %8s %8s %8s %7s" % (name, used, sl_d, box_peak, box_d, "" if off is None else "%+.0f%%" % off))
    path = os.path.join(args.store, "fasit", "memfasit-%s.json" % result["date"])
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(result, f, indent=1, sort_keys=True)
        f.write("\n")
    print("wrote %s" % os.path.relpath(path, args.store))
    return 0


def num(v):
    try:
        return float(v)
    except (TypeError, ValueError):
        return None


def extra(row, key):
    m = re.search(r"(?:^|;)%s=([^;]*)" % re.escape(key), row.get("extra", ""))
    return m.group(1) if m else None


def fmt(v, d=1):
    if v is None:
        return "-"
    return ("%." + str(d) + "f") % v


def report_text(store):
    lines = ["# SL measure report", "", "Made %s from the logs in this folder." % datetime.date.today().isoformat(), ""]
    for path in sorted(glob.glob(os.path.join(store, "logs", "*.csv"))):
        rows = read_csv(path)
        if not rows:
            continue
        tag = rows[0].get("tag", os.path.basename(path))
        t0, t1 = int(rows[0]["unix"] or 0), int(rows[-1]["unix"] or 0)
        day = lambda t: datetime.datetime.fromtimestamp(t, datetime.timezone.utc).strftime("%Y-%m-%d %H:%M UTC")
        kinds = {}
        for r in rows:
            kinds[r["kind"]] = kinds.get(r["kind"], 0) + 1
        lines += ["## %s" % tag, "", "%d rows from %s to %s. %s." % (len(rows), day(t0), day(t1),
                  ", ".join("%s %d" % (KINDS.get(k, k), n) for k, n in sorted(kinds.items())))]
        flags_l = sum(1 for r in rows if "L" in r.get("flags", ""))
        flags_m = sum(1 for r in rows if "M" in r.get("flags", ""))
        starts = [r for r in rows if r["kind"] == "B"]
        lines += ["", "- Script starts (reset, new script or region restart): %d. Lost state (L): %d rows. Region changed "
                  "without a changed event (M): %d rows." % (len(starts), flags_l, flags_m)]
        # region crossings
        cross = [i for i, r in enumerate(rows) if r["kind"] in ("X", "T")]
        if cross:
            lines += ["", "### Region crossings and teleports", "",
                      "| when | kind | from | to | speed before | timer stop (ms) | speed back after (s) | biggest late timer in burst (ms) | lost link messages | biggest jump (m) |",
                      "|---|---|---|---|---|---|---|---|---|---|"]
            for i in cross:
                r = rows[i]
                t = int(r["unix"] or 0)
                burst = [b for b in rows[i + 1:] if int(b["unix"] or 0) - t <= 20]
                back = next((b for b in rows[i + 1:] if b["kind"] == "U"), None)
                back_s = extra(back, "after_s") if back and int(back["unix"] or 0) - t < 600 else None
                gaps = [num(b["gap_ms"]) for b in burst if num(b["gap_ms"]) is not None]
                lost = sum(int(num(b["ping_lost"]) or 0) for b in burst)
                jumps = [num(b["jump"]) for b in burst if num(b["jump"]) is not None]
                lines.append("| %s | %s | %s | %s | %s | %s | %s | %s | %d | %s |" % (
                    day(t), KINDS[r["kind"]], extra(r, "from") or "-", r["region"], extra(r, "speed_before") or "-",
                    extra(r, "event_gap_ms") or "-", back_s or "-", fmt(max(gaps), 0) if gaps else "-", lost,
                    fmt(max(jumps)) if jumps else "-"))
        # lag per region
        regions = {}
        for r in rows:
            if r["kind"] in ("S", "U"):
                regions.setdefault(r["region"], []).append(r)
        if regions:
            lines += ["", "### Lag per region (measurements)", "",
                      "| region | rows | frame rate (median / lowest) | time dilation (median / lowest) | avatars (most) | job ms (median / most) | late timer ms (median / most) |",
                      "|---|---|---|---|---|---|---|"]
            for name, rs in sorted(regions.items(), key=lambda kv: -len(kv[1])):
                fps = [num(r["fps"]) for r in rs if num(r["fps"]) is not None]
                dil = [num(r["dil"]) for r in rs if num(r["dil"]) is not None]
                ag = [num(r["agents"]) for r in rs if num(r["agents"]) is not None]
                job = [num(r["job_ms"]) for r in rs if num(r["job_ms"]) is not None]
                gap = [num(r["gap_ms"]) for r in rs if num(r["gap_ms"]) is not None]
                lines.append("| %s | %d | %s / %s | %s / %s | %s | %s / %s | %s / %s |" % (
                    name, len(rs), fmt(median(fps)), fmt(min(fps) if fps else None), fmt(median(dil), 3),
                    fmt(min(dil) if dil else None, 3), fmt(max(ag) if ag else None, 0), fmt(median(job)),
                    fmt(max(job) if job else None), fmt(median(gap), 0), fmt(max(gap) if gap else None, 0)))
        used = [num(r["used"]) for r in rows if num(r["used"]) is not None]
        free = [num(r["free"]) for r in rows if num(r["free"]) is not None]
        sp = [num(r["spmax"]) for r in rows if num(r["spmax"])]
        if used:
            lines += ["", "### The logger's own memory", "",
                      "Used: %s to %s bytes (median %s). Least free: %s bytes. Highest profiler peak: %s bytes. "
                      "A used value that keeps growing over days would be a leak." % (
                          fmt(min(used), 0), fmt(max(used), 0), fmt(median(used), 0), fmt(min(free) if free else None, 0),
                          fmt(max(sp) if sp else None, 0))]
        lines.append("")
    fasits = sorted(glob.glob(os.path.join(store, "fasit", "memfasit-*.json")))
    if fasits:
        with open(fasits[-1], encoding="utf-8") as f:
            fa = json.load(f)
        lines += ["## Memory tests (%s, script checker %s)" % (fa.get("date"), fa.get("pinglyscript")), "",
                  "| test | Second Life used | runs | spread | after crossing | difference to empty | checker's difference | checker off by |",
                  "|---|---|---|---|---|---|---|---|"]
        for name, e in fa.get("tests", {}).items():
            s = e.get("sl", {})
            spread = (s["max"] - s["min"]) if s.get("max") is not None and s.get("min") is not None else None
            lines.append("| %s | %s | %s | %s | %s | %s | %s | %s |" % (
                name, fmt(s.get("used"), 0), s.get("runs", "-"), fmt(spread, 0), fmt(s.get("after_crossing"), 0),
                fmt(e.get("delta_sl"), 0), fmt(e.get("delta_sandbox"), 0),
                "-" if e.get("delta_off_percent") is None else "%+.0f %%" % e["delta_off_percent"]))
        lines.append("")
    return "\n".join(lines)


def cmd_report(args):
    check_store(args.store)
    if not glob.glob(os.path.join(args.store, "logs", "*.csv")) and not glob.glob(os.path.join(args.store, "fasit", "*.json")):
        fail("nothing to report in %s: read a dump first (slm.py read)" % args.store)
    text = report_text(args.store)
    out = args.out or os.path.join(args.store, "reports", "report-%s.md" % datetime.date.today().isoformat())
    if inside(out, REPO):
        fail("the report names regions: write it outside the PinglyMotion repository")
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write(text + "\n")
    print(text)
    print("\nwrote %s" % out)
    return 0


def cmd_scan(args):
    """Joins sim analyser exports (files, or the store's raw/ folder) and writes the report and the coverage map."""
    paths = list(args.files)
    if not paths and args.store:
        paths = sorted(glob.glob(os.path.join(args.store, "raw", "*.txt")))
    if not paths:
        fail("give export files (saved chat logs) or --store with a folder you have read them into")
    text = []
    for path in paths:
        with open(path, encoding="utf-8", errors="replace") as f:
            text.append(f.read())
    scan = parse_scan("\n".join(text))
    if not scan["objects"] and not scan["parcels"]:
        fail("no sim analyser export (SLM|SH ... SLM|SE lines) found: use Report, then Export in the HUD, and save the chat")
    a = slmscan.analyse(scan, target=args.target, cut=args.cut, top=args.top)
    out, page = args.out, args.map
    if args.store:
        stamp = datetime.date.today().isoformat()
        out = out or os.path.join(args.store, "reports", "scan-%s.md" % stamp)
        page = page or os.path.join(args.store, "reports", "scan-%s.html" % stamp)
        check_store(args.store)
    for target in (out, page):
        if target and inside(target, REPO):
            fail("the report holds object names and positions: write it outside the PinglyMotion repository")
    report = slmscan.report_text(a)
    for target, content in ((out, report), (page, slmscan.map_html(a) if page else "")):
        if target:
            os.makedirs(os.path.dirname(os.path.abspath(target)), exist_ok=True)
            with open(target, "w", encoding="utf-8", newline="\n") as f:
                f.write(content.rstrip("\n") + "\n")
    print(report)
    for target in (out, page):
        if target:
            print("wrote %s" % target)
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(description="SL measure reader: read, compare and report (see the top of this file).")
    sub = ap.add_subparsers(dest="cmd", required=True)
    r = sub.add_parser("read", help="read a chat log, a dump or a CSV file into the folder")
    r.add_argument("files", nargs="+", help="files to read; - reads what you paste (end with Ctrl+Z Enter on Windows, Ctrl+D elsewhere)")
    r.add_argument("--store", required=True, help="your private folder for the logs")
    r.add_argument("--date", help="the date for the memory test file (default today)")
    r.add_argument("--tag", help="the logger's name for a CSV file without a tag column")
    r.add_argument("--commit", action="store_true", help="commit the folder when it is a git repository")
    r.add_argument("--push", action="store_true", help="also push that commit (only to a folder on this PC or a GitHub repository that is not public)")
    c = sub.add_parser("compare", help="compare the memory tests with the script checker")
    c.add_argument("--store", required=True)
    c.add_argument("--pinglyscript", default="pinglyscript", help="the pinglyscript program (default: the one on your PATH)")
    c.add_argument("--date", help="only the memory tests read on this date")
    p = sub.add_parser("report", help="write a report over every log")
    p.add_argument("--store", required=True)
    p.add_argument("--out", help="the report file (default reports/report-<date>.md in the folder)")
    s = sub.add_parser("scan", help="join sim analyser exports: estimate, what is missing, gain per removal, coverage map")
    s.add_argument("files", nargs="*", help="saved chat logs with the HUD's export (default: raw/ in --store)")
    s.add_argument("--store", help="your private folder (reports go to reports/ in it)")
    s.add_argument("--target", type=int, help="a script count to reach: says how many scripts per land impact the rest must hold")
    s.add_argument("--cut", type=int, help="scripts to remove: says how many of the heaviest objects that takes")
    s.add_argument("--top", type=int, default=12, help="models to list (default 12)")
    s.add_argument("--out", help="the report file (Markdown)")
    s.add_argument("--map", help="the coverage map file (one HTML page)")
    args = ap.parse_args(argv)
    return {"read": cmd_read, "compare": cmd_compare, "report": cmd_report, "scan": cmd_scan}[args.cmd](args)


if __name__ == "__main__":
    sys.exit(main())
