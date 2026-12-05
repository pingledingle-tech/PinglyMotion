#!/usr/bin/env python3
"""Builds the clip list of the website's library page (docs/library.html, WP-18) from library/index.json.

Only clips from the sources in ALLOWED go on the page: sources whose licence lets anyone pass the files on.
A clip from any other source stops the build with a message, so a new source never reaches the website
by accident; adding one to ALLOWED needs a licence check written in docs/packages/WP-18-library-page.md.

The list is docs/library_page/clips.json, with the page's script library.js beside it (committed, so the page and the tests read a plain file;
tests/test_site_library.py checks that it is up to date). The BVH files themselves stay in library/;
the website build copies exactly the listed files next to the page (--site).

Usage: python3 tools/site/build_library.py               write docs/library_page/clips.json
       python3 tools/site/build_library.py --check       exit 1 when docs/library_page/clips.json is not up to date
       python3 tools/site/build_library.py --site DIR    copy the page's BVH files to DIR/library/bvh/

Licensed under the GNU General Public License version 2 or later.
"""

import hashlib
import json
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
INDEX = os.path.join(ROOT, "library", "index.json")
OUT = os.path.join(ROOT, "docs", "library_page", "clips.json")

# Sources that may be passed on, with the short licence the page shows (the page translates it by "key")
# and where the licence was read. Checked 5 December 2026 (docs/packages/WP-18-library-page.md).
ALLOWED = {
    "mesh2motion": {
        "key": "cc0",
        "licence": "CC0 1.0",
        "licence_url": "https://creativecommons.org/publicdomain/zero/1.0/",
    },
    "cmu": {
        "key": "cmu",
        "licence": "May be copied, changed and passed on without permission (CMU FAQ); no formal licence text",
        "licence_url": "http://mocap.cs.cmu.edu/faqs.php",
    },
}

# the clip fields the page needs; everything else stays in library/index.json
FIELDS = ["id", "name", "description", "tags", "source", "frames", "fps", "duration_s", "file", "bytes"]


class BuildError(Exception):
    pass


def build(index):
    sources = {}
    clips = []
    seen = set()
    for c in index["clips"]:
        src = c.get("source")
        if src not in ALLOWED:
            raise BuildError("clip %s comes from source %r, which is not allowed on the website" % (c.get("id"), src))
        f = c["file"]
        if f.startswith("/") or ".." in f.split("/") or not f.startswith(src + "/") or not f.endswith(".bvh"):
            raise BuildError("clip %s has an unexpected file path %r" % (c["id"], f))
        if c["id"] in seen:
            raise BuildError("clip id %s is listed twice" % c["id"])
        seen.add(c["id"])
        clips.append({k: c[k] for k in FIELDS})
        if src not in sources:
            s = index["sources"][src]
            sources[src] = dict(ALLOWED[src], name=s["name"], url=s["url"], credit=s["credit"])
    clips.sort(key=lambda c: (c["name"].lower(), c["id"]))
    return {"note": "Built by tools/site/build_library.py from library/index.json; do not edit by hand.",
            "sources": {k: sources[k] for k in sorted(sources)}, "clips": clips}


def render(data):
    """One clip per line, so a change to the library shows as a small diff."""
    one = lambda v: json.dumps(v, ensure_ascii=False, separators=(",", ":"))
    lines = ['{"note":%s,' % one(data["note"]), '"sources":%s,' % one(data["sources"]), '"clips":[']
    lines += [one(c) + ("," if i < len(data["clips"]) - 1 else "") for i, c in enumerate(data["clips"])]
    return "\n".join(lines) + "\n]}\n"


def load_index():
    with open(INDEX, encoding="utf-8") as f:
        return json.load(f)


def copy_site(data, site, index):
    """Copies the listed BVH files to <site>/library/bvh/, checking each file's SHA-256 against library/index.json."""
    base = os.path.join(site, "library", "bvh")
    sha = {c["id"]: c["sha256"] for c in index["clips"]}
    for c in data["clips"]:
        src = os.path.join(ROOT, "library", *c["file"].split("/"))
        with open(src, "rb") as f:
            body = f.read()
        if hashlib.sha256(body).hexdigest() != sha[c["id"]]:
            raise BuildError("%s does not match its SHA-256 in library/index.json" % c["file"])
        dst = os.path.join(base, *c["file"].split("/"))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        with open(dst, "wb") as f:
            f.write(body)
    os.makedirs(os.path.join(site, "library"), exist_ok=True)
    shutil.copyfile(OUT, os.path.join(site, "library", "clips.json"))
    for name in ("library.js",):
        shutil.copyfile(os.path.join(ROOT, "docs", "library_page", name), os.path.join(site, "library", name))
    return len(data["clips"])


def main(argv):
    try:
        index = load_index()
        data = build(index)
        text = render(data)
        if argv[1:2] == ["--check"]:
            with open(OUT, encoding="utf-8") as f:
                if f.read() != text:
                    print("docs/library_page/clips.json is not up to date: run python3 tools/site/build_library.py")
                    return 1
            print("docs/library_page/clips.json is up to date (%d clips)." % len(data["clips"]))
            return 0
        if argv[1:2] == ["--site"] and len(argv) == 3:
            with open(OUT, encoding="utf-8") as f:
                if f.read() != text:
                    raise BuildError("docs/library_page/clips.json is not up to date")
            print("Copied %d BVH files for the library page." % copy_site(data, argv[2], index))
            return 0
        if len(argv) > 1:
            print(__doc__)
            return 2
        os.makedirs(os.path.dirname(OUT), exist_ok=True)
        with open(OUT, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        print("Wrote docs/library_page/clips.json (%d clips)." % len(data["clips"]))
        return 0
    except BuildError as e:
        print("build_library: " + str(e), file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
