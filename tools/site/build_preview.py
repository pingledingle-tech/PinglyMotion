#!/usr/bin/env python3
"""Builds the small moving figures of the front page (docs/preview/clips.json).

The front page shows a few public clips of the reference library as moving stick figures, so a visitor sees what
the program does before downloading it. This script reads those clips' BVH files from library/, works out where
every joint is in every frame, and writes the positions (tenths of a BVH unit, the hip kept in the middle) to
docs/preview/clips.json. docs/preview/preview.js draws them on the page; nothing is fetched from anywhere else.

Only Mesh2Motion clips (CC0 1.0) are allowed: the script refuses any other source, so private or training clips
can never reach the website through it. The clip list is CLIPS below; the names, licence and credit come from
library/index.json.

Usage: python3 tools/site/build_preview.py          write docs/preview/clips.json
       python3 tools/site/build_preview.py --check  exit 1 when the file is not up to date
"""

import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
LIBRARY = os.path.join(ROOT, "library")
OUT = os.path.join(ROOT, "docs", "preview", "clips.json")

# the clips on the front page, in order (ids from library/index.json)
CLIPS = ["m2m-greeting", "m2m-dance-charleston", "m2m-jumping-jacks", "m2m-walk-happy"]
ALLOWED_SOURCES = {"mesh2motion"}


def parse_bvh(text):
    joints, stack, nch = [], [], 0
    lines = text.splitlines()
    i = 0
    for i, line in enumerate(lines):
        p = line.split()
        if not p:
            continue
        w = p[0]
        if w in ("ROOT", "JOINT", "End"):
            joints.append({"name": p[1] if w != "End" else None, "parent": stack[-1] if stack else -1,
                           "off": [0.0, 0.0, 0.0], "ch": [], "ci": 0})
        elif w == "{":
            stack.append(len(joints) - 1)
        elif w == "}":
            stack.pop()
        elif w == "OFFSET":
            joints[-1]["off"] = [float(v) for v in p[1:4]]
        elif w == "CHANNELS":
            n = int(p[1])
            joints[-1]["ch"], joints[-1]["ci"] = p[2:2 + n], nch
            nch += n
        elif w == "MOTION":
            break
    frames, ft, rows = 0, 1.0 / 30, []
    for line in lines[i + 1:]:
        s = line.strip()
        if not s:
            continue
        if s.lower().startswith("frames:"):
            frames = int(s.split(":")[1])
        elif s.lower().startswith("frame time:"):
            ft = float(s.split(":")[1])
        else:
            v = [float(x) for x in s.split()]
            if len(v) >= nch:
                rows.append(v)
    if not joints or not rows:
        raise ValueError("not a BVH file")
    return joints, rows[:frames or len(rows)], ft


def mul(a, b):
    return [sum(a[r * 3 + k] * b[k * 3 + c] for k in range(3)) for r in range(3) for c in range(3)]


def rot(axis, deg):
    a = math.radians(deg)
    c, s = math.cos(a), math.sin(a)
    if axis == "X":
        return [1, 0, 0, 0, c, -s, 0, s, c]
    if axis == "Y":
        return [c, 0, s, 0, 1, 0, -s, 0, c]
    return [c, -s, 0, s, c, 0, 0, 0, 1]


def apply(m, v):
    return [m[0] * v[0] + m[1] * v[1] + m[2] * v[2], m[3] * v[0] + m[4] * v[1] + m[5] * v[2],
            m[6] * v[0] + m[7] * v[1] + m[8] * v[2]]


def pose(joints, row):
    rots, pos = [], []
    for j in joints:
        m, off = [1, 0, 0, 0, 1, 0, 0, 0, 1], list(j["off"])
        for c, name in enumerate(j["ch"]):
            v = row[j["ci"] + c]
            if name.endswith("position"):
                off["XYZ".index(name[0])] += v
            else:
                m = mul(m, rot(name[0], v))
        if j["parent"] < 0:
            rots.append(m)
            pos.append(off)
        else:
            pr, pp = rots[j["parent"]], pos[j["parent"]]
            o = apply(pr, off)
            rots.append(mul(pr, m))
            pos.append([pp[0] + o[0], pp[1] + o[1], pp[2] + o[2]])
    return pos


def first_move_frame(rows):
    """Frame 0 of a Second Life BVH is the reference pose, not part of the move; skip it and any copy of it."""
    first = 1 if len(rows) > 1 else 0
    while first < len(rows) - 1 and rows[first][:3] == rows[0][:3] and rows[first] == rows[0]:
        first += 1
    return first


def clip_data(entry):
    if entry["source"] not in ALLOWED_SOURCES:
        raise SystemExit("%s: source %r may not go on the website" % (entry["id"], entry["source"]))
    with open(os.path.join(LIBRARY, entry["file"]), encoding="utf-8") as f:
        joints, rows, ft = parse_bvh(f.read())
    # end sites have no bone of their own worth drawing on a small figure: keep only named joints
    keep = [i for i, j in enumerate(joints) if j["name"]]
    index = dict((old, new) for new, old in enumerate(keep))
    parents = []
    for i in keep:
        p = joints[i]["parent"]
        parents.append(index.get(p, -1))
    frames = []
    for row in rows[first_move_frame(rows):]:
        p = pose(joints, row)
        rx, rz = p[0][0], p[0][2]
        frames.append([v for i in keep for v in (round((p[i][0] - rx) * 10), round(p[i][1] * 10),
                                                     round((p[i][2] - rz) * 10))])
    # the floor is the lowest point of the whole clip, so a jump leaves the floor
    floor = min(f[k] for f in frames for k in range(1, len(f), 3))
    for f in frames:
        for k in range(1, len(f), 3):
            f[k] -= floor
    return {"id": entry["id"], "name": entry["name"], "licence": entry["licence"], "credit": entry["credit"],
            "fps": round(1.0 / ft), "parents": parents,
            "head": next((n for n, i in enumerate(keep) if joints[i]["name"].lower() == "head"), -1), "frames": frames}


def build():
    with open(os.path.join(LIBRARY, "index.json"), encoding="utf-8") as f:
        index = dict((c["id"], c) for c in json.load(f)["clips"])
    data = {"about": "Built by tools/site/build_preview.py from public clips of library/; do not edit by hand.",
            "units": "tenths of a BVH unit, Y up, hip kept at x=0 z=0, floor at y=0",
            "clips": [clip_data(index[c]) for c in CLIPS]}
    return json.dumps(data, separators=(",", ":"), ensure_ascii=False) + "\n"


def main(argv):
    out = build()
    old = None
    if os.path.exists(OUT):
        with open(OUT, encoding="utf-8") as f:
            old = f.read()
    if "--check" in argv:
        if old != out:
            print("docs/preview/clips.json is not up to date (run python3 tools/site/build_preview.py)")
            return 1
        return 0
    if old != out:
        os.makedirs(os.path.dirname(OUT), exist_ok=True)
        with open(OUT, "w", encoding="utf-8") as f:
            f.write(out)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
