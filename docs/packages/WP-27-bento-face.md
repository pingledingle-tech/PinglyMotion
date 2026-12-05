ID: WP-27
Title: Bento Face in the Animations (ready-made expressions on the face joints)
Status: active
Owner-approved: yes
Priority: 27
Reason: The parked line "Bento face joints support" in PARKED.md. The project owner picked it on 5 Dec 2026 07:36 Oslo («5 og 1»; item 1 of the parked list the job chat showed). Gain: a face that follows the animation in time, which a head HUD cannot do: a smile on the frame where the wave starts, a blink, a look to the side, eyes closed in a sleep pose, a surprised face in a jump. Saved in the BVH and `.anim` like every other joint, so it plays in Second Life on Bento heads that use the standard face joints.

## How it works

The Second Life face joints are levers: each turns around its own point, and the skin on it swings with it (the lip corner bone runs from the middle of the mouth to the corner, so a turn around the forward axis lifts the corner). PinglyMotion only turns them (no joint positions), as for every other joint. The angles of each expression were chosen by measuring, in the tests, how the skin of the program's own bodies (Ruth2 v4 and Max) moves when each face joint turns, so they are not guessed. Every angle stays inside the joint limits of `bin/data/SL.lim`.

The face is split into four parts that can be combined: **mouth**, **eyes** (the lids), **brows** and **look** (where the eyes point). An expression sets every joint of its parts and leaves the other parts as they are, so "Smile" and "Eyes closed" can stand on the same frame. A whole-face mood (Happy, Sad, Angry, Surprised, Neutral) sets mouth, eyes and brows at once. A strength from 0 to 100 turns each joint that share of the way, as the Hands tab's finger sliders do.

## Tasks

- [ ] 1. Part 1, the expressions and the AI command (no window change): `src/facepose.*` holds the expressions (mouth: Smile, Big smile, Frown, Open, Shout, Pout, Neutral mouth; eyes: Eyes closed, Half closed, Wide eyes, Squint, Wink left, Wink right, Eyes open; brows: Brows raised, Angry brows, Sad brows, Brows neutral; look: Look left, Look right, Look up, Look down, Look ahead; moods: Happy, Sad, Angry, Surprised, Neutral), the strength, the copy rule for the other side (Y and Z turned round, as Mirror does) and reading an expression back from a frame. The control command `set_face` (`src/controlapiface.cpp`) makes the keys and answers what the face shows now; `tools/mcp/commands.json`, `docs/CONTROL.md` and the assistant guide. Tests (`tests/facepose`): every joint is in the skeleton and inside its limits, left and right are mirror images, strength and reading back, and on the Ruth2 and Max skin that Smile lifts both lip corners, Frown lowers them, Open lowers the chin, Eyes closed lowers the upper lids, Wink left moves only the left lid, Brows raised lifts the brows, Angry brows pull the inner brows down and together, and Look left turns both eyes to the figure's left. Control tests and a fuzz corpus entry for the new command.
- [ ] 2. Part 2, the Face tab in the program: the Joints panel's Face tab gets the expressions as tiles (one Tab stop, arrows move, Enter or Space picks), grouped by part, a **Strength** slider, a line that says what the face shows ("Mouth: Smile, 60 percent"), and **Reset face**; the joint list stays below it. Built from the Hands tab's pattern (`src/handstab.*`), with the mockup updated first, automatic tests for the texts, keyboard and keys made, and the manual chapter in every language. Owner beta step: how the expressions look on the figure.
- [ ] 3. Part 3, the face over time: **Blink** (open, closed, open over a few frames, or every few seconds over a frame range, with a little random spread so it looks alive) and **Look at the camera / at a point** for a range of frames; as a button in the Face tab and as words in `set_face`. `describe_pose` and `describe_motion` name the face's expression per frame, so the assistant can read an animation's face.

## Limits

- Bento heads are weighted differently by each maker (the note of 28 Nov 2026: "ansiktsledd ulike per hode"). The same angles give a stronger or weaker expression on each head, and a head whose maker moves its face joints with positions instead of turns may show little. The strength is there to tune it. Only Second Life can show how it looks on the owner's own head (part 2 adds the beta step).
- A head's own expression HUD may play its own face animation with a higher priority; then the HUD's face wins in Second Life, as with any animation of lower priority.
- No lip-sync, no tongue out and no joint positions (Second Life's BVH upload of face joint positions is not used by PinglyMotion).
