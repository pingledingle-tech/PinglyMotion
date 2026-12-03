ID: WP-04
Title: Custom 10-Pose AO / HUD Project
Status: waiting
Owner-approved: yes
Priority: 4
Reason: Waiting: the AO script tasks, the crawl, all poses and the neck layer are built (pull requests 585 to 592 and the pose job of 3 Dec 2026); what is left is the project owner's look in Second Life (`docs/testing/next-beta.md`, WP-04). The outfit prim (step 2) was tested by the project owner on 3 Dec 2026 23:01 Oslo («Antrekk prim har vi testet»). The AO is made together with the project owner, so the Second Life checks are shared work with the owner. The project owner approved WP-04 on 28 Nov 2026 18:00 Oslo: «WP-04 og WP-07 kan kjøres i den rekkefølgen som er mest effektiv og hensiktsmessig». Design updated 29 Nov 2026 from the owner's answers in the explorer chat (section "Design").

Only what belongs to the AO itself. The measuring tools are in WP-02.

## Design (owner decisions, 28 and 29 Nov 2026)

Owner's words are quoted with Oslo time. Everything marked **suggestion** is from the AI, not decided by the owner, and not tested in Second Life.

- **Floor poses use ground sit.** 28 Nov ~19:00: «AO må bruke ground sit». This is option B in the table below.
- **Ground sit is a choice per pose**, set in the AO script. 29 Nov 01:10: «Det skal være valgfritt i script vel?» Suggestion: each pose has the setting "stand" (the pose replaces Standing) or "ground sit" (RLV `@sitground=force`, the pose replaces "Sitting on Ground"); the setting is saved in the linkset.
- **Walking from a floor pose is a crawl, and stopping sits again.** 29 Nov 01:11: «Ja, eller at man krabber med en crawl vi enten låner av noen, eller lager selv. Når jeg stopper skal jeg ha en sit». 01:12: «Vi har jo et studio til å lage animasjoner» (the crawl is made in PinglyMotion). Suggestion for the script: move key, leave ground sit, Walking = crawl, crawl hover; stop, `@sitground=force` again, play the pose, sit hover.
- **Hover is set by hand per outfit**, with an RLV slider (`@adjustheight`) and a Save button in the AO, saved in the AO's linkset. 28 Nov 20:31: «Man justerer hoover i en rlv løsning med en slider og lagrer i linkset i AO». PinglyMotion only gives a start value per pose (`suggest_hover`, WP-02 B4).
- **Hover differs per pose, per outfit and when sitting on something.** 29 Nov 01:24: «det vil si en meny for oppsett av AO, og lagre hoover ? Men hva da for alle anim? de er jo ulike hoover etter hva man har på seg, eller om man sitter på noe». The owner answered «ok» (01:25) to this suggested model: hover = base value per pose + offset per outfit; slider + Save in one pose stores an override for exactly that pose and outfit, which wins (stored for example as `hover:Latex:Kne`). Floor poses need one value for sit and one for crawl (suggestion).
- **Sitting on furniture: the AO leaves hover alone** (suggestion; the furniture decides). Detected with `llGetAgentInfo`. Must be tried in Second Life.
- **How the AO knows the outfit.** 29 Nov 01:21: «Men kan vi ha en oppsetsmodus, hvor det rezzes en prim ?» / «Jeg mener antrekksprim». Suggested order: 1) choose the outfit in the AO menu; 2) later an outfit prim setup mode (the AO rezzes a copy of a small prim, it names itself `antrekk:<name>`, attaches, and tells the AO on a secret channel when worn; the owner saves the outfit in Firestorm, since a script cannot change My Outfits); 3) LEAP (uncharted). 1 and 2 use the same saved name. Background: LSL cannot see the outfit or inventory; RLV only sees `#RLV`.
- **Check worn restraints first.** 28 Nov 19:09: the owner wants the worn restraints checked before the AO sets its ground sit animation, because some restraints (Real Restraint Anim plugin) have their own ground sit animations, and the restraint's automatic height (`@adjustheight`) must not fight the AO hover.

## Tasks

- [x] Test script for restraints and ground sit (`examples/sltests/`). Optional and blocks nothing. The owner first said on 28 Nov 2026 20:31 Oslo «Dette er unødvendig», then «jeg kan godt kjøre testsriptene til uka».
- [x] Hover per outfit with RLV slider (`@adjustheight`) and Save button, saved in the AO's linkset per pose and outfit (owner 28 Nov 20:31), with base per pose + offset per outfit + override per pose and outfit (owner «ok» 29 Nov 01:25). Built in `examples/ao/pingle_ao.lsl` (pull request 585), tested in the Script Lab sandbox only (`tests/tst_pingleao.cpp`); the slider is a row of step buttons in the AO's Hover menu; the outfit is "Standard" until the outfit task below
- [x] Ground sit as a setting per pose in the AO script, saved in the linkset (owner 29 Nov 01:10). Built in pull request 586: a ground pose replaces Sitting on Ground and sends `@sitground=force`, a standing pose after it sends `@unsit=force` (never while sitting on an object), Setup > Ground sit / Standing per pose (`sit:<pose>` in the linkset). Which poses start as ground sit is a suggestion (Bundle, Kne, Kneel up, TT Bow, Doggie, Belly, Lay; the list `GROUND_POSES` at the top of the script)
- [x] Crawl when walking from a floor pose, back to the ground sit pose when stopping (owner 29 Nov 01:11); own crawl made in PinglyMotion, start from `library/mesh2motion/m2m_crawl.bvh` (CC0); hands and knees must not slide. Note: the script part is built in pull request 587 (a move key in a ground pose sends `@unsit=force` and walks with "Crawl walk" at the Crawl pose's hover; 0.6 s after the last key it sends `@sitground=force`; the timing and the shared crawl hover are suggestions); the crawl animation "Crawl walk" is built in pull request 592 (our own, made in PinglyMotion: the Mesh2Motion crawl was looked at but not used, because its hip stays at standing height so it floats about 90 cm; in stance the knees move back 0.49 to 0.50 inch per frame with 0.2 cm sideways, the hands 0.36 to 0.50 inch per frame with 1.5 cm sideways; the knees drag forward in the swing instead of lifting; not tested in Second Life)
- [x] Choose the current outfit in the AO menu (step 1) and the outfit prim (step 2). The project owner wrote on 3 Dec 2026 23:01 Oslo: «Antrekk prim har vi testet», so the outfit prim counts as done. The prim itself is not in this repository (the owner and the AO are worked on together outside it), so only step 1 has a pull request. Note: step 1 is built in pull request 588 (Setup > Outfit: choose, New outfit with a typed name, Remove; at most 9 outfits; names kept in `ao:outfits`); step 2 is not started
- [x] Do not set hover while sitting on an object (suggestion, test in Second Life). Built in pull request 589: no `@adjustheight` while `llGetAgentInfo` says `AGENT_ON_OBJECT`, the pose's hover again within 2 s after standing up (`LEAVE_HOVER_ON_OBJECT` and `POLL` at the top of the script); sandbox only
- [x] Check worn restraints before the AO starts its ground sit animation (owner 28 Nov 19:09). Built in pull request 590: the names of the worn attachments (`llGetAttachedList`) are checked against `RESTRAINT_WORDS` (suggestion); with a match the AO only sends `@sitground=force` and says so, without its own animation, hover or crawl; `RESTRAINT_CHECK` turns it off. A restraint whose name has none of the words is not found; sandbox only
- [x] Build one pose first (Kne), then the ten (Stand, Bundle, Kne, Kneel up, TT Bow, Doggie, Belly, Lay, Crawl, Reset), the neck layer and transitions. Note: Kne is built in pull request 591 (two variants in `examples/ao/`, measured with `measure_clearance`, `check_balance` and `suggest_hover`, start hover -0.3 cm). The project owner said "start ao" on 3 Dec 2026 23:02 Oslo and "bruk all kunnskap du har nå", so the rest is built without waiting for the Kne verdict; Kne is not changed. Stand, Bundle, Kneel up, TT Bow, Doggie, Belly, Lay and Crawl are built in `examples/ao/` (a `.anim` and a `.dingle` each; the names are my reading of the old HUD's names), each measured on every frame with `measure_clearance` (nothing through the floor, no body part through another by more than 0.8 cm, which is the upper arm against the back in Kneel up), `check_balance` and `suggest_hover`, and `check_animation` has no error or warning. The neck layer `Neck` (priority 5, only neck and head) is built, and the AO script plays it on Doggie, Belly and Crawl (`NECK_POSES`). Start hovers in `BASE` are the measured ones. Transitions: every animation eases in and out for 0.3 s, Crawl has the hip height of Crawl walk (23.0 inches), Doggie differs from Crawl by 4.6 inches in a hand only, and the AO already stands up before it crawls; the other floor poses move between each other by the ease, not by a made transition. Nothing is tested in Second Life.

### No longer planned

Replaced by the slider + Save decision (owner 28 Nov 20:31), so the hover is the owner's own hand value and PinglyMotion only gives the start value:

- Phase 0 (body XML and 10-pose heights measured in Second Life by the owner). Already optional; not needed.
- Phase 3, calibrate once on Aditi with measuring grids. Not needed.
- Phase 6, HUD script that reads hover from a notecard (solution A). Replaced by the linkset.
- "Ensure floor poses do not use Standing state": covered by ground sit per pose.

### Not tested (open questions)

- Whether hover works, and gives the same height, while sitting on the ground (the viewer applies hover through another code path in ground sit; read in code only).
- Real Restraint also writes `@adjustheight`; the last writer wins. It can be turned off in its Offset menu.
- Crawl and sit one after the other has never been tried in Second Life with Aurora. The owner: «Men aldri med flere anim etter hverandre». Aurora plays what PinglyMotion sends; PinglyMotion plays one animation at a time. A sequence (sit, crawl, sit) in PinglyMotion is only an idea (`docs/IDEAS.md`, "reusable motion sequences"), not approved.
- `MIN_HOVER_Z` / `MAX_HOVER_Z` limits, and how often hover can be sent to the sim.

## Background

Goal: Pingle gets a new AO (pose HUD) built from animations made in PinglyMotion. The machine does as much of the checking as it can; the project owner only looks at finished proposals and answers briefly. The owner's method: say what is wrong in one sentence; choose A or B; "too high" or "too low" adjusts the hover, not the animation; answers are remembered for next time.

### Today's HUD (before PinglyMotion)

- 10 buttons: Stand, Bundle, Kne, Kneel up, TT Bow, Doggie, Belly, Lay, Crawl, Reset. Each pose replaces Standing and Turning so nothing jumps when turning. Walking is `walk1` for all poses. Crawling swaps stand/walk/run for puppy animations. `neck_0` plays on top of 6 of the poses (own layer).
- Height is set with RLVa `@adjustheight:<cm>=force`. The values were found by hand with measuring grids: Stand −1.9, Bundle 4.3, Kne 2.5, Kneel up −21, TT Bow −9.5, Doggie −14.5, Belly −7.5, Lay −9, Crawl −11, Reset 0.
- Most of the animations are bought and no-transfer, so they cannot be opened in PinglyMotion. The new AO must be built from our own animations.
- Known weakness: the hover stays when walking (the new design crawls instead, see Design). From Kneel up (−21) one walks 21 cm into the floor if `walk1` is a normal walk.

### The body

- Body: eBody Reborn. The shape is saved as XML (Develop > Avatar > Character Tests > Appearance to XML), with the calculated skeleton, all 26 collision volumes, joint offsets (only the fingers, from one mesh) and `joint_rig_info` (see WP-02 background). Hover in the shape is 0. The shoe values are heel 1.0 and platform 0.98 and probably lift the skeleton; not calculated.
- Mesh bodies: the old body is hidden with alpha; the mesh is fitted mesh that follows the collision volumes, so the sliders shape it. It is normal for the mesh to stick out past the volumes. Heels are a foot posture in the mesh (flat, low, medium, high) switched with the body HUD; the skeleton's foot stands flat.

### Hover and ground sit in Second Life

- Hover is only a visual lift or lowering; it does not change the position for physics. Others see it.
- Viewer code (Pinglestorm): hover is stored in `AvatarHoverOffsetZ`, set with `setHoverOffset` and sent to the sim; limited by `MIN_HOVER_Z` and `MAX_HOVER_Z` (values not checked). The region must allow hover (`avatarHoverHeightEnabled`).
- RLVa `@adjustheight` with one number takes centimetres divided by 100. It also takes three values, `@adjustheight:<ref>;<mult>;<offset>=force`, in metres (`rlvhelper.cpp`, around line 1113). The viewer then computes hover from the avatar's own pelvis-to-foot distance (`(ref − own pelvis-to-foot) × mult + offset`), so the shoe height is taken into account. The project owner confirmed on 28 Nov 2026 (20:46 Oslo) that this works in Firestorm. Not used in today's HUD, but it can make hover independent of the shape and the shoes.
- Ground sit: the animation `SIT_GROUND_CONSTRAINED` plays. Read in the viewer code (not tested): ground sit does not lower the avatar by itself, and hover is applied through another code path than when standing, so the same value need not give the same height. While it plays, the body does not turn after the camera in mouselook (`AGENT_NO_ROTATE_ANIMS`). Earlier text here said Second Life lowers the avatar by itself; the code does not support that (see the research report, section 6). Today's HUD uses the Standing state for all floor poses, so SL thinks Pingle stands and hover must take the whole difference (up to −21 cm).
- Firestorm's built-in AO (`aoengine.cpp`) knows ground sit as its own state but has no hover per animation. HUDs exist that switch hover automatically between stand, sit and ground sit; none finds the right value per animation by itself.

Three ways to solve height:

| | How | Advantage | Drawback |
|---|---|---|---|
| A | As today: HUD + RLVa `@adjustheight` per button | Works now, everyone sees it | RLVa must be on. Numbers found by hand. Hover stays when walking. |
| B | Use the ground sit state for floor poses (override sit_ground with Pingle's poses) | Body does not turn after the camera in mouselook | Cannot walk while sitting on the ground, so the AO leaves ground sit and crawls (see Design). Must be tested. |
| C | Pinglestorm: hover per animation in the viewer, set from a table when a known animation starts on one's own avatar | No script, works with all AOs, right also when walking | Only the owner needs Pinglestorm (others see the hover since it goes to the sim). Needs a Windows build and a table. Not checked how often hover can be sent. |

Chosen: B, ground sit, as a setting per pose (owner 28 Nov and 29 Nov, see Design), with hover per outfit from the slider + Save. A was today's HUD. C (Pinglestorm) is not chosen.

### What the machine can and cannot check

Can: contact with the floor (knees, buttocks, belly, hands) and hover from the lowest point; body parts through each other with two limits (blue/yellow, see WP-02); balance (centre of mass over knees or feet); loop, priority, transitions; whether the pose is what was asked (checked with numbers, not pictures).
Cannot: whether a pose looks natural and pretty (the project owner looks once); whether the numbers match the body in Second Life (the owner sets the final hover with the slider + Save).

### Phases (all in this package; tools come from WP-02)

- First real test with one pose (Kne). The AI makes variants, the machine discards those that fail, the owner gets 1–2 with a start hover. Passed if the owner says "ok" within three rounds.
- The rest of the poses, the crawl, the neck layer and transitions; export `.anim` + start hover per pose.
- New AO script: ground sit per pose, crawl when walking, slider + Save per outfit in the linkset.

The old phases 0, 3 and 6 are no longer planned (see Tasks).

Other open questions: how much the shoe values lift the skeleton; whether `joint_rig_info` with only the body gives usable thigh and leg thickness.

Sources: wiki.secondlife.com/wiki/Hover_Height; wiki.secondlife.com/wiki/Mesh/Rigging_Fitted_Mesh; Second Life knowledge base "Buying clothing that fits your avatar"; Marketplace listings Best Hover Height HUD, Dynamic Hover Height, Ground Sit Offset Corrector; Second Life forum archive on ground sit and hip height; source code of secondlife/viewer (`llskinningutil.cpp`, `llvoavatar.cpp`) and Pinglestorm (`llvoavatarself.cpp`, `rlvhandler.cpp`, `rlvhelper.cpp`, `aoengine.cpp`).

Report with the measured numbers, worked examples and what Real Restraint does for height: [docs/research/HOVER_AND_POSE_HEIGHT.md](../research/HOVER_AND_POSE_HEIGHT.md).
