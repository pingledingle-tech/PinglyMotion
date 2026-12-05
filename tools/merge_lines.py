#!/usr/bin/env python3
"""Merge the shared list files line by line, so jobs stop colliding over them.

Many jobs edit the same two table files (docs/STATUS.md, docs/packages/WISHES.md).
Plain git calls it a conflict
when two jobs change lines that are merely next to each other, for example two
neighbouring table rows, or when both add a row at the same place. This script
treats such changes as independent: a line changed by one side only is taken from
that side, rows added at the same place by both sides are both kept (ours first),
and only a line that both sides changed differently is still a conflict. Two rows
added at the same place for the same wish (same date, source and wish) but worded
differently are a conflict too, so a row is never written twice.

Two ways to use it:

  python3 tools/merge_lines.py BASE OURS THEIRS [PATH]
      the git merge driver (registered by tools/setup_clone.sh, used for the files
      named in .gitattributes with merge=pinglylines); writes the result into OURS,
      exit 0 when merged, 1 with conflict markers when a real conflict is left.
      docs/STATUS.md is generated, so there a real conflict keeps our side and
      exits 0: "sync" (or tools/work.py render-status --write) renders it again.

  python3 tools/merge_lines.py sync
      bring the current branch up to date with main: fetch origin/main, merge it
      (with the driver above), re-render docs/STATUS.md and commit the result.
      Stops with a list of files when a real conflict needs a person or an agent.
"""
import difflib
import os
import subprocess
import sys

DRIVER = "pinglylines"
GENERATED = ("docs/STATUS.md",)


def _changes(base, other):
    """The edits that turn base into other: (start, end, new lines) on base positions."""
    matcher = difflib.SequenceMatcher(None, base, other, autojunk=False)
    return [(i1, i2, tuple(other[j1:j2]))
            for tag, i1, i2, j1, j2 in matcher.get_opcodes() if tag != "equal"]


def _row_key(line):
    """A table row is known by its first three cells (date, source, wish), other lines by themselves."""
    cells = [c.strip() for c in line.strip().strip("|").split("|")]
    return tuple(cells[:3]) if line.lstrip().startswith("|") and len(cells) >= 3 else None


def _same_rows(first, second):
    keys = {_row_key(line) for line in first} - {None}
    return any(_row_key(line) in keys for line in second)


def merge_lines(base, ours, theirs):
    """Three-way merge of lists of lines. Returns the merged list, or None on a real conflict."""
    ours_changes = _changes(base, ours)
    # a table row that both sides added word for word, even at different places, is kept once
    ours_rows = {line for _s, _e, new in ours_changes for line in new if line.lstrip().startswith("|")}
    theirs_changes = []
    for start, end, new in _changes(base, theirs):
        kept = tuple(line for line in new if line not in ours_rows)
        if kept or end > start:
            theirs_changes.append((start, end, kept))
    events = [(c, 0) for c in ours_changes] + [(c, 1) for c in theirs_changes]
    # by position; at the same position a pure insertion comes before a replacement, ours before theirs
    events.sort(key=lambda e: (e[0][0], e[0][1] > e[0][0], e[1]))
    out = []
    pos = 0
    last = None
    for (start, end, new), _side in events:
        if last is not None and (start, end, new) == last:
            continue                      # both sides made the same change
        if start < pos:
            return None                   # overlaps a change the other side made
        if last is not None and start == end == last[0] == last[1]:
            # both sides added rows at the same place: a row added word for word by both is
            # kept once; the same wish added twice in other words is a conflict
            new = tuple(line for line in new
                        if not (line.lstrip().startswith("|") and line in last[2]))
            if _same_rows(last[2], new):
                return None
        out.extend(base[pos:start])
        out.extend(new)
        pos = end
        last = (start, end, (last[2] + new) if last and start == end == last[0] == last[1] else new)
    out.extend(base[pos:])
    return out


def _read(path):
    with open(path, encoding="utf-8", newline="") as handle:
        return handle.read().splitlines(keepends=True)


def driver(base_path, ours_path, theirs_path, path=""):
    try:
        base, ours, theirs = _read(base_path), _read(ours_path), _read(theirs_path)
    except (OSError, UnicodeDecodeError):
        merged = None
    else:
        merged = merge_lines(base, ours, theirs)
    if merged is None and path.replace("\\", "/") in GENERATED:
        print("%s: kept our side; render it again (python3 tools/work.py render-status --write)" % path)
        return 0
    if merged is None:
        # a real conflict: let git write its usual markers into OURS
        result = subprocess.run(["git", "merge-file", "-L", "ours", "-L", "base", "-L", "theirs",
                                 ours_path, base_path, theirs_path])
        return 1 if result.returncode else 0
    with open(ours_path, "w", encoding="utf-8", newline="") as handle:
        handle.write("".join(merged))
    return 0


def _git(*args, check=True):
    return subprocess.run(["git"] + list(args), check=check, text=True, capture_output=True)


def ensure_driver():
    _git("config", "merge.%s.name" % DRIVER, "line-by-line merge of the shared list files")
    _git("config", "merge.%s.driver" % DRIVER, "python3 tools/merge_lines.py %O %A %B %P")


def sync():
    root = _git("rev-parse", "--show-toplevel").stdout.strip()
    os.chdir(root)
    if _git("status", "--porcelain", "--untracked-files=no").stdout.strip():
        print("Commit or stash your changes first.")
        return 1
    ensure_driver()
    fetch = _git("fetch", "origin", "main", check=False)
    if fetch.returncode:
        print(fetch.stderr.strip())
        return 1
    merge = _git("merge", "--no-edit", "origin/main", check=False)
    print(merge.stdout.strip())
    if merge.returncode:
        left = _git("diff", "--name-only", "--diff-filter=U").stdout.split()
        print("Real conflicts left (both sides changed the same lines): " + ", ".join(left or ["?"]))
        print("Fix them, then: git add <files> && git commit --no-edit && python3 tools/merge_lines.py sync")
        return 1
    render = subprocess.run([sys.executable, "tools/work.py", "render-status", "--write", "--no-remote"],
                            text=True, capture_output=True)
    if render.returncode:
        print(render.stdout + render.stderr)
        return 1
    if _git("status", "--porcelain", "--", "docs/STATUS.md").stdout.strip():
        _git("add", "docs/STATUS.md")
        _git("commit", "-m", "Re-render docs/STATUS.md after merging main")
        print("Re-rendered docs/STATUS.md.")
    print("Up to date with main.")
    return 0


def main(argv):
    if len(argv) == 2 and argv[1] == "sync":
        return sync()
    if len(argv) in (4, 5):
        return driver(*argv[1:])
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
