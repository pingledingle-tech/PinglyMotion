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

- [ ] D1 Add the working method to `docs/ASSISTANT_GUIDE.md`: sentence becomes goal plus guards, one change per variant, the program measures everything, two variants to the project owner, answers remembered in a profile; default guards per type (walk, stand, kneel, sit, lie, dance, gestures); also write our own lessons into the guide's lesson section, one line each with the mistake, how it shows, and the fix with numbers (project owner read and approved them 28 Nov 2026):
  - from the 26 Nov walk test: estimated the passing frame without measuring; called a large change "small"; measured the support foot on only 3 frames per step; claimed all frames were checked when four were not
  - from the finger work: finger bend is Z negative on the left hand and positive on the right; "up/down" in the calibration table only holds for the start pose
- [ ] D2 Library test: the AI finds a clip, uses it as the start and checks its own work (needs A3 and B2)
- [ ] D3 Automated test sets measured before and after: fingers (15–20 fixed sentences with numeric expectations and tolerances, on `tests/assistant/`) and body

### Part E — Reference library expansion (issue #19)

Project owner 28 Nov 2026: more clips, and more text for the AI; funny ones, crawling and creeping are especially wanted. Runs after A3 (library fix). All sources are checked by the program; clips that fail the checks are marked.

- [ ] E1 Text card for every clip, made by the program: what happens step by step (extract of `describe_motion`), key poses as numbers (joint angles and contacts at start, middle and end), and how the clip can be used (for example "transition stand to lie, not a pose that can be held"). For old and new clips. Used by `find_reference` and the library test D2
- [ ] E2 Mesh2Motion: all 234 clips (CC0; 60 today; already in `tools/reference_manifest.json`)
- [ ] E3 Quaternius: the 46 free clips (CC0); add a line under Help > About and in CREDITS.md. Most useful: Crouch_Idle_Loop, Crouch_Fwd_Loop, Fixing_Kneeling, Death01, Roll, Sitting_*, Dance_Loop, Swim_*
- [ ] E4 CMU floor and transitions: 111_12, 113_08, 114_02, 114_11 (lie down / get up); 139_16–139_18, 140_01–140_09 (get up from back, belly, side); 82_05 (sit on ground); 136_09–136_16 (crouch walk); 22_03 / 23_03 (kneel)
- [ ] E5 CMU crawling and creeping (project owner: very good): 111_03; 133_01, 133_02; 77_14, 77_15, 77_29, 77_30, 77_32–77_34; 139_11, 139_14, 139_15, 139_29, 139_31–139_34; 142_22, 143_41
- [ ] E6 CMU funny clips: animals played by humans (28_11–28_18, 29_16–29_25, 30_15–30_23, 31_13–31_21, 32_14–32_22, 54_01–54_27, 55_06–55_28, 79_45–79_62, 80_51–80_64), chicken dance, Macarena, marches, drunk and zombie walks, robot, the 137 series, cartwheels, monkey flips, Russian dance, breakdance, hopscotch, salsa, lambada. The cartoon dance and sneak clips (120_05–120_14) get neutral names in the library, not the trademark names CMU uses
- [ ] E7 Mesh2Motion funny and creeping clips: crawl, crouch-walk, crouch-idle, kneel, tired-kneeling, sit-ground-idle, sleeping, laytoidle, zombie set, drunk-walk, moonwalk, dab, charleston, body-roll, dizzy, shiver, meditate, tightrope-walk, tumbling, anime run, happy walk, victory, pushup, burpee, jumping-jacks, swim-fwd

Not Mixamo: its terms do not allow sharing the animation files, and the repo already decided that Mixamo never ships (`docs/REFERENCE_LIBRARY_PLAN.md`, `docs/DECISIONS.md`); text cards made from Mixamo clips would count as sharing. Limits, stated honestly in the text cards: no fingers in any source; CMU has no formal licence text (marked UNCERTAIN in `docs/REFERENCE_LIBRARY_PLAN.md`); CMU floor clips are mostly transitions, not poses an AO can hold; Mesh2Motion quality varies; Mesh2Motion clips stay in place.

Order: A, then B, C, D and E. Technical tasks may merge when checks are green; C6 is GUI. Model: strong.
