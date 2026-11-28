ID: WP-04
Title: Custom 10-Pose AO / HUD Project
Status: waiting
Owner-approved: yes
Priority: 4
Reason: The project owner approved WP-04 on 28 Nov 2026 18:00 Oslo: «WP-04 og WP-07 kan kjøres i den rekkefølgen som er mest effektiv og hensiktsmessig». Phase 0 (measurements in Second Life by the owner) can be done any time; the build phases start when A2, B1, B2 and B4 in WP-02 are done.

Only what belongs to the AO itself. The measuring tools are in WP-02.

## Tasks

- [x] Test script for restraints and ground sit (`examples/sltests/`). Dropped by the project owner on 28 Nov 2026 20:31 Oslo: «Dette er unødvendig»; the owner does not need to run it.
- [ ] Hover is set by the owner per outfit, with a slider and a Save button in the AO, using RLV (`@adjustheight`); the value is saved in the linkset of the AO per animation and outfit (owner decision 28 Nov 2026 20:31 Oslo: «Man justerer hoover i en rlv løsning med en slider og lagrer i linkset i AO»). PinglyMotion only gives a starting suggestion per animation.
- [ ] Phase 0 (optional, no longer required): body Appearance XML and current 10-pose heights, only if the suggestion needs a better start value
- [ ] Calibrate once (Aditi, measuring grid)
- [ ] Build one pose first (Kne), then the ten (Stand, Bundle, Kne, Kneel up, TT Bow, Doggie, Belly, Lay, Crawl, Reset), the crawl set, the neck layer and transitions
- [ ] Ensure floor poses do not use Standing state that sinks into the floor when walking
- [ ] HUD script that reads hover from the notecard

## Background

Goal: Pingle gets a new AO (pose HUD) built from animations made in PinglyMotion. The machine does as much of the checking as it can; the project owner only looks at finished proposals and answers briefly. The owner's method: say what is wrong in one sentence; choose A or B; "too high" or "too low" adjusts the hover, not the animation; answers are remembered for next time.

### Today's HUD (before PinglyMotion)

- 10 buttons: Stand, Bundle, Kne, Kneel up, TT Bow, Doggie, Belly, Lay, Crawl, Reset. Each pose replaces Standing and Turning so nothing jumps when turning. Walking is `walk1` for all poses. Crawling swaps stand/walk/run for puppy animations. `neck_0` plays on top of 6 of the poses (own layer).
- Height is set with RLVa `@adjustheight:<cm>=force`. The values were found by hand with measuring grids: Stand −1.9, Bundle 4.3, Kne 2.5, Kneel up −21, TT Bow −9.5, Doggie −14.5, Belly −7.5, Lay −9, Crawl −11, Reset 0.
- Most of the animations are bought and no-transfer, so they cannot be opened in PinglyMotion. The new AO must be built from our own animations.
- Known weakness: the hover stays when walking. From Kneel up (−21) one walks 21 cm into the floor if `walk1` is a normal walk.

### The body

- Body: eBody Reborn. The shape is saved as XML (Develop > Avatar > Character Tests > Appearance to XML), with the calculated skeleton, all 26 collision volumes, joint offsets (only the fingers, from one mesh) and `joint_rig_info` (see WP-02 background). Hover in the shape is 0. The shoe values are heel 1.0 and platform 0.98 and probably lift the skeleton; not calculated.
- Mesh bodies: the old body is hidden with alpha; the mesh is fitted mesh that follows the collision volumes, so the sliders shape it. It is normal for the mesh to stick out past the volumes. Heels are a foot posture in the mesh (flat, low, medium, high) switched with the body HUD; the skeleton's foot stands flat.

### Hover and ground sit in Second Life

- Hover is only a visual lift or lowering; it does not change the position for physics. Others see it.
- Viewer code (Pinglestorm): hover is stored in `AvatarHoverOffsetZ`, set with `setHoverOffset` and sent to the sim; limited by `MIN_HOVER_Z` and `MAX_HOVER_Z` (values not checked). The region must allow hover (`avatarHoverHeightEnabled`).
- RLVa `@adjustheight` with one number takes centimetres divided by 100. With 2–3 numbers it calculates from "pelvis to foot" (`(target − own pelvis-to-foot) × factor + offset`); not used in today's HUD but it can make hover independent of the shape.
- Ground sit: Second Life switches to "sitting on the ground" and lowers the avatar from the hip height. Animations made for another height make the avatar float or sink. Today's HUD uses the Standing state for all floor poses, so SL thinks Pingle stands and hover must take the whole difference (up to −21 cm).
- Firestorm's built-in AO (`aoengine.cpp`) knows ground sit as its own state but has no hover per animation. HUDs exist that switch hover automatically between stand, sit and ground sit; none finds the right value per animation by itself.

Three ways to solve height:

| | How | Advantage | Drawback |
|---|---|---|---|
| A | As today: HUD + RLVa `@adjustheight` per button | Works now, everyone sees it | RLVa must be on. Numbers found by hand. Hover stays when walking. |
| B | Use the ground sit state for floor poses (override sit_ground with Pingle's poses) | SL lowers by itself, so hover needs small adjustments only | Cannot walk or turn while sitting on the ground. Kne to walk not possible. Must be tested. |
| C | Pinglestorm: hover per animation in the viewer, set from a table when a known animation starts on one's own avatar | No script, works with all AOs, right also when walking | Only the owner needs Pinglestorm (others see the hover since it goes to the sim). Needs a Windows build and a table. Not checked how often hover can be sent. |

Recommendation: start with A (exists) and let PinglyMotion make the hover table; C is the tidiest long-term solution because the table can be used directly and walking from kneeling poses becomes right; B is a small test in Second Life before it is chosen or dropped (phase 0).

### What the machine can and cannot check

Can: contact with the floor (knees, buttocks, belly, hands) and hover from the lowest point; body parts through each other with two limits (blue/yellow, see WP-02); balance (centre of mass over knees or feet); loop, priority, transitions; whether the pose is what was asked (checked with numbers, not pictures).
Cannot: whether a pose looks natural and pretty (the project owner looks once); whether the numbers match the body in Second Life (needs one calibration per foot posture).

### Phases (all in this package; tools come from WP-02)

- Phase 0: the owner measures in Second Life (about 30 minutes): new XML with only body and head on, same shape and shoes; one picture from the front and one from the side with Collision Skeleton on and off, measuring grids behind, same camera; test B (sit on the ground with standard ground sit: does hover stay? can a kneeling animation start there?); decide which poses are stand-based and which ground-sit-based.
- Phase 3: calibration, once. PinglyMotion makes one plain kneeling pose; the owner uploads it on Aditi (free) and measures hover with the grids; the difference between measured and calculated becomes the correction in the profile.
- Phase 4: first real test with one pose (Kne). The AI makes variants, the machine discards those that fail, the owner gets 1–2 with hover. Passed if the owner says "ok" within three rounds.
- Phase 5: the rest of the poses, the crawl set, the neck layer, transitions, walking from kneeling poses; export `.anim` + hover table.
- Phase 6: new HUD script that reads hover from a notecard (solution A); optional: Pinglestorm hover per animation (solution C) as its own plan.

Open questions: how much the shoe values lift the skeleton; whether a hover change works while sitting on the ground; how often hover can be sent to the sim without trouble; the `MIN_HOVER_Z`/`MAX_HOVER_Z` limits; whether `joint_rig_info` with only the body gives usable thigh and leg thickness.

Sources: wiki.secondlife.com/wiki/Hover_Height; wiki.secondlife.com/wiki/Mesh/Rigging_Fitted_Mesh; Second Life knowledge base "Buying clothing that fits your avatar"; Marketplace listings Best Hover Height HUD, Dynamic Hover Height, Ground Sit Offset Corrector; Second Life forum archive on ground sit and hip height; source code of secondlife/viewer (`llskinningutil.cpp`, `llvoavatar.cpp`) and Pinglestorm (`llvoavatarself.cpp`, `rlvhandler.cpp`, `rlvhelper.cpp`, `aoengine.cpp`).

Report with the measured numbers, worked examples and what Real Restraint does for height: [docs/research/HOVER_AND_POSE_HEIGHT.md](../research/HOVER_AND_POSE_HEIGHT.md).
