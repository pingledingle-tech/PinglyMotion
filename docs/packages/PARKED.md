# Parked Items

Not started and not in a work package. Do not start anything here unless the project owner explicitly asks. Each line says who parked it and when; "owner" means the project owner, "carried over" means copied from the old list on 28 Nov 2026 without a recorded decision.

## Parked now

- Simpler 3D body option (carried over)
- Additional UI languages and language switcher (carried over): the language choice in Setup, Japanese (`ja`) and Chinese, Simplified (`zh_CN`) are done as [WP-35](WP-35-program-languages.md); Chinese, Traditional (`zh_TW`) and other languages stay parked. Notes in [TRANSLATION.md](../TRANSLATION.md)
- Windows code signing via SignPath Foundation, issue #146 (carried over); the draft pull request 749 is prepared and off until the owner applies
- Separate RLV tools repository, issue #294 (carried over)
- Outfit from Aurora: meshes and clothes are other creators' assets and Aurora never sends them. The body shape is [WP-26](WP-26-aurora-body-shape.md)
- Shared pose library parts 2 to 4, issue #20 ([WP-30](WP-30-shared-pose-library.md)): parked by the owner on 10 Dec 2026 01:36 Oslo when the sharing form (draft pull request 846, part 2) was set aside; part 1, the checker, is merged.
- Video to animation with our own helper program, issue #17 ([WP-31](WP-31-video-to-animation.md)): parked by the owner on 5 Dec 2026 16:41 («A»). The measured test said stop: the helper would use the same pose model as the free XR Animator and was no better (limbs about 17 degrees off, forearm twist wrong in a third of the frames, feet slide four times as much; [VIDEO_TO_MOTION.md](../research/VIDEO_TO_MOTION.md), section 12). Users keep the XR Animator route of [VIDEO_GUIDE.md](../VIDEO_GUIDE.md).

## Moved out (kept as a record)

- 28 Nov 2026: `measure_clearance`, shape-XML avatar profile reader and the library clip mismatch fix (now WP-02; a chat had set them aside on 26 Nov, not the owner); AI animation explanations, issue #129 (done: assistant guide, `describe_pose`, `describe_motion`, `check_animation`); reference library expansion, issue #19 (now WP-02 Part E); the Aurora joint limits proposal (dropped by the owner; a chat's suggestion, and issue number 61 on the old list was wrong).
- 7 Dec 2026: `llRegionSayTo` between prims, started by the owner («5 fiks det»), is [WP-08](WP-08-script-test-cli.md) task 21. "Connect another AI" (issue #414) is built, closed by the owner after a check («det har vi, det kan du sjekke og lukke»): the **AI Assistant** button in the status bar opens **Connect an AI** with Claude, ChatGPT and Other ([UX_DECISIONS.md, 6j](../UX_DECISIONS.md#6j-the-ai-assistant-button-and-connect-an-ai-built-issue-7-23-november-2026); `src/aiconnectdialog.cpp`); the issue stays open only to collect what users report from other AI tools.

- 10 Dec 2026: project homepage text polish, issue #147, is no longer parked: the owner started it («Kan du polere hjemmesidene», 10 Dec 01:45 Oslo); the first round (the roadmap in all six languages, pull request 852) is merged and further polish follows the owner's remarks. Posing Animesh ([WP-32](WP-32-animesh-posing.md)) is done.

## Ideas from IDEAS.md (3 Dec 2026): all started

These ideas were "carried over" from [IDEAS.md](../IDEAS.md) on 3 Dec 2026, ranked by user value. None is left parked; each was started by the owner and is now a package:

| Idea | Started | Package |
|---|---|---|
| 1 Layered animations | 3 Dec 2026 | [WP-11](WP-11-layered-animations.md) |
| 2 Foot lock on import | 3 Dec 2026 | [WP-12](WP-12-foot-lock.md) |
| 3 Pose back from Aurora, 8 Synchronised playback with Aurora | 3 Dec 2026 | [WP-13](WP-13-aurora-two-way.md) |
| 4 Two figures anchored together | 5 Dec 2026 | [WP-19](WP-19-two-figures-held.md) |
| 5 LSL templates for furniture and poseballs | 4 Dec 2026 | [WP-17](WP-17-sit-templates.md) |
| 6 Joints on and off | 5 Dec 2026 | [WP-21](WP-21-joints-on-off.md) |
| 7 BPM help for dances | 5 Dec 2026 | [WP-23](WP-23-beat-help.md) |
| 9 Posing Animesh | 5 Dec 2026 | [WP-32](WP-32-animesh-posing.md) |

Issue #17 (video to animation) and issue #20 (shared pose library) were started on 5 Dec 2026 as [WP-31](WP-31-video-to-animation.md) (parked again, see above) and [WP-30](WP-30-shared-pose-library.md); the "Teach the AI" form of #20 was done before (`.github/ISSUE_TEMPLATE/teach_the_ai.yml`).
