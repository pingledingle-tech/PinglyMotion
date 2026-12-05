# SPDX-License-Identifier: Apache-2.0
# WP-31 part 1: measured test of video to animation (see README.md in this folder).
# Compares MediaPipe's points with the answer key (PinglyMotion's own joint positions of the rendered clip).
import json, glob, os, sys, numpy as np
WORK = os.environ.get("VIDEO_TEST_DIR", "/tmp/video_test")
FPS = 30.0
PAIRS = [("lShldr",11),("rShldr",12),("lForeArm",13),("rForeArm",14),("lHand",15),("rHand",16),
         ("lThigh",23),("rThigh",24),("lShin",25),("rShin",26),("lFoot",27),("rFoot",28)]
BONES = [(0,2),(2,4),(1,3),(3,5),(6,8),(8,10),(7,9),(9,11)]          # indexes into PAIRS: upper arm, forearm, thigh, shin
ARMS = [dict(elbow=2, wrist=4, t_index="mHandIndex1Left", t_pinky="mHandPinky1Left", m_index=19, m_pinky=17),
        dict(elbow=3, wrist=5, t_index="mHandIndex1Right", t_pinky="mHandPinky1Right", m_index=20, m_pinky=18)]

def fill(a):                       # fill missing frames by straight lines
    a = a.copy(); n = len(a); ok = ~np.isnan(a.reshape(n, -1)[:, 0])
    if ok.sum() == 0: return a
    idx = np.arange(n)
    for j in range(a.shape[1]):
        for k in range(3): a[:, j, k] = np.interp(idx, idx[ok], a[ok, j, k])
    return a

def one_euro(x, min_cut=1.0, beta=1.0, d_cut=2.0, axes=(2,)):   # XR Animator's landmark filter (js/one_euro_filter.js, mocap_lib_module.js)
    def alpha(c): te = 1 / FPS; tau = 1 / (2 * np.pi * c); return 1 / (1 + tau / te)
    y = x.copy()
    for j in range(x.shape[1]):
        v = np.zeros(3); v[list(axes)] = 1
        prev = None; s = None; dxs = np.zeros(3)
        for t in range(len(x)):
            val = x[t, j] * v
            if prev is None: dx = np.zeros(3); s = val
            else:
                dx = (val - prev) * FPS
                dxs = alpha(d_cut) * dx + (1 - alpha(d_cut)) * dxs
                a = alpha(min_cut + beta * np.linalg.norm(dxs)); s = a * val + (1 - a) * s
            prev = val
            y[t, j][v > 0] = s[v > 0]
    return y

def smooth(x, passes=2):           # zero-phase binomial smoothing, first and last frame kept (as src/motioncleanup)
    y = x.copy()
    for _ in range(passes):
        z = y.copy(); z[1:-1] = 0.25 * y[:-2] + 0.5 * y[1:-1] + 0.25 * y[2:]; y = z
    return y

def umeyama(src, dst):             # scale + rotation that best maps src onto dst (both centred)
    h = src.T @ dst; u, s, vt = np.linalg.svd(h); d = np.sign(np.linalg.det(vt.T @ u.T))
    D = np.diag([1, 1, d]); r = vt.T @ D @ u.T; sc = np.trace(np.diag(s) @ D) / np.sum(src ** 2)
    return sc, r, d

def angle(a, b):
    a = a / np.linalg.norm(a, axis=-1, keepdims=True); b = b / np.linalg.norm(b, axis=-1, keepdims=True)
    return np.degrees(np.arccos(np.clip(np.sum(a * b, -1), -1, 1)))

def perp(v, axis):
    axis = axis / np.linalg.norm(axis, axis=-1, keepdims=True); return v - np.sum(v * axis, -1, keepdims=True) * axis

def measure(truth, world, fresh, ok):
    P = truth["positions"]; n = truth["frames"]
    T = np.array([P[name] for name, _ in PAIRS]).transpose(1, 0, 2) / 39.37            # frames x 12 x 3, metres
    Tc = T - (T[:, 6] + T[:, 7])[:, None] / 2
    E = world[:n, [i for _, i in PAIRS]]; Ec = E - (E[:, 6] + E[:, 7])[:, None] / 2
    ok = ok[:n]
    sc, r, det = umeyama(Ec[ok].reshape(-1, 3), Tc[ok].reshape(-1, 3))
    A = sc * Ec @ r.T                                                                   # one alignment for the whole clip
    res = {"found": fresh, "mpjpe_cm": float(np.mean(np.linalg.norm(A[ok] - Tc[ok], axis=-1)) * 100)}
    res["bone_deg"] = float(np.mean([angle(A[ok, b] - A[ok, a], Tc[ok, b] - Tc[ok, a]) for a, b in BONES]))
    res["bone_deg_p90"] = float(np.percentile(np.concatenate([angle(A[ok, b] - A[ok, a], Tc[ok, b] - Tc[ok, a]) for a, b in BONES]), 90))
    tw = []
    for arm in ARMS:
        ta = Tc[:, arm["wrist"]] - Tc[:, arm["elbow"]]; tp = (np.array(P[arm["t_index"]]) - np.array(P[arm["t_pinky"]])) / 39.37
        ea = A[:, arm["wrist"]] - A[:, arm["elbow"]]; ep = sc * (world[:n, arm["m_index"]] - world[:n, arm["m_pinky"]]) @ r.T
        tw.append(angle(perp(tp, ta), perp(ep, ea))[ok])
    tw = np.concatenate(tw); res["twist_deg"] = float(np.median(tw)); res["twist_over45"] = float(np.mean(tw > 45) * 100)
    ok3 = ok[2:] & ok[1:-1] & ok[:-2]
    acc = lambda X: float(np.mean(np.linalg.norm((X[2:] - 2 * X[1:-1] + X[:-2])[ok3], axis=-1)) * FPS * FPS)
    res["jitter"] = acc(A); res["jitter_truth"] = acc(Tc)
    # feet with a perfect body path (best case): planted by the answer key = ankle low and slow for 3+ frames
    slide = []; slide_t = []
    hipc = (T[:, 6] + T[:, 7]) / 2
    for k in (10, 11):
        y = T[:, k, 1]; sp = np.r_[0, np.linalg.norm(np.diff(T[:, k, [0, 2]], axis=0), axis=1) * FPS]
        c = (y < y.min() + 0.05) & (sp < 0.2)
        run = np.zeros(n, bool); i = 0
        while i < n:
            j = i
            while j < n and c[j]: j += 1
            if j - i >= 3: run[i:j] = True
            i = max(j, i + 1)
        ef = hipc + A[:, k]
        v = np.r_[0, np.linalg.norm(np.diff(ef[:, [0, 2]], axis=0), axis=1) * FPS]
        vt = np.r_[0, np.linalg.norm(np.diff(T[:, k, [0, 2]], axis=0), axis=1) * FPS]
        m = run & ok & np.r_[False, ok[:-1]]
        slide += list(v[m]); slide_t += list(vt[m])
    res["foot_slide_cms"] = float(np.mean(slide) * 100) if slide else None
    res["foot_slide_truth_cms"] = float(np.mean(slide_t) * 100) if slide_t else None
    res["mirror"] = int(det < 0)
    return res

def pipelines(d):
    ok = ~np.isnan(d["world"][:, 0, 0]); w = fill(d["world"]); fresh = float(np.mean(ok) * 100)
    return w, fresh, ok

if __name__ == "__main__":
    rows = []
    for tf in sorted(glob.glob(WORK + "/truth_*.json")):
        clip = os.path.basename(tf)[6:-5]; truth = json.load(open(tf))
        for view in ("front", "side45"):
            got = {}
            for model in ("lite", "full", "heavy"):
                f = WORK + "/mp/%s_%s_%s.npz" % (clip, view, model)
                if not os.path.exists(f): continue
                d = np.load(f); w, fresh, ok = pipelines(d); got[model] = (w, fresh, float(d["fps"]), ok)
            if len(got) < 3: continue
            variants = {
                "MediaPipe lite, raw": got["lite"], "MediaPipe full, raw": got["full"], "MediaPipe heavy, raw": got["heavy"],
                "XR Animator setup (full + its z filter)": (one_euro(got["full"][0]),) + got["full"][1:],
                "XR Animator setup + 1-euro on all axes": (one_euro(got["full"][0], axes=(0, 1, 2)),) + got["full"][1:],
                "Helper: heavy + zero-phase smoothing": (smooth(got["heavy"][0]),) + got["heavy"][1:],
            }
            for name, (w, fresh, fps, ok) in variants.items():
                r = measure(truth, w, fresh, ok); r.update(clip=clip, view=view, variant=name, cpu_fps=fps); rows.append(r)
    json.dump(rows, open(WORK + "/results.json", "w"), indent=1)
    import collections
    agg = collections.OrderedDict()
    for r in rows: agg.setdefault(r["variant"], []).append(r)
    keys = ["found","mpjpe_cm","bone_deg","bone_deg_p90","twist_deg","twist_over45","jitter","jitter_truth","foot_slide_cms","foot_slide_truth_cms","cpu_fps","mirror"]
    print("variant | " + " | ".join(keys))
    for v, rs in agg.items():
        print(v + " | " + " | ".join("%.1f" % np.mean([x[k] for x in rs if x[k] is not None]) for k in keys))
