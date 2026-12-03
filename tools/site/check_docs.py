#!/usr/bin/env python3
"""Keeps the overview documents from drifting away from the facts they sum up.

    python3 tools/site/check_docs.py

What it checks (offline, standard library only, under a second):

1. docs/STATUS.md is exactly what `python3 tools/work.py render-status --write` makes from
   docs/packages/ and docs/testing/next-beta.md.
2. A work package that has tasks and every task ticked is not "running", "waiting" or "next"; a
   package with open tasks is not "done".
3. The clip counts written in README.md, docs/PRODUCT.md, docs/IDEAS.md, docs/ROADMAP.md and
   docs/packages/PARKED.md match library/index.json (total, CMU, Mesh2Motion).
4. Every document file in docs/ (and docs/research, docs/rezless, docs/packages, docs/testing) is
   named in the document overview docs/README.md. A translated page such as manual.de.html counts
   when the overview names `manual.<code>.html`.
5. The current overview texts do not send the reader to the old jobs list or the old owner test
   list on GitHub (issues 74 and 47), which the work packages replaced.

`python3 tools/site/check_docs.py --with-app [BASE [HEAD]]` is the pre-push warning: the program
(src/, library/, bin/data/) changed but no overview text did.

Exit code 1 when something is wrong, with one line per problem and what to run to fix it.
"""
import glob
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools"))

import work  # noqa: E402

COUNT_FILES = ["README.md", "docs/PRODUCT.md", "docs/IDEAS.md", "docs/ROADMAP.md", "docs/packages/PARKED.md"]
OLD_LIST_FILES = ["README.md", "docs/README.md", "docs/PRODUCT.md", "docs/ROADMAP.md"]
INDEX_FOLDERS = ["docs", "docs/research", "docs/rezless", "docs/packages", "docs/testing"]
INDEX_SUFFIXES = (".md", ".html")
# not documents of their own: the folder's own readme is named by its folder, and the generated
# figures and the website's shared parts are named in their rows
INDEX_SKIP = {"docs/README.md", "docs/work/README.md"}


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as handle:
        return handle.read()


def library_counts(root=ROOT):
    """(total, {source: count}) from library/index.json."""
    with open(os.path.join(root, "library", "index.json"), encoding="utf-8") as handle:
        data = json.load(handle)
    clips = data["clips"] if isinstance(data, dict) else data
    sources = {}
    for clip in clips:
        key = clip.get("source", "")
        sources[key] = sources.get(key, 0) + 1
    return len(clips), sources


def check_status(root=ROOT):
    old = os.getcwd()
    os.chdir(root)
    try:
        want = work.render_status(work.load_packages(), open_pulls=None, open_tests=work.count_open_tests())
    finally:
        os.chdir(old)
    with open(os.path.join(root, "docs", "STATUS.md"), encoding="utf-8") as handle:
        have = handle.read()
    if have != want:
        return ["docs/STATUS.md is out of date: run `python3 tools/work.py render-status --write`"]
    return []


def check_packages(root=ROOT):
    problems = []
    old = os.getcwd()
    os.chdir(root)
    try:
        packages = work.load_packages()
    finally:
        os.chdir(old)
    for p in packages:
        status = p.get("status", "")
        total = p["done"] + p["todo"]
        name = p.get("id", p["file"])
        if total and p["todo"] == 0 and status in ("running", "waiting", "next"):
            problems.append("%s has every task ticked but its status is \"%s\": set it to done" % (name, status))
        if status == "done" and p["todo"] > 0:
            problems.append("%s is \"done\" but has %d open task(s)" % (name, p["todo"]))
    return problems


COUNT = re.compile(r"(?<![\w.#/-])(\d{2,4})\s+(?:ready-made\s+|Mesh2Motion\s+|CMU\s+)?clips?\b(\s+from\s+(?:the\s+)?\[?\w+)?")
FROM_COUNT = re.compile(r"(?<![\w.#/-])(\d{2,4})\s+(?:from\s+(?:the\s+)?)?(\[?CMU|\[?Mesh2Motion)", re.I)


def clip_claims(text):
    """[(number, kind)] where kind is "total", "cmu" or "mesh2motion"; only counts that name the
    whole library or one of its two sources, not other numbers (such as "45 clips" of a removed set)."""
    claims = []
    seen = set()
    for m in FROM_COUNT.finditer(text):
        claims.append((int(m.group(1)), "cmu" if "cmu" in m.group(2).lower() else "mesh2motion"))
        seen.add(m.start(1))
    for m in COUNT.finditer(text):
        if m.start(1) in seen:
            continue
        number = int(m.group(1))
        named = m.group(0)
        if re.search(r"Mesh2Motion", named, re.I):
            claims.append((number, "mesh2motion"))
        elif re.search(r"CMU", named):
            claims.append((number, "cmu"))
        else:
            claims.append((number, "total"))
    return claims


def check_clip_counts(root=ROOT, files=None):
    total, sources = library_counts(root)
    want = {"total": total, "cmu": sources.get("cmu", 0), "mesh2motion": sources.get("mesh2motion", 0)}
    problems = []
    for path in files or COUNT_FILES:
        full = os.path.join(root, path)
        if not os.path.isfile(full):
            continue
        with open(full, encoding="utf-8") as handle:
            text = handle.read()
        # lines about history ("576 in all", "45 clips ... removed") say what was true then
        for line in text.splitlines():
            if re.search(r"removed|until|then |were in|was in|used to|before", line, re.I):
                continue
            for number, kind in clip_claims(line):
                if number != want[kind]:
                    problems.append("%s says %d %s clips but library/index.json has %d: fix the number" % (
                        path, number, "library" if kind == "total" else kind, want[kind]))
    return problems


def indexed(name_or_path, overview):
    if name_or_path in overview:
        return True
    # translated pages: manual.de.html is covered by `manual.<code>.html`
    generic = re.sub(r"\.([a-z]{2})\.(html|md)$", r".<code>.\2", name_or_path)
    return generic != name_or_path and generic in overview


def check_index(root=ROOT):
    overview = read("docs/README.md") if root == ROOT else open(os.path.join(root, "docs", "README.md"), encoding="utf-8").read()
    problems = []
    for folder in INDEX_FOLDERS:
        for path in sorted(glob.glob(os.path.join(root, folder, "*"))):
            if not path.endswith(INDEX_SUFFIXES):
                continue
            rel = os.path.relpath(path, root).replace(os.sep, "/")
            if rel in INDEX_SKIP or re.match(r"docs/packages/WP-\d+.*\.md$", rel):
                continue    # the work packages are named as a folder: packages/ and PARKED.md
            inside = rel[len("docs/"):]
            if not (indexed(inside, overview) or indexed(os.path.basename(inside), overview) and "/" not in inside):
                problems.append("docs/README.md does not list %s: add a row for it" % rel)
    return problems


OLD_LISTS = re.compile(r"(issue\s+(74|47)\b|issues/(74|47)\b|#(74|47)\b)")


def check_old_lists(root=ROOT, files=None):
    problems = []
    for path in files or OLD_LIST_FILES:
        full = os.path.join(root, path)
        if not os.path.isfile(full):
            continue
        with open(full, encoding="utf-8") as handle:
            for number, line in enumerate(handle, 1):
                if OLD_LISTS.search(line):
                    problems.append("%s:%d points to the old jobs list or owner test list (issue 74 or 47): "
                                    "use docs/packages/ and docs/testing/next-beta.md" % (path, number))
    return problems


APP_PREFIXES = ("src/", "library/", "bin/data/")
OVERVIEW_FILES = ("docs/STATUS.md", "docs/ROADMAP.md", "docs/PRODUCT.md", "docs/testing/next-beta.md")


def check_with_app(changed):
    """A warning (not an error) for a change that touches the program but none of the overview texts.
    changed: the paths a branch changes. Returns [] or one line."""
    app = [p for p in changed if p.startswith(APP_PREFIXES)]
    seen = [p for p in changed if p in OVERVIEW_FILES or p.startswith("docs/packages/")]
    if app and not seen:
        return ["the program changed (%s%s) but no work package, STATUS, ROADMAP, PRODUCT or next-beta.md did: "
                "tick the package and run `python3 tools/work.py render-status --write`, or say in the pull "
                "request why nothing in the overviews changes" % (app[0], " and %d more" % (len(app) - 1) if len(app) > 1 else "")]
    return []


def changed_files(base, head):
    import subprocess
    out = subprocess.run(["git", "diff", "--name-only", "%s...%s" % (base, head)], cwd=ROOT,
                         capture_output=True, text=True)
    return out.stdout.split() if out.returncode == 0 else []


def all_problems(root=ROOT):
    return (check_status(root) + check_packages(root) + check_clip_counts(root)
            + check_index(root) + check_old_lists(root))


def main():
    if "--with-app" in sys.argv:
        args = [a for a in sys.argv[1:] if not a.startswith("--")]
        lines = check_with_app(changed_files(args[0] if args else "origin/main", args[1] if len(args) > 1 else "HEAD"))
        for line in lines:
            print("docs: " + line)
        return 1 if lines else 0
    problems = all_problems()
    for line in problems:
        print("docs: " + line)
    if problems:
        print("%d problem(s). The overview documents must match the facts (CLAUDE.md, \"Single source of truth\")." % len(problems))
        return 1
    print("The overview documents match the facts.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
