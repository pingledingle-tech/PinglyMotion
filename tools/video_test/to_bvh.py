# SPDX-License-Identifier: Apache-2.0
# WP-31 part 1: measured test of video to animation (see README.md in this folder).
import os
# Turns MediaPipe's 33 points into Second Life joint rotations and writes a BVH on the clip's own SL skeleton.
import sys, json, re, numpy as np
from scipy.spatial.transform import Rotation as Rot
sys.path.insert(0, __import__("os").path.dirname(__file__))
from analyze import PAIRS, fill, smooth, umeyama
WORK = os.environ.get("VIDEO_TEST_DIR", "/tmp/video_test")

def nrm(v): return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)
def perp(v, a): a = nrm(a); return v - np.sum(v * a, -1, keepdims=True) * a
def basis(d, ref):                       # columns: d, ref (made at right angles), d x ref
    d = nrm(d); r = nrm(perp(ref, d)); return np.stack([d, r, np.cross(d, r)], -1)
def swing_twist(rest_d, rest_r, d, r):   # global rotation taking (rest_d, rest_r) to (d, r)
    return basis(d, r) @ basis(np.broadcast_to(rest_d, d.shape), np.broadcast_to(rest_r, d.shape)).swapaxes(-1, -2)

def header(bvh):
    text = open(bvh).read(); head = text[:text.index("MOTION")]
    joints = []; stack = []
    for line in head.splitlines():
        t = line.split()
        if not t: continue
        if t[0] in ("ROOT", "JOINT"): joints.append({"name": t[1], "parent": stack[-1] if stack else None}); cur = len(joints) - 1
        elif t[0] == "End": owner = stack[-1]; cur = None
        elif t[0] == "{": stack.append(cur)
        elif t[0] == "}": stack.pop()
        elif t[0] == "OFFSET" and cur is not None: joints[cur]["offset"] = np.array(list(map(float, t[1:4])))
        elif t[0] == "OFFSET": joints[owner]["end"] = np.array(list(map(float, t[1:4])))
        elif t[0] == "CHANNELS": joints[cur]["channels"] = t[2:]
    first = text[text.index("MOTION"):].splitlines()
    return head, joints, first

def solve(world_mp, truth, clip_bvh, out_bvh, ok):
    n = truth["frames"]; P = truth["positions"]
    T = np.array([P[nm] for nm, _ in PAIRS]).transpose(1, 0, 2) / 39.37; Tc = T - (T[:, 6] + T[:, 7])[:, None] / 2
    W = world_mp[:n]; Wc = W - (W[:, 23] + W[:, 24])[:, None] / 2
    sc, r, _ = umeyama(Wc[ok[:n]][:, [i for _, i in PAIRS]].reshape(-1, 3), Tc[ok[:n]].reshape(-1, 3))
    X = sc * Wc @ r.T                        # all 33 points in the program's axes: x figure-left, y up, z forward
    head, joints, motion = header(clip_bvh); J = {j["name"]: i for i, j in enumerate(joints)}
    def child_dir(name): j = joints[J[name]]; kids = [k for k in joints if k["parent"] == J[name]]; return nrm(kids[0]["offset"] if kids else j["end"])
    G = {}; I = np.broadcast_to(np.eye(3), (n, 3, 3))
    lat = X[:, 23] - X[:, 24]; sh = (X[:, 11] + X[:, 12]) / 2; up = sh
    G["hip"] = swing_twist(np.array([0, 1., 0]), np.array([1., 0, 0]), up, lat)
    G["abdomen"] = G["hip"]
    G["chest"] = swing_twist(np.array([0, 1., 0]), np.array([1., 0, 0]), up, X[:, 11] - X[:, 12])
    G["neck"] = G["chest"]
    ears = (X[:, 7] + X[:, 8]) / 2
    G["head"] = swing_twist(np.array([1., 0, 0]), np.array([0, 0, 1.]), X[:, 7] - X[:, 8], X[:, 0] - ears)
    fwd_body = np.cross(lat, up)             # x left, y up -> forward
    for s, (S, E, Wr, Ix, Pk, H, K, A, Hl, Ft) in {"l": (11, 13, 15, 19, 17, 23, 25, 27, 29, 31), "r": (12, 14, 16, 20, 18, 24, 26, 28, 30, 32)}.items():
        G[s + "Collar"] = G["chest"]
        up_d = X[:, E] - X[:, S]; fo_d = X[:, Wr] - X[:, E]; palm = X[:, Ix] - X[:, Pk]
        bend = perp(fo_d, up_d)
        G[s + "Shldr"] = swing_twist(child_dir(s + "Shldr"), np.array([0, 0, 1.]), up_d, 3 * bend + perp(palm, up_d))
        G[s + "ForeArm"] = swing_twist(child_dir(s + "ForeArm"), np.array([0, 0, 1.]), fo_d, palm)
        G[s + "Hand"] = swing_twist(child_dir(s + "Hand"), np.array([0, 0, 1.]), (X[:, Ix] + X[:, Pk]) / 2 - X[:, Wr], palm)
        th = X[:, K] - X[:, H]; shn = X[:, A] - X[:, K]; foot = X[:, Ft] - X[:, Hl]
        G[s + "Thigh"] = swing_twist(child_dir(s + "Thigh"), np.array([0, 0, -1.]), th, 3 * perp(shn, th) - perp(foot, th))
        G[s + "Shin"] = swing_twist(child_dir(s + "Shin"), np.array([0, 0, 1.]), shn, foot)
        G[s + "Foot"] = swing_twist(child_dir(s + "Foot"), np.array([1., 0, 0]), X[:, Ft] - X[:, A], lat)
    rows = []
    root0 = [float(v) for v in motion[3].split()[:3]] if len(motion) > 3 else [0, 40, 0]
    for f in range(n):
        vals = []
        for j in joints:
            g = G.get(j["name"], I)[f]; pg = G.get(joints[j["parent"]]["name"], I)[f] if j["parent"] is not None else np.eye(3)
            loc = pg.T @ g
            order = "".join(c[0] for c in j["channels"] if c.endswith("rotation"))
            eul = Rot.from_matrix(loc).as_euler(order.upper(), degrees=True)
            if "Xposition" in j["channels"]: vals += root0
            vals += list(eul)
        rows.append(" ".join("%.4f" % v for v in vals))
    zero = " ".join(["0"] * len(rows[0].split()))
    zero = " ".join(["%.4f" % v for v in root0] + ["0"] * (len(rows[0].split()) - 3))
    open(out_bvh, "w").write(head + "MOTION\nFrames: %d\nFrame Time: 0.033333\n" % (n + 1) + zero + "\n" + "\n".join(rows) + "\n")

if __name__ == "__main__":
    import glob, os
    os.makedirs(WORK + "/bvh", exist_ok=True)
    for tf in sorted(glob.glob(WORK + "/truth_*.json")):
        clip = os.path.basename(tf)[6:-5]; truth = json.load(open(tf))
        for view in ("front", "side45"):
            f = WORK + "/mp/%s_%s_heavy.npz" % (clip, view)
            if not os.path.exists(f): continue
            d = np.load(f); ok = ~np.isnan(d["world"][:, 0, 0])
            solve(smooth(fill(d["world"])), truth, WORK + "/clips/%s.bvh" % clip, WORK + "/bvh/est_%s_%s.bvh" % (clip, view), ok)
            print("wrote", clip, view)
