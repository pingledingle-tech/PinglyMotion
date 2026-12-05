# SPDX-License-Identifier: Apache-2.0
# WP-31 part 1: measured test of video to animation (see README.md in this folder).
# Opens each solved BVH in PinglyMotion and measures it the same way, from the program's own joint positions.
import sys, os, json, glob, base64, numpy as np
sys.path.insert(0, os.path.dirname(__file__))
from pm import PM
from analyze import PAIRS, measure
WORK = os.environ.get("VIDEO_TEST_DIR", "/tmp/video_test")
EXTRA = {17: "mHandPinky1Left", 18: "mHandPinky1Right", 19: "mHandIndex1Left", 20: "mHandIndex1Right"}
names = [n for n, _ in PAIRS] + list(EXTRA.values())
pm = PM(WORK + "/bvh"); rows = []
for b in sorted(glob.glob(WORK + "/bvh/est_*.bvh")):
    base = os.path.basename(b)[4:-4]; view = base.rsplit("_", 1)[1]; clip = base[:-len(view) - 1]
    truth = json.load(open(WORK + "/truth_%s.json" % clip)); n = truth["frames"]
    st = pm.cmd(command="open_file", path=os.path.basename(b))
    if not st.get("ok"): print(base, st); continue
    jp = pm.cmd(command="joint_positions", joints=names, **{"from": 2, "to": n + 1})["positions"]
    w = np.full((n, 33, 3), np.nan)
    for nm, i in PAIRS: w[:, i] = np.array(jp[nm]) / 39.37
    for i, nm in EXTRA.items(): w[:, i] = np.array(jp[nm]) / 39.37
    mp = np.load(WORK + "/mp/%s_%s_heavy.npz" % (clip, view)); ok = ~np.isnan(mp["world"][:, 0, 0])
    r = measure(truth, w, float(np.mean(ok) * 100), ok); r.update(clip=clip, view=view); rows.append(r)
    print(base, {k: round(v, 1) for k, v in r.items() if isinstance(v, float)}, flush=True)
    if clip == "cmu_05_11_dance" and view == "front":
        pm.cmd(command="set_camera", view="front", height=5, distance=150)
        for f in (40, 70, 100):
            s = pm.cmd(command="screenshot", width=640, markers=False); pm.cmd(command="set_frame", frame=f)
            s = pm.cmd(command="screenshot", width=640, markers=False)
            open(WORK + "/est_dance_%d.png" % f, "wb").write(base64.b64decode(s["png_base64"]))
json.dump(rows, open(WORK + "/verify.json", "w"), indent=1)
pm.close()
