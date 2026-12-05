#!/usr/bin/env python3
"""Builds the stand-in motions of the figure on the Script Lab web page (docs/scriptlab/figureclips.js).

When a script on the Script Lab web page starts an animation (llStartAnimation), the page's figure plays a stand-in
motion for it (docs/scriptlab/figure.js, WP-28). The real animation lives in the object in Second Life, so the page
picks a public clip whose name fits: "dance1" plays a dance, "sit" a sitting pose. This script turns those clips'
BVH files from library/ into joint positions per frame, the same way as the front page figures
(tools/site/build_preview.py), and writes them as a small JavaScript module, so the page needs no extra request.

Only Mesh2Motion clips (CC0 1.0) are allowed: clip_data refuses any other source, so private or training clips can
never reach the website through it. The clip list is CLIPS below: each clip with the animation names it answers.

Usage: python3 tools/site/build_scriptlab_figure.py          write docs/scriptlab/figureclips.js
       python3 tools/site/build_scriptlab_figure.py --check  exit 1 when the file is not up to date
"""

import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build_preview  # noqa: E402  (same folder: the BVH reader and the Mesh2Motion-only rule)

ROOT = os.path.join(HERE, "..", "..")
OUT = os.path.join(ROOT, "docs", "scriptlab", "figureclips.js")

# (clip id in library/index.json, the animation names a script uses for it). The first clip is the figure's rest:
# it plays while no animation plays. Names are lower case; figure.js matches whole names first, then single words.
CLIPS = [
    ("m2m-idle-a", ["stand", "stand_1", "stand_2", "stand_3", "stand_4", "idle", "standing"]),
    ("m2m-greeting", ["wave", "hello", "greeting", "hi"]),
    ("m2m-dance-simple", ["dance", "dance1", "dance4", "dance7", "dancing"]),
    ("m2m-dance-charleston", ["dance2", "dance5", "dance8", "charleston"]),
    ("m2m-dance-arm-pump", ["dance3", "dance6", "club", "party"]),
    ("m2m-walk", ["walk", "walking", "female_walk", "walk_adj"]),
    ("m2m-sitting-idle", ["sit", "sit_female", "sit_generic", "sitting", "chair", "seat"]),
    ("m2m-sit-ground-idle", ["sit_ground", "sit_ground_constrained", "ground", "floor"]),
    ("m2m-kneel", ["kneel", "kneeling"]),
    ("m2m-clapping", ["clap", "applaud", "clapping"]),
    ("m2m-head-nod", ["yes", "yes_head", "nod", "yes_happy"]),
    ("m2m-crawl", ["crawl", "crawling"]),
    ("m2m-sleeping", ["sleep", "sleeping", "lay", "lie"]),
    ("m2m-pray", ["pray", "praying"]),
]


def build():
    with open(os.path.join(build_preview.LIBRARY, "index.json"), encoding="utf-8") as f:
        index = dict((c["id"], c) for c in json.load(f)["clips"])
    seen = set()
    clips = []
    for clip_id, names in CLIPS:
        for n in names:
            if n in seen or n != n.lower():
                raise SystemExit("%s: animation name %r is used twice or not lower case" % (clip_id, n))
            seen.add(n)
        data = build_preview.clip_data(index[clip_id])
        data["answers"] = names
        clips.append(data)
    data = {"about": "Built by tools/site/build_scriptlab_figure.py from public clips of library/; do not edit by hand.",
            "units": "tenths of a BVH unit, Y up, hip kept at x=0 z=0, floor at y=0",
            "clips": clips}
    return ("// Stand-in motions for the Script Lab figure (WP-28). Built by tools/site/build_scriptlab_figure.py from "
            "public Mesh2Motion clips (CC0 1.0); do not edit by hand.\nexport default "
            + json.dumps(data, separators=(",", ":"), ensure_ascii=False) + ";\n")


def main(argv):
    out = build()
    old = None
    if os.path.exists(OUT):
        with open(OUT, encoding="utf-8") as f:
            old = f.read()
    if "--check" in argv:
        if old != out:
            print("docs/scriptlab/figureclips.js is not up to date (run python3 tools/site/build_scriptlab_figure.py)")
            return 1
        return 0
    if old != out:
        with open(OUT, "w", encoding="utf-8") as f:
            f.write(out)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
