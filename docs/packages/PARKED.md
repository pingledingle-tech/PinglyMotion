# Parked Items

Not started and not in a work package. Do not start anything here unless the project owner explicitly asks. Each line says who parked it and when; "owner" means the project owner, "carried over" means copied from the old list on 28 Nov 2026 without a recorded decision.

- Easing tile overshoot icon polish (carried over)
- Simpler 3D body option (carried over)
- Additional UI languages and language switcher, waiting for stable texts (carried over). Japanese (`ja`) and Chinese, Simplified (`zh_CN`) and Traditional (`zh_TW`), added as ideas (owner, 29 Nov 2026). Notes in [TRANSLATION.md](../TRANSLATION.md), "Ideas: Japanese and Chinese"
- Windows code signing via SignPath Foundation, issue #146 (carried over)
- Project homepage text polish, issue #147 (carried over)
- Separate RLV tools repository, issue #294 (carried over)
- Bento face joints support (owner, 23 Nov 2026, confirmed 28 Nov 2026)
- `relay` line in `.rlvtest` + `llRegionSayTo` between prims in sandbox (carried over)
- Video-to-animation, issue #17 (owner, 28 Nov 2026)
- Shared pose library from users, issue #20 (owner, 28 Nov 2026). The "Teach the AI" form itself is done: `.github/ISSUE_TEMPLATE/teach_the_ai.yml`
- "Connect another AI", issue #414 (carried over)
- WP-09 Object Lifecycle in the Sandbox, parts 3 and 4 (copy, give and owner change) and the Second Life question script, kept in [WP-09-object-lifecycle.md](WP-09-object-lifecycle.md) with its estimate in [notes/WP-09-estimat.md](notes/WP-09-estimat.md) (owner, 1 Dec 2026). Parts 1 and 2 (rez and die, take and rez again) were started by the owner on 3 Dec 2026 («ta del 1 og 2»).

Moved out on 28 Nov 2026: `measure_clearance`, shape-XML avatar profile reader and the library clip mismatch fix (now WP-02; they were set aside on 26 Nov by a chat when the owner asked for fewer jobs, not by the owner), and AI animation explanations, issue #129 (done: assistant guide, `describe_pose`, `describe_motion`, `check_animation` are merged).

Also moved out on 28 Nov 2026: reference library expansion, issue #19 (now WP-02 Part E), and the Aurora joint limits proposal (dropped by the owner; it was a suggestion from a chat, not the owner's, and the issue number 61 on the old list was wrong).

## Ideas from IDEAS.md that were in no package, ranked by user value (3 Dec 2026)

Set aside, not started, no owner decision yet ("carried over" from [IDEAS.md](../IDEAS.md) on 3 Dec 2026, ordered by how much a person who makes animations or objects for Second Life gains). The order is a suggestion, not a delivery commitment; the project owner decides.

1. **Layered animations** (small motion on top of a dance, for example only the hips). Gain: you add a head turn, a hand wave or a hip sway to a dance you already have, instead of making the whole dance again. Second Life already blends animations per joint by priority.
3. **Freeze a pose from the playing avatar in Aurora** (the pose comes back to the editor). Gain: you start from how your own avatar looks in its outfit and shape, and adjust from there instead of from an empty figure. Needs the Aurora fork.
4. **Two figures anchored together** (a hand locked to the other figure, solved by IK). Gain: couple, hug and dance poses fit even when the two bodies have different shapes. Large job.
5. **LSL templates for furniture and poseballs.** Gain: an exported animation becomes a working sit or pose object without writing the script; the Script Lab and `pinglyscript` can check the template.
6. **Joints on and off** (choose per joint whether the pose or the running animation controls it). Gain: while previewing in Aurora you work on one arm and leave the rest of the animation alone.
7. **BPM help for dances.** Gain: a dance maker places keys on the beat without counting frames by hand.
8. **Synchronised playback with Aurora.** Gain: the avatar in the viewer plays the timeline with the editor, so you see the whole animation on your avatar and not only single poses. Needs the Aurora side to cooperate.
9. **Posing Animesh** (the live link drives a selected Animesh object). Gain: people who make Animesh creatures and pets pose them in the editor. Fewer people, and it needs a way to pick the target in the viewer.

Idea 2, foot lock on import, was started by the owner on 3 Dec 2026 and is now [WP-12](WP-12-foot-lock.md).
