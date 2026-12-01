#!/usr/bin/env python3
"""Write the clickable mockup's library list (docs/mockup/library.js) from library/index.json, so the
mockup shows the same clips as the program's Library panel.

Each clip becomes one row: id, name, description, tags, source, frames, seconds, file name.

Run: python3 tools/site/mockup_library.py          (writes the file)
     python3 tools/site/mockup_library.py --check  (exit code 1 when the file is out of date)"""

import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
INDEX = os.path.join(ROOT, "library", "index.json")
OUT = os.path.join(ROOT, "docs", "mockup", "library.js")

HEAD = """// The clips of the program's Library (library/index.json), for the clickable mockup (docs/mockup/index.html).
// Written by tools/site/mockup_library.py; do not edit by hand, run that script after the library changes.
// Each row: id, name, description, tags, source, frames, seconds, file. All are 30 frames a second,
// 19 joints, on the Second Life skeleton (sl-classic).
"""


def rows(index):
    out = []
    for c in index["clips"]:
        out.append([c["id"], c["name"], c["description"], list(c["tags"]), c["source"],
                    int(c["frames"]), float(c["duration_s"]), os.path.basename(c["file"])])
    return out


def render(index):
    lines = ["  " + json.dumps(r, ensure_ascii=False) for r in rows(index)]
    return HEAD + "const LIB = [\n" + ",\n".join(lines) + "\n];\n"


def main(argv):
    with open(INDEX, encoding="utf-8") as f:
        text = render(json.load(f))
    if "--check" in argv:
        try:
            with open(OUT, encoding="utf-8") as f:
                same = f.read() == text
        except OSError:
            same = False
        if not same:
            print("docs/mockup/library.js is out of date: run python3 tools/site/mockup_library.py")
            return 1
        return 0
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
