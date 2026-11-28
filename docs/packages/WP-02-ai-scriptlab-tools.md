ID: WP-02
Title: AI and Animation Tools
Status: waiting
Owner-approved: no
Priority: 2
Reason: Planned and ready; waiting for the project owner's go-ahead. Regrouped 28 Nov 2026: Script Lab tools moved to WP-07, body measuring moved in from WP-04 and PARKED.md.

Everything the AI needs to make and check animation itself. Rule: the program calculates, the AI chooses. Tools live here; the use of the tools (for example the AO) lives in other packages.

## Tasks

### Part A — Foundation

- [ ] A1 Expose world positions for all joints on all frames in the control API (former job 29)
- [ ] A2 Add `compare` control command to diff two animation versions across all frames and joints, including soft transitions and hip position (former job 30)
- [ ] A3 Fix the library clip SHA-256 mismatch: clips marked loadable are rejected with "The clip's file does not match the library index" (moved from PARKED.md)
- [ ] A4 Checkpoint: do A1 and A2 alone carry the walk test of 26 Nov without manual measuring? The answer decides how much of Part B is needed (Part B was set aside on 26 Nov by a chat, not by the project owner)

### Part B — Measuring the body

- [ ] B1 Avatar profile: read shape XML (skeleton, collision volumes, rig boxes, foot posture) (moved from PARKED.md)
- [ ] B2 `measure_clearance` control command: floor contact and distance between body parts on all frames including in-betweens, blue and yellow limits, worst moment per pair, steps found by itself in walking; runs inside the program, not as hundreds of AI calls (moved from PARKED.md)
- [ ] B3 Balance check (centre of mass over feet or knees)
- [ ] B4 Hover suggestion and hover table output (notecard)

### Part C — Better hands and fingers (moved here from WP-06, issue #532)

Owner decision 28 Nov 2026 14:55: the whole finger plan belongs in WP-02, including per-joint priority in export. Assessment first: the repo already has 30 finger joints, a Hands tab with 9 presets, and finger tips in `describe_pose`; the gaps are in the AI control API and checks. Mesh hands only follow Bento fingers; `hand_pose` does not work on them.

- [ ] C1 Calibrate finger joints in the hand's own axes (bend, spread, twist per joint, both hands; thumb gets its own words); record limits and the mid/outer joint coupling
- [ ] C2 Add `set_hand` control command (hand, preset, bend per finger 0–100, spread, thumb); program computes the 30 joints with correct signs; reuses `src/handpose.*`
- [ ] C3 Extend `describe_pose` with bend % per finger, spread, nearest preset and similarity, contacts (thumb tip to finger tip, finger to palm) and crossing fingers
- [ ] C4 Add finger guide to `docs/ASSISTANT_GUIDE.md`: hand words, calibration table, human limits, sign trap, 15–20 recipes with `describe_pose` reference values
- [ ] C5 Add fingers to `check_animation` and `describe_motion` (warnings only: bent backwards, thumb out of range, crossing, fingers missing from the animation); contact checks use the joint world positions from A1
- [ ] C6 Add per-joint priority to `export_anim` and the export dialog (GUI, with automated tests) and a note that hand pose only works on the old body, not on mesh hands
- [ ] C7 Optional for the owner: one hand pose tested in Second Life, collected with the next Windows test

### Part D — Method and tests

- [ ] D1 Add the working method to `docs/ASSISTANT_GUIDE.md`: sentence becomes goal plus guards, one change per variant, the program measures everything, two variants to the project owner, answers remembered in a profile; default guards per type (walk, stand, kneel, sit, lie, dance, gestures)
- [ ] D2 Library test: the AI finds a clip, uses it as the start and checks its own work (needs A3 and B2)
- [ ] D3 Automated test sets measured before and after: fingers (15–20 fixed sentences with numeric expectations and tolerances, on `tests/assistant/`) and body

Order: A, then B, C and D. Technical tasks may merge when checks are green; C6 is GUI. Model: strong.
