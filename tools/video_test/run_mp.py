# SPDX-License-Identifier: Apache-2.0
# WP-31 part 1: measured test of video to animation (see README.md in this folder).
# Runs MediaPipe Pose Landmarker (Apache 2.0) on each test video, locally, and saves the 33 points per frame.
import sys, os, time, glob, numpy as np, cv2, mediapipe as mp
from mediapipe.tasks import python as mpt
from mediapipe.tasks.python import vision
WORK = os.environ.get("VIDEO_TEST_DIR", "/tmp/video_test")
out = WORK + "/mp"; os.makedirs(out, exist_ok=True)
for video in sorted(glob.glob(sys.argv[1] if len(sys.argv) > 1 else WORK + "/video_*.mp4")):
    name = os.path.basename(video)[6:-4]
    for model in ("lite", "full", "heavy"):
        dst = "%s/%s_%s.npz" % (out, name, model)
        if os.path.exists(dst): continue
        opts = vision.PoseLandmarkerOptions(base_options=mpt.BaseOptions(model_asset_path=WORK + "/models/pose_%s.task" % model),
                                            running_mode=vision.RunningMode.VIDEO, num_poses=1)
        lm = vision.PoseLandmarker.create_from_options(opts)
        cap = cv2.VideoCapture(video); world = []; img = []; vis = []; i = 0; t0 = time.time()
        while True:
            ok, frame = cap.read()
            if not ok: break
            r = lm.detect_for_video(mp.Image(image_format=mp.ImageFormat.SRGB, data=cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)), int(i * 1000 / 30))
            if r.pose_world_landmarks:
                world.append([[p.x, p.y, p.z] for p in r.pose_world_landmarks[0]])
                img.append([[p.x, p.y, p.z] for p in r.pose_landmarks[0]])
                vis.append([p.visibility for p in r.pose_landmarks[0]])
            else:
                world.append(np.full((33, 3), np.nan)); img.append(np.full((33, 3), np.nan)); vis.append(np.zeros(33))
            i += 1
        dt = time.time() - t0; lm.close()
        np.savez(dst, world=np.array(world, float), img=np.array(img, float), vis=np.array(vis, float), fps=i / dt)
        print(name, model, "frames", i, "found", int(np.sum(~np.isnan(np.array(world, float)[:, 0, 0]))), "fps %.1f" % (i / dt), flush=True)
