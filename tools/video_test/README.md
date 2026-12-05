# Video to animation: the measured test (WP-31 part 1)

These scripts measured whether a small helper on MediaPipe Pose Landmarker would give better Second Life animations from video than the free route users have today (XR Animator, `docs/VIDEO_GUIDE.md`). The answer and the numbers are in [`docs/research/VIDEO_TO_MOTION.md`](../../docs/research/VIDEO_TO_MOTION.md), section 12. Nothing here is part of the program or the build.

Licence of the scripts in this folder: Apache 2.0 (each file says so), so they can be reused in a separate helper program without touching PinglyMotion's GPL. They only talk to PinglyMotion over its control API, as any outside program does.

## No user video

The test videos are made here: PinglyMotion's own figure plays five CMU clips from `tests/motions/cmu/` (free for any use, credit in `CREDITS.md`) and the program's `screenshot` command takes every frame. The program's `joint_positions` command gives the answer key for the same frames. No video of a person is used, and nothing is uploaded anywhere: MediaPipe runs on the local CPU.

## Run it again (Linux, about 40 minutes)

```
# 1. build the program (docs/DEV.md) so that /tmp/build/src/PinglyMotion exists
pip install mediapipe opencv-python-headless numpy scipy
sudo apt-get install -y libgles2 libegl1 xvfb xdotool ffmpeg
export VIDEO_TEST_DIR=/tmp/video_test
mkdir -p $VIDEO_TEST_DIR/models
for m in lite full heavy; do curl -sSL -o $VIDEO_TEST_DIR/models/pose_$m.task https://storage.googleapis.com/mediapipe-models/pose_landmarker/pose_landmarker_$m/float16/latest/pose_landmarker_$m.task; done
xvfb-run -a -s "-screen 0 1600x1000x24" python3 -I tools/video_test/render.py    # 10 test videos + answer key
python3 -I tools/video_test/run_mp.py                                            # MediaPipe lite, full and heavy on each video
python3 -I tools/video_test/analyze.py                                           # the table of section 12
python3 -I tools/video_test/to_bvh.py                                            # points to Second Life joint rotations (BVH)
xvfb-run -a -s "-screen 0 1600x1000x24" python3 -I tools/video_test/verify.py    # the BVH files measured inside PinglyMotion
```

`render.py` turns off the rotation rings and joint dots by clicking the 3D view's eye menu at fixed places for a 1600x980 window; a change to that toolbar moves them.

## What each script does

| Script | What it does |
|---|---|
| `pm.py` | Starts PinglyMotion with remote control in a scratch home and sends control commands |
| `render.py` | Plays each clip from two cameras (front, and 50 degrees to the side), saves every frame and makes an MP4 (H.264, 30 fps); saves the program's joint positions as the answer key |
| `run_mp.py` | Runs MediaPipe Pose Landmarker (lite, full, heavy) in video mode on each MP4 and keeps its 33 world points per frame |
| `analyze.py` | One alignment per clip (scale and turn, since the camera stands still), then: joint error in cm, arm and leg direction error in degrees, forearm twist error, shake (acceleration) and foot sliding with a perfect body path; for raw MediaPipe, the XR Animator filter settings and offline smoothing |
| `to_bvh.py` | Turns the points into rotations of the classic Second Life joints (swing to each bone, twist from the elbow and knee bend, the palm and the foot) and writes a BVH on the clip's own skeleton |
| `verify.py` | Opens each BVH in PinglyMotion and measures it again from the program's own joint positions |
