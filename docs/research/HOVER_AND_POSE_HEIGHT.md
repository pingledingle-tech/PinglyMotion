# Hover and pose height in Second Life: what was measured and what is known

Status: report, 28 Nov 2026. Written for WP-04 (Pingle AO). No code changed.

Marking used below: MEASURED = measured by the project owner or by the program. KNOWN = stated in a source (code, wiki, blog, repo). ASSUMED = reasonable, not checked.

## 1. Short conclusion

1. The project owner has already measured hover per pose by hand against measuring grids in Second Life. Those numbers are the reference ("facit") for everything else.
2. A machine can suggest hover from the avatar shape XML saved while a pose plays. For a pose that lies flat it came within about 1 cm of the owner's number. For kneeling poses it was off by 2 to 4 cm. It is a good first guess, not a replacement for the owner's fine-tuning ("too high" or "too low").
3. The numbers only hold for the outfit and shoes worn when the XML was saved.
4. Marine Kelley's Real Restraint "Anim plugin" already does automatic height adjustment with `@adjustheight`, including shoe height, per animation, back to zero when standing, plus a user modifier on top. That is a working precedent for what WP-04 plans (hover table per animation).
5. Turning around while kneeling in mouselook is explained by the viewer code (section 6, read in code, not tested): the body only stops following the camera while a ground sit animation plays. Real Restraint's plugin and the owner's HUD both write hover with `@adjustheight`, so the last writer wins.
6. Not found anywhere: the animation priority and joints used by the owner's restraints, and anything about "sublimator".

## 2. The problem

Hover is a visual lift or lowering of the avatar. Other people see it, but it does not change physics. A pose made for one height floats or sinks on another avatar, and each pose needs its own hover. The owner's current HUD ("Hoover AO", 10 buttons) sets hover per pose with RLVa `@adjustheight`. Floor poses use the Standing state, so the viewer treats the avatar as standing: hover must carry the whole height difference (up to -21 cm), and in mouselook the body follows the camera (section 6). Hover also stays when walking out of a kneeling pose. The solution options A, B and C (HUD plus RLVa, ground sit state, viewer sets hover per animation) are described in `docs/packages/WP-04-pingle-ao.md`.

## 3. The owner's measured numbers (MEASURED, by hand)

Found by adjusting against a measuring grid (centimetres, behind the avatar) until it looked right. Accuracy is about 1 cm (ASSUMED from the method). Hover in the saved shape is 0, so these values come only from the HUD.

| Pose | Hover (cm) |
|---|---|
| Stand | -1.9 |
| Bundle | 4.3 |
| Kne | 2.5 |
| Kneel up | -21 |
| TT Bow | -9.5 |
| Doggie | -14.5 |
| Belly | -7.5 |
| Lay | -9 |
| Crawl | -11 |
| Reset | 0 |

The HUD sets each value with `@adjustheight:<cm>=force`. Each pose also replaces Standing and both Turning animations so nothing jumps when turning, and `walk1` is used for walking in all poses.

## 4. Machine measurement from the shape XML

### Method

1. In the viewer: Develop > Avatar > Character Tests > Appearance to XML, saved while the pose plays, with hover 0 and the AO off.
2. The file holds, per bone, a box around the mesh points that bone controls (`joint_rig_info`). `min` and `max` are in rest pose. `tmin` and `tmax` are the same box in the current pose, measured from the avatar root. Only points where the bone has more than 20 % weight count, and everything worn counts (clothes, hair, shoes). KNOWN, from the viewer source (`llskinningutil.cpp`, `llvoavatar.cpp`).
3. The lowest `tmin` height over the relevant bones is the lowest point of the avatar in that pose.
4. The ground level is taken from the Stand pose: the lowest point in Stand, lowered by the owner's own Stand hover of 1.9 cm (ASSUMED: that the owner's Stand value is the floor).
5. Suggested hover = ground level minus lowest point in the pose.

### Repeatability (MEASURED)

The same pose saved again gave exactly the same numbers. Stand was saved twice, Kne twice and Lay three times; all saves were identical, and the shape values were identical in all files. A file saved while standing and another saved while kneeling differ clearly. So the XML does contain the pose, and the numbers can be used to compare variants.

### Example 1: Lay (lying flat)

Lowest point in Lay, measured from the avatar root: -1.141 m (a hand). Stand foot: -1.217 m, so the floor is 1.9 cm lower: -1.236 m.

Suggested hover = -1.236 - (-1.141) = -0.095 m, that is -9.5 cm. The owner's value is -9. Difference 0.5 cm.

### Example 2: Kne (kneeling)

The result depends on which body parts are said to touch the floor.

| Contact set | Lowest point (m) | Suggested hover (cm) | Owner (cm) |
|---|---|---|---|
| Whole avatar (the feet are lowest) | -1.360 | +12.4 | +2.5 |
| Knees and lower legs only | -1.209 | -2.7 | +2.5 |
| Thighs, knees and lower legs | -1.283 | +4.7 | +2.5 |

The last row is about 2 cm too high. The feet must not be counted: in a kneeling pose the boots point backwards and are not what touches the floor.

### Example 3: Kneel up

| Contact set | Lowest point (m) | Suggested hover (cm) | Owner (cm) |
|---|---|---|---|
| Whole avatar (the feet are lowest) | -1.117 | -11.9 | -21 |
| Knees and lower legs only | -0.962 | -27.4 | -21 |
| Thighs, knees and lower legs | -0.988 | -24.8 | -21 |

The last row is about 4 cm too low.

### Summary of the comparison

| Pose | Machine (cm) | Owner (cm) | Difference |
|---|---|---|---|
| Lay | -9.5 | -9 | 0.5 |
| Kne | +4.7 | +2.5 | +2.2 |
| Kneel up | -24.8 | -21 | -3.8 |

### What limits the accuracy

- The boxes are not the skin. A knee box is larger or smaller than the real knee.
- The result holds only for the outfit and shoes worn when the XML was saved (the owner pointed this out: it depends entirely on the clothes). Another outfit needs new files. Part of the 2 to 4 cm error for the kneeling poses probably comes from the full outfit and boots, because the plan was to save the files with only body and head on.
- Which parts touch the floor must be stated per pose type (lying: any; kneeling: thighs, knees and lower legs; standing: feet).
- Looped animations are a snapshot at one moment of the loop (ASSUMED; identical repeats suggest it is stable).
- The ground level rests on the assumption in step 4.

### Ideas that were dropped

- Reading the foot height with a script on an attached object: animations are played in the viewer and not on the server, so a script probably cannot see the animated position (ASSUMED, not tested).

## 5. How Marine Kelley's Real Restraint does it (KNOWN, from her blog)

Marine Kelley is the creator of Real Restraint and of RestrainedLove (RLV). Her tutorial "RR Tutorial : Anim plugin v2" (8 Nov 2012, https://realrestraint.blogspot.com/2012/11/rr-tutorial-anim-plugin-v2.html) describes automatic height adjustment in her restraints. Short quotes:

- The plugin can "automatically adjust your height, thanks to Henri Beauchamp's work on the "@adjustheight" command in the RLV".
- Why: she designs her animations with her own shape, "which means that if you are significantly smaller than me you will sink into the ground if you are in a hogtie, for example, unless you wear high heels". She cannot make a version per shape: "There are over 300 animations in these ropes".
- What it does: "If the plugin detects you are using the RLV, and if the animation is meant to change your height, then it will adjust so you are as close to the ground as possible. It also takes the height of your shoes into account so high heels will not give the same offset than flatties."
- When: "The offset also changes every time the animation changes, which means it changes when you start moving and changes back when you stop. Finally, it is set back to zero once you're untied or switch to an animation that does not trigger the automatic offset feature such as standing animations."
- Limits: "It works pretty well but is not perfect, and it is not meant to decide for you the height that you prefer." So she added a custom modifier that is added every time. Her example: the plugin corrected by -0.09, she likes it 0.05 lower, and the total became -0.14 (-0.09 plus -0.05).
- Standing is left alone: "Since I am standing, my height does not matter when it comes to making my feet touch the floor. SL calculates it automatically, so the Z offset can stay at zero". The adjustment happens only when the animation changes.

The earlier post "RR Tutorial : Anim plugin" (27 Feb 2012, https://realrestraint.blogspot.com/2012/02/rr-tutorial-anim-plugin.html) shows that the restraints carry their own AO: notecards per lock with sections `[ Standing ]`, `[ Walking ]`, `[ Sitting ]`, `[ Sitting On Ground ]` and `[ LABEL ]`. She writes that the plugin "does not even work the same way (if it did, it would conflict with your regular AO)". Blending animations such as `:NF30` force the neck (N) and feet (F) into a position (0, 30 or 60 degrees). The post gives no animation priority numbers and says nothing about hover or about how a restraint overrides another AO.

What this means for WP-04 (ASSUMED, a design lesson): the same pattern fits our plan. One table with a hover value per animation and the state written on the line (stand or ground sit), set when the animation changes, back to zero in plain standing, a shoe-dependent part, and an owner modifier on top. It also confirms that a hover value computed by a program is a good start but not the final word.

A conflict to know about (INFERRED from the code, section 6, and from her post): the plugin calls `@adjustheight` by itself every time an animation changes and sets zero when standing. That writes the same hover value as the owner's HUD, so the plugin overwrites the HUD's hover and the HUD overwrites the plugin's, whoever writes last. In her post the Offset menu of the Anim HUD can "activate or deactivate the whole adjusting". When the owner's HUD, or later PinglyMotion's table, sets hover, the plugin's automatic adjustment should be switched off there.

## 6. Ground sit in the viewer code (read in code, not tested in Second Life)

Read in the Firestorm and Pinglestorm source on 28 Nov 2026. Marking: READ = read directly in the code; INFERRED = my reading of it.

- READ: ground sit is not a separate height mode. It is the animation `SIT_GROUND_CONSTRAINED` playing. The sit-down code in `llvoavatar.cpp` (`LLVOAvatar::sitDown(bool)`) is called when that animation starts and stops, and a comment in `llagent.cpp` says that viewers use this animation's status to decide whether the avatar is sitting. Walking to the ground and asking the server to sit goes through `LLAgent::sitDown()` and `finish_sit_on_ground()` in `llagent.cpp`.
- READ: the body is turned toward the camera by `updateOrientation()`, called from `updateRootPositionAndRotation()` in `llvoavatar.cpp`, but only if none of the animations in `AGENT_NO_ROTATE_ANIMS` is playing. That list (`llcharacter/llanimationstates.cpp`) holds exactly three: `SIT_GROUND`, `SIT_GROUND_CONSTRAINED` and `STANDUP`. In mouselook the body follows the camera extra closely.
- INFERRED: a kneeling pose played as a replacement for Standing (as the owner's HUD and AO do) is treated as standing, so the body turns with the camera in mouselook. The same kneel played while `SIT_GROUND_CONSTRAINED` is active does not turn. This matches the owner's observation that kneeling turned around in mouselook.
- READ: hover is applied through three different code paths in `updateRootPositionAndRotation()`: standing (added to the root position there), ground sit (added later in the same update, under the comment "Special handling for sitting on ground"), and sitting on an object (relative to the seat). INFERRED: the same hover value does not necessarily give the same visible height in stand and in ground sit. This fits the owner's observation that hover is wrong in Firestorm's own ground sit.
- READ: the root height itself is computed from pelvis-to-foot and body size (from the shape and shoes) in all these states. INFERRED: ground sit does not by itself add a lowering of the avatar; the lower height of a sitting pose comes from the animation. Earlier statements in the project (including `docs/packages/WP-04-pingle-ao.md`) that Second Life lowers the avatar by itself in ground sit are not supported by the code I read.
- READ: RLVa `@adjustheight` (`rlvhandler.cpp`, around line 2862; `rlvhelper.cpp`) writes the same `AvatarHoverOffsetZ` and calls `setHoverOffset`, as the hover slider and the owner's HUD do. INFERRED: whoever writes last wins; there is no layering of hover. `@getheightoffset` reads the current hover and `@sitground=force` exists.
- READ: Firestorm's own AO (`aoset.cpp`, `aoengine.cpp`) plays its ground sit slot against `SIT_GROUND_CONSTRAINED`, stops the Linden ground sit animation and plays its own over it.
- Not found in the code: the priority per joint of the ground sit animation (that is in the `.anim` file), and what the server does with the body direction while sitting on the ground (server code is not open).

## 7. Restraints and animation priority

- KNOWN: Second Life mixes animations joint by joint, and the highest priority wins for each joint. With equal priority the order can vary. A forum report says a restraint animation at priority 4 lost to an AO walk and that 5 or 6 helped (user report, not official). Source: https://wiki.secondlife.com/wiki/Animation_Priority and the forum threads linked there.
- KNOWN (repo): `.anim` export can carry priority per joint in the code (`options.jointPriority` in `src/animexport.cpp`) but the export dialog does not use it yet. That is WP-02 task C6.
- The owner's pose animations show these priorities in the viewer: Kne 3, Kneel up 2, Lay 2 (from screenshots).
- MEASURED (owner's observation, 28 Nov 2026): the avatar turning around while kneeling in mouselook has to do with ground sit, not with priority. Section 6 gives the reason read in the code: the body is turned toward the camera unless `SIT_GROUND`, `SIT_GROUND_CONSTRAINED` or `STANDUP` is playing, and a kneel played as a replacement for Standing is treated as standing (INFERRED, not tested in Second Life). Real Restraint's notecards have a separate `[ Sitting On Ground ]` section.
- Not found: the priority and joints of the owner's restraints, which restraint or state starts the turning, and anything about "sublimator".
- ASSUMED: if a restraint animation has a higher priority on hips and legs, it controls those joints. A possible way out is poses with higher priority on hips and legs and low priority on arms and hands.

## 8. Recommendations for WP-04

1. Use the owner's table (section 3) as the reference for the Standing state; ground sit poses need new numbers (section 9). Do not ask the owner to measure those poses again.
2. For new animations, let PinglyMotion suggest hover from the XML method with the contact set per pose type, and correct the suggestion against the owner's answers ("too high", "too low") in steps of 0.5 to 1 cm.
3. Store one table line per animation with its state (stand or ground sit), and let the player apply it when the animation changes, as Real Restraint does.
4. Record which outfit and shoes the XML was saved with.
5. Play floor poses while `SIT_GROUND_CONSTRAINED` is active (the owner's decision, section 9) and check in Second Life that the body no longer turns in mouselook.
6. Switch off the automatic height adjustment in Real Restraint's Offset menu when the HUD or PinglyMotion sets hover, so the two do not overwrite each other.
7. Measure the restraint priority in Second Life before choosing the priority of the AO poses.

## 9. Owner decision, 28 Nov 2026

The project owner decided: "AO må bruke ground sit" (the AO must use ground sit). Floor poses are therefore to be played in the ground sit state, not in the Standing state. This is option B in `docs/packages/WP-04-pingle-ao.md`. Reason given: the turning in mouselook is a ground sit matter. Section 6 explains why (the body only stops following the camera while a ground sit animation plays).

The owner adds (28 Nov 2026): with Firestorm's own ground sit function the behaviour is right, but then hover is wrong. So the AO and the animations must be made anew for ground sit. In plain words: the old animations were fitted to the Standing state and corrected by hover. In ground sit the old animations together with the old hover end up at the wrong height. The code (section 6) shows a likely reason: hover is applied through a different code path in ground sit than when standing, so the same value does not give the same height (INFERRED, not tested). New animations and new hover numbers are therefore needed for the ground sit state.

Consequences to check (KNOWN or ASSUMED, not yet tested):

- WP-04 lists as a drawback of B that one cannot walk or turn while sitting on the ground, and that Kne to walk is not possible. How the owner wants walking handled is not decided.
- The hover table needs a state on each line (stand or ground sit), and the numbers for ground sit poses must be measured with the ground sit animation playing, so the numbers in section 3 (measured in the Standing state) will change.
- Whether hover works while sitting on the ground is not checked.

## 10. Not checked

- Whether the owner's Stand value is exactly the floor.
- How much high heels lift the skeleton.
- Whether hover works while sitting on the ground.
- The viewer limits `MIN_HOVER_Z` and `MAX_HOVER_Z`.
- How often hover can be sent to the server.
- Whether the XML numbers change within a looping animation.
- Real Restraint's animation priorities, and "sublimator".
- Everything marked READ or INFERRED in section 6 comes from reading code; none of it is tested in Second Life.
- What the server does with the body direction while sitting on the ground.

## 11. Thanks

Thank you to Marine Kelley for Real Restraint and RestrainedLove, and for writing down openly how her Anim plugin handles height, animations and neck and feet blending. Thank you also to Henri Beauchamp, whose work on `@adjustheight` she credits and which the current HUD relies on. Her blog: https://realrestraint.blogspot.com. The page text quoted above was read from the owner's saved copies of the two posts. The address of the v2 post was checked on 28 Nov 2026 (title and date match).

## 12. Sources

- Owner measurements and HUD script (28 Nov 2026), and shape XML saved in the poses Stand, Kne, Kneel up and Lay (the files are private and not in the repository).
- `docs/packages/WP-04-pingle-ao.md`, `docs/packages/WP-02-ai-scriptlab-tools.md`.
- Marine Kelley, "RR Tutorial : Anim plugin v2" (8 Nov 2012) and "RR Tutorial : Anim plugin" (27 Feb 2012), https://realrestraint.blogspot.com.
- https://wiki.secondlife.com/wiki/Animation_Priority, and the forum threads https://community.secondlife.com/forums/topic/382080-priority-5-animation/ and https://community.secondlife.com/forums/topic/437067-animation-priority-documentation-not-quite-right/.
- Second Life viewer source (`llskinningutil.cpp`, `llvoavatar.cpp`).
- Firestorm and Pinglestorm source: `indra/newview/llagent.cpp`, `llvoavatar.cpp`, `aoengine.cpp`, `aoset.cpp`, `rlvhandler.cpp`, `rlvhelper.cpp`; `indra/llcharacter/llanimationstates.cpp` (`AGENT_NO_ROTATE_ANIMS`).
