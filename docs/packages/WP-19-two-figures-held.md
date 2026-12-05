ID: WP-19
Title: Two Figures Held Together (a hand locked to the other figure)
Status: done
Owner-approved: yes
Priority: 19
Reason: Idea 4 of the ranked list in PARKED.md ("Two figures anchored together"). The project owner approved it on 5 Dec 2026 01:28 Oslo («Ta 1, 2 3, 4, 6 8»; item 3 of that list was "two figures attached"). Gain: hug, couple and dance poses fit even when the two bodies have different shapes, because one figure's hand follows a joint of the other figure frame by frame.

## Tasks

- [x] 1. The hold itself, without a window (`src/figurehold.*`): one figure's left or right hand is held on a joint of the other figure (on the joint, or at the spot where the hand is in one chosen frame, which then moves and turns with that joint). For every frame of the chosen stretch the upper arm and the forearm bend with an exact two-bone solve so the wrist reaches the spot; the elbow stays in the plane it had, the hand keeps its own turn in the world, and every angle stays inside the joint limits of `SL.lim`. The hold blends in and out over a few frames at the ends of the stretch. Both figures' places in the scene (side by side, avatar scale, standing height) count. A spot out of reach is followed as far as the arm is long, and the number of such frames is reported. On an open animation it changes only the arm of the held hand, only around the stretch, as one Undo step (the same key merge as Edit > Keep the feet still). Exact tests in `tests/figurehold`. The two-bone solve is shared with foot lock (`src/twobone.*`).
- [x] 2. In the program, Expert mode with two figures: **Edit > Hold a hand on the other figure...** opens a small window: which hand (left or right), which joint of the other figure (hand, forearm, upper arm, shoulder, chest, neck, head, hip and the legs), on the joint or where the hand is now, and the frames (all, or from and to). Greyed with a reason when the scene has one figure, in Beginner mode, or while playing. The status line says how many frames were held and how many were out of reach. Automatic tests for the menu item, the reasons, the window and its wiring (`tests/figurehold`, `tests/menutexts`); the mockup gets the item; manual (all languages) and owner beta steps (how it looks).

## Limits

- The hold is written into the keys of the active figure. When the other figure changes afterwards, run it again (or press Undo first).
- Only the arm moves (upper arm, forearm, hand turn kept); the collar, the chest and the hip do not bend to reach further. When the other figure is too far away, move the figures closer or lift the figure's hip first.
- The two figures play their frames side by side from frame 1, as the 3D view shows them; a frame after the other figure's last frame holds on to its last frame.
- In Second Life each avatar plays its own animation, and the two avatars stand where the furniture or pose ball puts them. The hold fits only when they stand as they stand in the 3D view (side by side, 0.9 m apart, or as placed by the sit target). Nothing here is tested in Second Life.
