# Parked Items

Not started and not in a work package. Do not start anything here unless the project owner explicitly asks. Each line says who parked it and when; "owner" means the project owner, "carried over" means copied from the old list on 28 Nov 2026 without a recorded decision.

- Easing tile overshoot icon polish (carried over)
- Simpler 3D body option (carried over)
- Additional UI languages and language switcher (carried over). The language choice in Setup, Japanese (`ja`) and Chinese, Simplified (`zh_CN`) were started by the owner on 7 Dec 2026 («1 Ja») and are now [WP-35](WP-35-program-languages.md); Chinese, Traditional (`zh_TW`) and other languages stay parked. Notes in [TRANSLATION.md](../TRANSLATION.md)
- Windows code signing via SignPath Foundation, issue #146 (carried over)
- Project homepage text polish, issue #147 (carried over)
- Separate RLV tools repository, issue #294 (carried over)
- Bring the avatar's body shape and outfit from Aurora into PinglyMotion: the body shape was started by the owner on 5 Dec 2026 («5 og 1») and is now [WP-26](WP-26-aurora-body-shape.md). The outfit stays out: meshes and clothes are other creators' assets and Aurora never sends them.
- Video to animation with our own helper program, issue #17 ([WP-31](WP-31-video-to-animation.md)): parked by the owner on 5 Dec 2026 16:41 («A»). The measured test said stop: the helper would use the same pose model as the free XR Animator and was no better (limbs about 17 degrees off, forearm twist wrong in a third of the frames, feet slide four times as much; [VIDEO_TO_MOTION.md](../research/VIDEO_TO_MOTION.md), section 12). Users keep the XR Animator route of [VIDEO_GUIDE.md](../VIDEO_GUIDE.md).

Moved out on 28 Nov 2026: `measure_clearance`, shape-XML avatar profile reader and the library clip mismatch fix (now WP-02; they were set aside on 26 Nov by a chat when the owner asked for fewer jobs, not by the owner), and AI animation explanations, issue #129 (done: assistant guide, `describe_pose`, `describe_motion`, `check_animation` are merged).

Moved out on 7 Dec 2026: `llRegionSayTo` between prims in the sandbox, started by the owner («5 fiks det») and built as [WP-08](WP-08-script-test-cli.md) task 21.

Moved out on 7 Dec 2026, closed by the owner after a check («det har vi, det kan du sjekke og lukke»): "Connect another AI" (issue #414) is built. The **AI Assistant** button in the status bar opens **Connect an AI** with Claude, ChatGPT and Other ([UX_DECISIONS.md, 6j](../UX_DECISIONS.md#6j-the-ai-assistant-button-and-connect-an-ai-built-issue-7-23-november-2026); `src/aiconnectdialog.cpp`). Issue #414 stays open only to collect what users report from other AI tools.

Also moved out on 28 Nov 2026: reference library expansion, issue #19 (now WP-02 Part E), and the Aurora joint limits proposal (dropped by the owner; it was a suggestion from a chat, not the owner's, and the issue number 61 on the old list was wrong).

## Ideas from IDEAS.md that were in no package, ranked by user value (3 Dec 2026)

Set aside, not started, no owner decision yet ("carried over" from [IDEAS.md](../IDEAS.md) on 3 Dec 2026, ordered by how much a person who makes animations or objects for Second Life gains). The order is a suggestion, not a delivery commitment; the project owner decides. All ideas of this list have been started; none is left here.

Idea 1 (layered animations) was started by the owner on 3 Dec 2026 and is now [WP-11](WP-11-layered-animations.md). Idea 2, foot lock on import, was started by the owner on 3 Dec 2026 and is now [WP-12](WP-12-foot-lock.md).

Idea 5, LSL templates for furniture and poseballs, was started by the owner on 4 Dec 2026 and is now [WP-17](WP-17-sit-templates.md).

Idea 4, two figures anchored together, was started by the owner on 5 Dec 2026 and is now [WP-19](WP-19-two-figures-held.md).

Idea 7, BPM help for dances, was started by the owner on 5 Dec 2026 and is now [WP-23](WP-23-beat-help.md).

Idea 6, joints on and off, was started by the owner on 5 Dec 2026 and is now [WP-21](WP-21-joints-on-off.md).

Idea 9, posing Animesh, and the lines video-to-animation (issue #17) and shared pose library (issue #20) were started by the owner on 5 Dec 2026 and are now [WP-32](WP-32-animesh-posing.md), [WP-31](WP-31-video-to-animation.md) and [WP-30](WP-30-shared-pose-library.md). The "Teach the AI" form of issue #20 was done before: `.github/ISSUE_TEMPLATE/teach_the_ai.yml`.

Ideas 3 (pose back from Aurora) and 8 (synchronised playback with Aurora) were started by the owner on 3 Dec 2026 and are now [WP-13](WP-13-aurora-two-way.md). "Take the pose from the avatar in Aurora" is therefore not parked any more; bringing the avatar's body shape into PinglyMotion became [WP-26](WP-26-aurora-body-shape.md) on 5 Dec 2026.
