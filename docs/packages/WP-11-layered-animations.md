ID: WP-11
Title: Layered Animations (a small motion on top of a dance)
Status: done
Owner-approved: yes
Priority: 11
Reason: Idea 1 of the ranked list in PARKED.md (3 Dec 2026). The project owner said «1 og 2 start» on 3 Dec 2026 19:05 Oslo, which started this idea (layered animations) and idea 2 (foot lock on import, WP-12).

## Tasks

- [x] 1. Which joints an animation moves (a key away from frame 1, the reference pose Second Life does not play) and the texts, in one place without a window (`src/animlayer.*`), with exact tests (`tests/animlayer`).
- [x] 2. File > **Preview on top of a dance...**: pick a `.dingle`, BVH, `.avm` or Second Life `.anim` file; the 3D view then draws your animation on top of it, as Second Life plays two animations together: every joint you move comes from your animation, every other joint (and the hip position, when you do not move it) from the dance, which plays along with your frames and starts again when it is shorter. **Stop the dance preview** turns it off; both items are greyed with a reason when they cannot be used. The preview ends by itself when your animation is closed or replaced. The dance is not opened, not in the timeline and never changed.
- [x] 3. Export for Second Life (.anim): the box **Only the joints this animation moves (a layer)** leaves out every joint you did not move, the hip too, so the dance keeps them in Second Life; it raises the priority to 5 (higher than most dances, which use 3 or 4) and says which joints it writes. It starts ticked while a dance plays under the animation.
- [x] 4. For an AI: `export_anim` takes `layer` (priority 5 unless given), and the new command `dance_preview` puts a dance under the open animation (or `off`), answering which joints the animation puts on top.

## Limits

- Second Life does not add a layer to the dance: a joint the layer moves gets the layer's rotation instead of the dance's (that is how Second Life plays it too). A hip sway is the hip's whole turn, not a turn added to the dance's.
- The preview follows your animation's frames. A dance longer than your animation shows only its first part; in Second Life the two run on their own and loop separately.
- Equal priorities: in Second Life the animation started last wins the joint. The preview always shows your animation on top.
- Nothing here is tested in Second Life; how it looks is on the owner's optional test list.
