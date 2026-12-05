ID: WP-02
Title: AI and Animation Tools
Status: waiting
Owner-approved: yes
Priority: 2
Reason: Waiting for the project owner: all approved parts are merged; open are C7 (an optional hand-pose test in Second Life) and running a text-to-motion model on a rented graphics card (not approved). The project owner approved WP-02 on 28 Nov 2026 16:46. Part A (A1 to A3) and Part B are merged; the A4 checkpoint is answered in its report. Part C: C1 to C3 in one pull request, C4 to C6 in one pull request, C7 waits for the owner's optional Second Life test; Part D (D1 to D3) in one pull request; Part E: E1 (text cards) merged, E2 to E7 (470 more clips) in one pull request; Part F: F1 (plan and the import_motion bridge) merged; running a text-to-motion model on a rented graphics card is not approved.

Everything the AI needs to make and check animation itself. Rule: the program calculates, the AI chooses. Tools live here; the use of the tools (for example the AO) lives in other packages.

## Tasks

### Part A — Foundation

- [x] A1 Expose world positions for all joints on all frames in the control API (former job 29): `joint_positions` command
- [x] A2 Add `compare` control command to diff two animation versions across all frames and joints, including soft transitions and hip position (former job 30)
- [x] A3 Fix the library clip SHA-256 mismatch: clips marked loadable are rejected with "The clip's file does not match the library index" (moved from PARKED.md)
- [x] A4 Checkpoint: do A1 and A2 alone carry the walk test of 26 Nov without manual measuring? The answer decides how much of Part B is needed (Part B was set aside on 26 Nov by a chat, not by the project owner)

### Part B — Measuring the body

- [x] B1 Avatar profile: read shape XML (skeleton, collision volumes, rig boxes, foot posture) (moved from PARKED.md)
- [x] B2 `measure_clearance` control command: floor contact and distance between body parts on all frames including in-betweens, blue and yellow limits, worst moment per pair, steps found by itself in walking; runs inside the program, not as hundreds of AI calls (moved from PARKED.md)
- [x] B3 Balance check (centre of mass over feet or knees)
- [x] B4 Hover suggestion and hover table output (notecard)

Part B is built as the control commands `avatar_profile` (B1), `measure_clearance` (B2), `check_balance` (B3) and `suggest_hover` (B4), described in `docs/CONTROL.md`. Tested with synthetic shapes only (`tests/data/shapes`); how close the numbers come on the owner's own shape is not measured yet (the owner's hover values stay the truth; in WP-04 the owner sets the final hover with a slider + Save per outfit).

### Part C — Better hands and fingers (moved here from WP-06, issue #532)

Owner decision 28 Nov 2026 14:55: the whole finger plan belongs in WP-02, including per-joint priority in export. Assessment first: the repo already has 30 finger joints, a Hands tab with 9 presets, and finger tips in `describe_pose`; the gaps are in the AI control API and checks. Mesh hands only follow Bento fingers; `hand_pose` does not work on them.

- [x] C1 Calibrate finger joints in the hand's own axes (bend, spread, twist per joint, both hands; thumb gets its own words); record limits and the mid/outer joint coupling
- [x] C2 Add `set_hand` control command (hand, preset, bend per finger 0–100, spread, thumb); program computes the 30 joints with correct signs; reuses `src/handpose.*`
- [x] C3 Extend `describe_pose` with bend % per finger, spread, nearest preset and similarity, contacts (thumb tip to finger tip, finger to palm) and crossing fingers
C1 to C3 are built as `src/handaxes.*`, the control command `set_hand` and the hand words of `describe_pose` (`docs/CONTROL.md`); the calibration table in the hand's own axes is "Hand axes" in `docs/ASSISTANT_GUIDE.md`, made and checked by the test `handaxes`. Measured on the program's own skeleton only; the rest pose splays the pinky about 45 degrees, so its bend axis (Z) curls it towards the palm's middle.

- [x] C4 Add finger guide to `docs/ASSISTANT_GUIDE.md`: hand words, calibration table, human limits, sign trap, 15–20 recipes with `describe_pose` reference values
- [x] C5 Add fingers to `check_animation` and `describe_motion` (warnings only: bent backwards, thumb out of range, crossing, fingers missing from the animation); contact checks use the joint world positions from A1
- [x] C6 Add per-joint priority to `export_anim` and the export dialog (GUI, with automated tests) and a note that hand pose only works on the old body, not on mesh hands
- [ ] C7 Optional for the owner: one hand pose tested in Second Life, collected with the next Windows test
- [x] C8 Spread the fingers (a slider from Together to Wide, the same spread as `set_hand`) and Copy to the other hand (the shown hand mirrored) in the Hands tab, after the owner asked for better hands on 5 Dec 2026 16:19 («Sjekk bedre hender, jeg trodde vi hadde dette? hvis ikke fiks»); `docs/UX_DECISIONS.md` 6i, tests in `tests/handstab`
- [x] C9 Living hands: finger motion made from each clip's own arm motion (`src/handmotion.h`), given by `load_reference` and Use this to every library clip (option `hands`: `still` to skip) and by the Hands tab's "Make the fingers move" button; the owner started it on 5 Dec 2026 23:40 («Start: fingerbevegelse»); tests in `tests/handmotion`, `tests/handstab`, `tests/mainwindow` and `tests/tst_control.cpp`

C4 to C6 are built in one pull request: the finger guide (section "Finger guide" in `docs/ASSISTANT_GUIDE.md`, after "Hand axes", with 19 recipes measured by `describe_pose`), four finger checks in `check_animation` (`finger_backwards`, `thumb_range`, `finger_crossing`, `fingers_missing`; warnings only, limits in `src/handaxes.h`), `hands` in `describe_motion`, and Finger priority in the export dialog with `finger_priority` and `joint_priority` in `export_anim` plus the note under Hands that the hand pose only works on the classic hands. C7 is collected in `docs/testing/next-beta.md`; it is ticked when the owner has tried it. Found on the way: a closed finger's tip lies under its neighbour, so `describe_pose` says `ring crosses pinky` in a three-finger hand; `finger_crossing` only counts fingers bent 50 or less.

### Part D — Method and tests

- [x] D1 Add the working method to `docs/ASSISTANT_GUIDE.md`: sentence becomes goal plus guards, one change per variant, the program measures everything, two variants to the project owner, answers remembered in a profile; default guards per type (walk, stand, kneel, sit, lie, dance, gestures); also write our own lessons into the guide's lesson section, one line each with the mistake, how it shows, and the fix with numbers (project owner read and approved them 28 Nov 2026):
  - from the 26 Nov walk test: estimated the passing frame without measuring; called a large change "small"; measured the support foot on only 3 frames per step; claimed all frames were checked when four were not
  - from the finger work: finger bend is Z negative on the left hand and positive on the right; "up/down" in the calibration table only holds for the start pose
- [x] D2 Library test: the AI finds a clip, uses it as the start and checks its own work (needs A3 and B2)
- [x] D3 Automated test sets measured before and after: fingers (15–20 fixed sentences with numeric expectations and tolerances, on `tests/assistant/`) and body

D1 to D3 are built as section 4c "The working method" and the lessons in section 5 of `docs/ASSISTANT_GUIDE.md`, the library test `tests/assistant/library_test.py` (a looping walk from the library, two variants with one change each, `compare` and `measure_clearance` on every frame; the variant that gives the knees less room is dropped) and the finger test set `tests/assistant/fingers.py` (19 sentences with bend, spread, preset, contact and crossing expectations; before and after printed by `run_reference.py`), plus body guards with `measure_clearance` in `tests/assistant/cases.py`. Found on the way: at a deep kneel (`lShin` X 140) the blue volumes of the lower leg and the thigh already overlap about 10 cm, so that guard compares with the original.

### Part E — Reference library expansion (issue #19)

Project owner 28 Nov 2026: more clips, and more text for the AI; funny ones, crawling and creeping are especially wanted. Runs after A3 (library fix). All sources are checked by the program; clips that fail the checks are marked.

- [x] E1 Text card for every clip, made by the program: what happens step by step (extract of `describe_motion`), key poses as numbers (joint angles and contacts at start, middle and end), and how the clip can be used (for example "transition stand to lie, not a pose that can be held"). For old and new clips. Used by `find_reference` and the library test D2
- [x] E2 Mesh2Motion: all 234 clips (CC0; 60 today; already in `tools/reference_manifest.json`)
- [x] E3 Quaternius: the 46 free clips (CC0; **removed again on 3 December 2026** because Quaternius now uses a licence that forbids passing on the assets themselves); add a line under Help > About and in CREDITS.md. Most useful: Crouch_Idle_Loop, Crouch_Fwd_Loop, Fixing_Kneeling, Death01, Roll, Sitting_*, Dance_Loop, Swim_*
- [x] E4 CMU floor and transitions: 111_12, 113_08, 114_02, 114_11 (lie down / get up); 139_16–139_18, 140_01–140_09 (get up from back, belly, side); 82_05 (sit on ground); 136_09–136_16 (crouch walk); 22_03 / 23_03 (kneel)
- [x] E5 CMU crawling and creeping (project owner: very good): 111_03; 133_01, 133_02; 77_14, 77_15, 77_29, 77_30, 77_32–77_34; 139_11, 139_14, 139_15, 139_29, 139_31–139_34; 142_22, 143_41
- [x] E6 CMU funny clips: animals played by humans (28_11–28_18, 29_16–29_25, 30_15–30_23, 31_13–31_21, 32_14–32_22, 54_01–54_27, 55_06–55_28, 79_45–79_62, 80_51–80_64), chicken dance, Macarena, marches, drunk and zombie walks, robot, the 137 series, cartwheels, monkey flips, Russian dance, breakdance, hopscotch, salsa, lambada. The cartoon dance and sneak clips (120_05–120_14) get neutral names in the library, not the trademark names CMU uses
- [x] E7 Mesh2Motion funny and creeping clips: crawl, crouch-walk, crouch-idle, kneel, tired-kneeling, sit-ground-idle, sleeping, laytoidle, zombie set, drunk-walk, moonwalk, dab, charleston, body-roll, dizzy, shiver, meditate, tightrope-walk, tumbling, anime run, happy walk, victory, pushup, burpee, jumping-jacks, swim-fwd

Built 29 November 2026 (E2 to E7): 470 more clips, 576 in all, about 38 MB (531 after the Quaternius clips were removed on 3 December 2026). Left out: Mesh2Motion's `rest-pose.glb` and Quaternius' `A_TPose` (rest poses, not motions), so 233 and 45 clips. Third-batch CMU trials are cut to 10 s (E4, E5) or 6 s (E6). Tags `tags_reviewed: false`; new tag words crawl, floor, fall, funny, animal, climb, swim and weapon.

Not Mixamo: its terms do not allow sharing the animation files, and the repo already decided that Mixamo never ships (`docs/REFERENCE_LIBRARY_PLAN.md`, `docs/DECISIONS.md`); text cards made from Mixamo clips would count as sharing. Limits, stated honestly in the text cards: no fingers in any source; CMU has no formal licence text (marked UNCERTAIN in `docs/REFERENCE_LIBRARY_PLAN.md`); CMU floor clips are mostly transitions, not poses an AO can hold; Mesh2Motion quality varies; Mesh2Motion clips stay in place.

Order: A, then B, C, D and E. Technical tasks may merge when checks are green; C6 is GUI. Model: strong.

## Background

Why the tasks look like this, so an AI that only reads the repository can do them well. Facts marked "measured" were measured in PinglyMotion on 26 Nov 2026; the rest are from the sources named.

### Part F — Text to motion (moved here from PARKED.md, issue #18)

Project owner 28 Nov 2026 20:43: «Tekst til bevegelse skulle ikke stoppes, det burde vært del av de andre». It is no longer parked.

- [x] F1 Text-to-motion bridge (issue #18): first a short plan from `docs/research/TEXT_TO_MOTION.md` (models, licences, what is already built: joint mappings, import clean-up), then the bridge itself

F1 done (project owner 29 Nov 2026 12:19: «Ja broen ok»): the plan is section 10 of `docs/research/TEXT_TO_MOTION.md`; the bridge is the control command `import_motion` (`src/motionimport.*`, `src/controlapiimport.cpp`, `docs/CONTROL.md`) and step 3b of the work rhythm in `docs/ASSISTANT_GUIDE.md`. A BVH from an outside text-to-motion tool or a library clip goes onto the Second Life skeleton with the ready mappings and the chosen clean-up steps, is saved as a new file and opened, so an AI can import and check it without a graphics card. Tested with our own generated SMPL 22 and SOMA 77 files. Not approved, each needs its own start from the project owner: running Kimodo on a rented graphics card, and key poses from `.dingle` as constraints for Kimodo. No real model output has gone through the bridge yet.

### Why Part A and B exist (the walk test of 26 Nov)

The AI (Claude through the PinglyMotion control tools) made a plain walk (31 frames, 30 fps, 1 s, loop, keys on 2, 9, 17, 24, 31) for a slim Reborn shape whose knees glitched because the Bento legs stand too close. The user said one sentence: "give the knees a little more room when they pass, and check that the foot on the ground is as calm as before." Three variants were made and measured:

| Variant | Change | Knee distance at passing | Support foot sideways |
|---|---|---|---|
| A | original | 25.2 cm | 1.0 cm |
| B2 | both thighs slightly out around the passing | 31.7 cm | 6.9 cm |
| C | only the swing leg out, same numbers | 28.4 cm | 1.0 cm |

C was the right answer. The passing (knees level) lies at frame 6.8 and 21.8 in all three. Measuring was manual: the API gives joint angles and ankle positions, not knees, so the AI copied the animation with the lower legs straight to read the thigh direction from the ankle, calibrated leg lengths in a separate file (thigh 19.3 in, lower leg 18.5 in, knee 0.512 of the way down the leg) and computed knee positions by hand. It took about 80 tool calls. The distances are between joint centres, not skin: comparing variants is safer than the centimetres.

What the AI got wrong (these become the lessons in D1): it guessed the passing frame (9 instead of 6.8) without measuring; called a large change "small"; measured the support foot on only 3 frames per step, so a bigger move on frame 6 or 8 would not have been seen; and wrote "all frames outside the change are checked" when frames 3–4 and 18–19 were not. Conclusion: the AI forgets to check, so the program must check everything every time and the AI only proposes.

Working method that follows (D1): the user's sentence becomes a goal plus guards, read back in plain words before work; one change per variant; the program measures every variant against the original on all frames and joints, including hip position and soft transitions; variants that break a guard are discarded before the user sees them; the user gets two variants and a small table, tests in Second Life and answers better, worse or same; the answer is stored in an avatar profile; always separate "given by the program", "calculated" and "assumed".

Other animation types differ from walking in two ways: some contact is wanted (knees on the floor when kneeling, hips on the seat when sitting, back on the floor when lying, hands on thighs), so the guard is "must touch, not pass through"; and some movement is wanted (a foot may slide on purpose in dance), so foot sliding must be switchable as a guard. Default guards per type:

| Type | Typical faults | Default guards |
|---|---|---|
| Walk/run | knees and ankles collide, support foot slides, hands in the hips | knee–knee, ankle–ankle, hand–hip distance; support foot calm; loop without jump |
| Stand (idle) | hands through thighs, locked knees, weight shifts unnaturally | hand–thigh, feet still on the floor, loop without jump |
| Dance | arms through head and torso, hands through each other, long and not cyclic | all pairs over all frames, worst moment shown; sliding allowed if the user says so |
| Kneel | lower leg into thigh at deep bend, heel in buttock, knees through floor | knees touch floor, lower leg–thigh not through, hip height right |
| Sit | thighs through the seat, hands through thighs, depends on the chair | hip height (adjusted against the sit target), hand–thigh, feet on floor |
| Lie | back or head through floor, arms through body | body on the floor, not under; arms–torso |
| Talk/gestures | hands through face and chest, arms through each other | hand–head, hand–chest, hand–hand; only the upper body changes |

For a whole AO: one avatar profile for all animations so limits are equal; transitions (stand, walk, turn, sit) must not jump; priority right per type so animations do not fight; one sentence may apply to the whole set ("more knee room in all animations": the AI goes through all, the program checks all).

### Why B1 and B2 (measuring the body)

- Shape sliders scale and move the bones and the collision volumes (PELVIS, L_UPPER_LEG, L_LOWER_LEG and so on). Which slider affects which bone is in `avatar_lad.xml`; the Second Life wiki has "Appearance Editor and affected bones". Collision volumes roughly approximate the avatar's shape and fitted mesh bodies (such as Reborn) deform with them. In the viewer: Develop > Avatar > Show Collision Skeleton.
- Consequence: PinglyMotion can use collision volumes as capsules for thighs and lower legs. That is closer to skin than joint centres and needs no dev kit. Skeleton and volumes are defined in `avatar_skeleton.xml` and `avatar_lad.xml` (shipped with the viewer; viewer code is LGPL, so check before bundling).
- A shape can be saved as XML (Develop > Avatar > Appearance To XML; format on the wiki as "Mesh/Avatar Shape XML Format"). The XML holds the calculated skeleton (position and scale of all bones, Bento included), all 26 collision volumes, joint offsets and `joint_rig_info`. `joint_rig_info` is a box around all mesh points weighted over 20 % to each bone (`llskinningutil.cpp`, `llvoavatar.cpp` in the viewer source); `min`/`max` are in rest pose, `tmin`/`tmax` in the current pose from the avatar root; everything worn counts, clothes and hair too. Seen with Show Collision Skeleton: the blue volumes lie inside the skin, the yellow boxes outside, clothes stick far out at the back, the blue foot lies flat while the mesh foot stands on tiptoe in high heels. So `measure_clearance` uses two limits: blue against blue overlapping is surely wrong, yellow boxes not meeting is surely free, in between is uncertain and the project owner fine-tunes.
- Not checked: how well the volumes match the Reborn mesh; whether `joint_rig_info` with only the body gives usable thigh and leg thickness; whether the viewer files' licence allows use in PinglyMotion.
- Dev kits: Senra (Linden Lab) is for making Second Life content only, no sharing, no derivatives outside Second Life. Prima's creator kit terms: only content for that body in Second Life, no passing on, no reverse engineering. eBody's terms for the Reborn kit were not found online. Using a kit for measuring in a separate tool is probably outside normal terms; the creator must be asked first. Collision volumes are the alternative without a licence problem.
- Finding steps automatically in clips of different tempo: gait analysis has rule-based methods from motion data. The foot velocity algorithm (O'Connor et al., Gait and Posture 2007) finds heel strike and toe off from the vertical foot speed. The passing ("feet adjacent", "tibia vertical") comes from the angular velocity of the lower leg. A comparison of seven kinematic methods on 588 people and 4363 gait cycles (arXiv 2503.00794) found simple distances (ankle–heel, lower back–heel) among the best. So `measure_clearance` can find steps and passing itself from foot speed and leg angle, without known frame numbers. No AI needed.
- Body measuring must also work in one run inside the program, not as hundreds of AI calls.

### Why A3

Three walk clips (m2m-walk-relaxed, m2m-walk-formal, cmu-07-04), marked loadable, were rejected with "The clip's file does not match the library index". Not investigated; no folder was connected at the time. The manual method does not work for motion-capture clips (a key on every frame; straightening legs needs 40–110 edits per clip), so the library test D2 needs `measure_clearance`.

### Why Part C (fingers)

Today: 30 finger joints (15 per hand; Bento names such as `mHandIndex1Left`); a Hands tab with 9 Firestorm presets (Flat, Grip, Horns, Okay, Pointing, Relaxed, Thumbs Up, Tight Grip, Two Finger Salute), "Bend each finger" 0–100 % (100 = Tight Grip), Mirror and a finger grid in Expert (`src/handpose.*`, `src/handstab.*`); `describe_pose` gives per hand the palm direction and each fingertip (direction from the wrist, distance, pointing at); the calibration table in `docs/ASSISTANT_GUIDE.md` has all finger joints but in "up/down/forward/back" from the start pose (arms straight out, palm down); `.anim` has `hand_pose` (14 old morph hands), which mesh hands ignore; export code can set priority per joint (`options.jointPriority` in `src/animexport.cpp`) but neither the export dialog nor `export_anim` uses it.

Why the AI fails at hands: (1) no finger command; the presets and the bend slider exist only in the window, so the AI must set 30 joints with three numbers each through `set_pose`; (2) the sign flips: bend is Z negative on the left hand and positive on the right; (3) wrong words: "up/down" from the start pose is wrong once the wrist is twisted, so the AI needs hand words (bend toward the palm, straighten, spread, close together, thumb across the palm / out); (4) the thumb has no limits (±90° on all axes, `bin/data/SL.lim`) and is the worst described; (5) `describe_pose` gives tip positions but not "index 70 % bent", the nearest preset, or "thumb touches index"; (6) `check_animation` and `describe_motion` only look at hip, head, hands and feet (`src/animcheck.cpp`, `src/motiondescribe.cpp`); (7) all 106 library clips have 19 joints, no fingers, and text-to-motion models make no fingers either; (8) pictures help little because fingers are small and image models are weak on angles.

Human finger ranges (average from several studies, PMC4372184 table 3): base joint bends about 80–87°, middle joint 104–107°, outer joint 66–70°; thumb base about 61°, outer about 81°; spread about 20° at the base joint; the middle joint hardly bends backwards. Middle and outer joints move together, about 0.7° at the outer joint per degree at the middle joint (J Orthop Surg Res 2008, doi 10.1186/1749-799X-3-27), which gives natural fingers with one number per finger. Recent text-to-hand models (HandMDM arXiv 2508.15902, CLUTCH arXiv 2602.17770, HandX) turn the motion into fixed facts (bend, touch, release) first and let the language model write text; same principle as here. They build on the MANO hand model, which needs its own licence, so no ready model can be used: the solution is our own rule-based code.

Second Life facts (forum, Marketplace reviews, feedback.secondlife.com; not tested by us): mesh hands only follow the Bento fingers and `hand_pose` does not work on them; body HUDs and AOs have their own hand animations and the one with the highest priority wins joint by joint (hand HUDs get complaints when priority is too low); Linden has no default animation for Bento joints, so fingers can stay in the last pose when an animation stops. The ready-made poses already break joint limits (`docs/UX_DECISIONS.md` 6i), so the limits are used only in the check, not when posing. The calibration of the thumb's axes in hand words is not measured yet (C1). Not checked: whether the Ruth2 body in the program has fingers (Max has; `tools/make_max_mesh.py`), whether Reborn hands follow Bento fingers equally (assumed yes), and which priority eBody's HUD hand animations have.

Finger test set (D3): 15–20 fixed sentences such as "right hand holds a cup" and "left index finger points forward, the rest closed", with numeric expectations (bend per finger with tolerance, and contacts). The AI makes the hand, the program measures; built on the framework in `tests/assistant/` (`cases.py`, `golden.py`); measured before and after.

### Why Part E

Issue 19 asked for a bigger reference library. The project owner wants more text for the AI too. Source names were read from the files themselves (the manifest and the glTF file at the pinned commit); CMU descriptions come from `metadata.csv` in the `gbionics/cmu-fbx` dataset on Hugging Face. Mixamo is excluded by the repo's earlier decision. Alongside the fun and creeping clips, the floor transitions in E4 are mostly transitions, not poses that can be held, which matters for the AO in WP-04.

## Sources

`docs/ASSISTANT_GUIDE.md`, `docs/UX_DECISIONS.md`, `docs/ANIM_FORMAT.md`, `docs/REFERENCE_LIBRARY_PLAN.md`, `docs/DECISIONS.md`, `src/handpose.h`, `src/animexport.cpp`, `src/animcheck.cpp`, `src/posedescribe.cpp`, `bin/data/SL.lim`, `library/index.json`, `docs/research/TEXT_TO_MOTION.md`, `docs/research/VIDEO_TO_MOTION.md`; wiki.secondlife.com: Appearance Editor and affected bones, Mesh/Rigging Fitted Mesh, Mesh/Avatar Shape XML Format, Linden Lab Official:Senra Body SDK License; community.secondlife.com thread 482229 (mesh hands ignore hand pose) and the Project Bento feedback thread; feedback.secondlife.com "Add Internal Animations for Bento and Attachment Bones"; O'Connor et al., Gait and Posture 2007; arXiv 2503.00794; PMC4372184; doi 10.1186/1749-799X-3-27; arXiv 2508.15902; arXiv 2602.17770.

