# SPDX-License-Identifier: Apache-2.0
# WP-31 part 1: measured test of video to animation (see README.md in this folder).
import os
# Renders the test clips with PinglyMotion's own figure and saves the program's joint positions as the answer key.
import sys, base64, json, subprocess, time, os, shutil
sys.path.insert(0, os.path.dirname(__file__)); from pm import PM
WORK = os.environ.get("VIDEO_TEST_DIR", "/tmp/video_test")
CLIPS = ["cmu_16_17_walk_turn_left", "cmu_05_11_dance", "cmu_13_26_wave", "cmu_13_01_sit_down", "cmu_13_39_jump"]
VIEWS = {"front": dict(angle=0, height=5), "side45": dict(angle=50, height=10)}
JOINTS = ["hip","lThigh","rThigh","lShin","rShin","lFoot","rFoot","mToeLeft","mToeRight","lShldr","rShldr","lForeArm","rForeArm","lHand","rHand",
          "mHandIndex1Left","mHandIndex1Right","mHandPinky1Left","mHandPinky1Right","mHandThumb1Left","mHandThumb1Right","head","neck","chest","abdomen"]
os.makedirs(WORK + "/clips", exist_ok=True)
SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tests", "motions", "cmu")
for c in CLIPS: shutil.copy(os.path.join(SRC, c + ".bvh"), WORK + "/clips/")
pm = PM(WORK + "/clips")
w = subprocess.run(["xdotool","search","--onlyvisible","--name","PinglyMotion"],capture_output=True,text=True).stdout.split()[0]
subprocess.run(["xdotool","windowsize",w,"1600","980"]); time.sleep(1)
subprocess.run(["xdotool","mousemove","380","369","click","1"]); time.sleep(0.7)
subprocess.run(["xdotool","mousemove","428","421","click","1"]); time.sleep(0.7)   # rotation rings off
a = pm.cmd(command="state")
if a.get("busy"): subprocess.run(["xdotool","key","Escape"]); time.sleep(0.5)
subprocess.run(["xdotool","mousemove","380","369","click","1"]); time.sleep(0.7)
subprocess.run(["xdotool","mousemove","428","444","click","1"]); time.sleep(0.7)   # joint dots off
if pm.cmd(command="state").get("busy"): subprocess.run(["xdotool","key","Escape"]); time.sleep(0.5)
for clip in CLIPS:
    st = pm.cmd(command="open_file", path=clip + ".bvh"); n = st["frames"]
    truth = pm.cmd(command="joint_positions", joints=JOINTS, **{"from": 2, "to": n})
    json.dump(truth, open(WORK + "/truth_%s.json" % clip, "w"))
    for view, cam in VIEWS.items():
        d = 230 if "walk" in clip else 150
        pm.cmd(command="set_camera", distance=d, **cam)
        out = WORK + "/frames/%s_%s" % (clip, view); os.makedirs(out, exist_ok=True)
        for f in range(2, n + 1):
            pm.cmd(command="set_frame", frame=f)
            r = pm.cmd(command="screenshot", width=800, markers=False)
            if "png_base64" not in r: print("fail", clip, view, f, r); sys.exit(1)
            open("%s/%04d.png" % (out, f - 1), "wb").write(base64.b64decode(r["png_base64"]))
        subprocess.run(["ffmpeg","-loglevel","error","-y","-framerate","30","-i",out+"/%04d.png","-c:v","libx264","-crf","20","-pix_fmt","yuv420p",WORK + "/video_%s_%s.mp4"%(clip,view)])
        print("done", clip, view, n - 1, flush=True)
pm.close()
