ID: WP-21
Title: Joints On and Off in Aurora (work on one limb while the rest plays)
Status: active
Owner-approved: yes
Priority: 21
Reason: Idea 6 of the ranked list in PARKED.md ("Joints on and off"). The project owner approved it on 5 Dec 2026 01:28 Oslo («Ta 1, 2 3, 4, 6 8»; item 6 of that list). Gain: while the live link to Aurora is on, you work on one arm in PinglyMotion and the animation that plays on your avatar in Aurora (a dance, an AO pose) keeps moving the rest of the body.

## Tasks

- [x] 1. Leave chosen joints out of what goes to Aurora, without a window (`src/aurorajoints.*`): the `pose` message drops their rotations (and the hip offset when the Avatar Position is off); the `pose-bvh` pose and the whole animation of `anim` keep them still in every frame, so Aurora counts them as not animated. Exact tests in `tests/aurorajoints`.
- [x] 2. In the program: while the live link is on, the Selected joint panel shows a section **On your avatar in Aurora** with the switch **Show this joint in Aurora**, **Only this limb** (this joint and the joints below it) and **All joints in Aurora**, and a line that counts the joints left to Aurora. Joints that are off say "(off in Aurora)" in the Joints list, with a line in the tooltip. Automatic tests for the section, its texts, the reasons, the keyboard and the wiring (`tests/selectedjoint`); the real window's wiring in `tests/mainwindow`; the mockup gets the section; manual chapter 12 in every language; owner beta step (how it looks in Aurora).

## Limits

- The choice lasts until PinglyMotion closes, like the live link itself; it is not saved in the file and changes nothing in Save or Export.
- What Aurora does with a joint that is not sent is Aurora's part (our fork, `docs/AURORA_LINK.md`): PinglyMotion only leaves it out. Nothing here is tested in Aurora or in Second Life by the automatic tests.
