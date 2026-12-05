ID: WP-31
Title: Video to Animation (an optional helper program)
Status: next
Owner-approved: yes
Priority: 31
Reason: Issue #17. The project owner started it on 5 Dec 2026 10:12 Oslo («Start 1, 2, 3, 4, 5»; item 5 was Animesh posing, video to animation and the shared pose library). Gain: start an animation from an ordinary video of yourself, without a mocap suit or a paid service; the import window then cleans it up. Queued behind WP-30, because the licence and quality questions must be answered first ([VIDEO_TO_MOTION.md](../research/VIDEO_TO_MOTION.md)).

## Tasks

- [ ] 1. Measured test, nothing built into the program: run a commercially usable, light model (MediaPipe Pose Landmarker, Apache 2.0) on a few test videos that are free to use (no user video), turn the points into Second Life joint rotations, and compare jitter, foot sliding and arm twist with the XR Animator route of [VIDEO_GUIDE.md](../VIDEO_GUIDE.md). The report says go or stop, with numbers, in `docs/research/VIDEO_TO_MOTION.md`. If the quality is not better than the free tools users have today, the package stops here and the owner is told.
- [ ] 2. A separate helper program (its own process and folder, its own Apache 2.0 licence, not linked into the GPL program): a local video file in, a BVH on the Second Life skeleton out. Runs on the user's own computer only.
- [ ] 3. In the program: File > Import from video... starts the helper, shows its progress, and opens the result in the existing import window with clean-up (smoothing, foot lock, key reduction).
- [ ] 4. Automated tests on a short generated test video and the converted result; optional owner test of how a real video looks (`docs/testing/next-beta.md`).

## Estimate

5 to 8 pull requests, about 15 to 25 hours. Strong model (new structure, 3D maths, licences). Part 1 alone is about 4 hours and decides whether the rest is worth it.

## Risks

- **Licences:** the good models are research-only or need the SMPL body model, which forbids commercial use; Second Life animations are often sold. Only models whose own licence text allows commercial use are used, and the licence is written in `CREDITS.md` before any code.
- **Quality:** light models give jitter, unsure feet and wrong forearm twist. Part 1 measures this before anything is built.
- **Size:** a model file of tens of megabytes; the helper is an optional download, not part of the normal install.

## Not built

- **No uploading of video anywhere.** A user's video never leaves their computer; no web service and no cloud model. If an online route is ever wanted, it needs a privacy text the project owner has read and approved first.
- No research-only or non-commercial models (WHAM, GVHMR, PromptHMR, GENMO, OpenPose), and no SMPL, SMPL-X or MANO body models.
- No video on the website (a browser version is a separate idea).
- No face or finger capture in this package; hands come from the program's hand presets.
