#!/usr/bin/env python3
"""Which third-party parts are pinned by hand, and is there a newer one? (owner, 6 Dec 2026: «rutiner for at vi
har oppdatert 3. part i alle ledd»; routine in docs/THIRD_PARTY.md)

Dependabot proposes updates for the GitHub Actions and the pinned Python files every week (.github/dependabot.yml)
and warns about known security holes in them. The parts below are pinned in workflow or CMake text that Dependabot
cannot read, so this script reads each pin from its file, asks the part's own public source for the newest
version, and writes a short table in Markdown. The Weekly report workflow runs it every night and adds the table
to its summary; a part that is behind gets a GitHub warning line, so it shows on the run page.

Read-only: it only reads files in this repository and public answers from api.github.com and pypi.org.

Usage: python3 tools/third_party_check.py           the table (network)
       python3 tools/third_party_check.py --pins    only the pins read from the files (no network)
"""

import json
import os
import re
import sys
import urllib.request

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")

# name, file, pattern whose group 1 is the pinned value, kind of upstream check, upstream
PINS = [
    ("Qt", ".github/workflows/release.yml", r"QT_VERSION: '([0-9.]+)'", "github-tag", "qt/qtbase"),
    ("ccache (Windows build)", ".github/workflows/build.yml", r"CCACHE_VERSION: '([0-9.]+)'", "github-release", "ccache/ccache"),
    ("Emscripten (web builds)", ".github/workflows/web.yml", r"EMSDK_VERSION: '([0-9.]+)'", "github-tag", "emscripten-core/emsdk"),
    ("SLua engine (commit)", "cmake/slua.cmake", r'PINGLYMOTION_SLUA_COMMIT "([0-9a-f]{40})"', "github-commit", "secondlife/slua"),
    ("aqtinstall (web builds)", "tools/ci/aqt-web-requirements.txt", r"^aqtinstall==([0-9.]+)", "pypi", "aqtinstall"),
    ("aqtinstall commit (desktop builds)", ".github/workflows/build.yml", r"aqtsource: 'git\+https://github\.com/miurahr/aqtinstall\.git@([0-9a-f]{40})'", "github-commit", "miurahr/aqtinstall"),
    ("Blender module bpy (test)", ".github/workflows/blender.yml", r'BPY_VERSION: "([0-9.]+)"', "pypi", "bpy"),
]

# the same value must be the same everywhere it is pinned
SAME_EVERYWHERE = [
    (r"QT_VERSION: '([0-9.]+)'", [".github/workflows/release.yml", ".github/workflows/latest.yml",
                                  ".github/workflows/web.yml", ".github/workflows/scriptlab-web.yml"]),
    (r"version: '([0-9.]+)'\n\s+arch:", [".github/workflows/build.yml"]),
    (r"CCACHE_VERSION: '([0-9.]+)'", [".github/workflows/build.yml", ".github/workflows/latest.yml"]),
    (r"EMSDK_VERSION: '([0-9.]+)'", [".github/workflows/web.yml", ".github/workflows/scriptlab-web.yml"]),
    (r"aqtsource: 'git\+https://github\.com/miurahr/aqtinstall\.git@([0-9a-f]{40})'",
     [".github/workflows/build.yml", ".github/workflows/release.yml", ".github/workflows/latest.yml"]),
]


def read(rel):
    with open(os.path.join(ROOT, rel), encoding="utf-8") as f:
        return f.read()


def pins():
    """[(name, file, value)] read from the files; value is None when the pattern is not found."""
    out = []
    for name, rel, pattern, _, _ in PINS:
        m = re.search(pattern, read(rel), re.M)
        out.append((name, rel, m.group(1) if m else None))
    return out


def mismatches():
    """Lines about one pin that has two values in the repository."""
    out = []
    for pattern, files in SAME_EVERYWHERE:
        seen = {}
        for rel in files:
            for value in re.findall(pattern, read(rel)):
                seen.setdefault(value, []).append(rel)
        if len(seen) > 1:
            out.append("%s differs: %s" % (pattern.split(":")[0], "; ".join("%s in %s" % (v, ", ".join(sorted(set(f)))) for v, f in sorted(seen.items()))))
    return out


def version_key(text):
    return tuple(int(p) for p in re.findall(r"\d+", text))


def newest_stable(versions):
    """The highest plain x.y[.z] version (no rc, beta, alpha or dev)."""
    plain = [v for v in versions if re.fullmatch(r"v?\d+(\.\d+)+", v)]
    return max(plain, key=version_key).lstrip("v") if plain else None


def fetch(url):
    request = urllib.request.Request(url, headers={"User-Agent": "third-party-check", "Accept": "application/json"})
    token = os.environ.get("GH_TOKEN")
    if token and url.startswith("https://api.github.com/"):
        request.add_header("Authorization", "Bearer " + token)
    with urllib.request.urlopen(request, timeout=30) as answer:
        return json.load(answer)


def upstream(kind, where, current):
    """(newest, behind) or raises."""
    if kind == "pypi":
        newest = newest_stable(list(fetch("https://pypi.org/pypi/%s/json" % where)["releases"]))
    elif kind == "github-release":
        newest = newest_stable([r["tag_name"] for r in fetch("https://api.github.com/repos/%s/releases?per_page=30" % where) if not r.get("prerelease")])
    elif kind == "github-tag":
        newest = newest_stable([t["name"] for t in fetch("https://api.github.com/repos/%s/tags?per_page=100" % where)])
    elif kind == "github-commit":
        repo = fetch("https://api.github.com/repos/%s" % where)
        compare = fetch("https://api.github.com/repos/%s/compare/%s...%s" % (where, current, repo["default_branch"]))
        ahead = int(compare.get("ahead_by", 0))
        return ("%d newer commits on %s" % (ahead, repo["default_branch"]) if ahead else "same", ahead > 0)
    else:
        raise ValueError(kind)
    if newest is None:
        return ("unknown", False)
    return (newest, version_key(newest) > version_key(current))


def main(argv):
    found = pins()
    if "--pins" in argv:
        for name, rel, value in found:
            print("%s: %s (%s)" % (name, value, rel))
        for line in mismatches():
            print("MISMATCH: " + line)
        return 0
    print("## Third-party parts pinned by hand\n")
    print("Dependabot covers the GitHub Actions and the pinned Python files. These are checked here (docs/THIRD_PARTY.md).\n")
    print("| Part | Pinned | Newest | Where |")
    print("|---|---|---|---|")
    behind = []
    for (name, rel, value), (_, _, _, kind, where) in zip(found, PINS):
        if value is None:
            print("| %s | not found | - | `%s` |" % (name, rel))
            behind.append("%s: the pin was not found in %s" % (name, rel))
            continue
        try:
            newest, is_behind = upstream(kind, where, value)
        except Exception as error:  # a failed lookup is reported, never a crash of the report
            newest, is_behind = "could not ask (%s)" % type(error).__name__, False
        shown = value[:12] if kind == "github-commit" else value
        print("| %s | %s | %s%s | `%s` |" % (name, shown, newest, " (update?)" if is_behind else "", rel))
        if is_behind:
            behind.append("%s: %s pinned, %s upstream" % (name, shown, newest))
    for line in mismatches():
        behind.append(line)
    print()
    if behind:
        for line in behind:
            print("- " + line)
            # a warning line on the run page (GitHub reads it from the output of a step)
            sys.stderr.write("::warning title=Third-party part behind::%s\n" % line)
    else:
        print("Everything pinned by hand is the newest stable version.")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
