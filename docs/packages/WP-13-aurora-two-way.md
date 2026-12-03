ID: WP-13
Title: Two-Way Aurora Link: Pose Back from Aurora and Whole Animations in Aurora
Status: running
Owner-approved: yes
Priority: 13
Reason: Ideas 3 and 8 of the parked list (freeze a pose from the playing avatar in Aurora, synchronised playback with Aurora). The project owner started both on 3 Dec 2026 19:55 Oslo («C, begge kan gi verdi når man tilpasser») and wants them in before the next signed beta («Nei, jeg vil ha den før beta så alt kommer med»). Gain: you adapt an animation to your own body and outfit in Aurora, and see the whole animation on your avatar at its real speed. It needs our own Aurora build (Aurora-Viewer-Fork); it is not an Aurora feature and the Aurora team has not approved it.

## Tasks

- [ ] 1. The Aurora fork (`pingledingle-tech/Aurora-Viewer-Fork`, own branch and pull request in the fork only) lists two new features on the live-pose connection: `pose-read` (`{"type":"pose-get"}` is answered with the pose the user made in Aurora's Poser, as the Poser's own BVH export writes it) and `anim` (`anim`, `anim-play`, `anim-stop`: a whole animation played on your own avatar as a local preview, by Aurora's clock). The export rule keeps creators' permissions: a captured animation of someone else never comes back, only the user's own changes on the rest skeleton.
- [ ] 2. **Edit > Take the pose from Aurora** puts that pose on the current frame of the open animation as keys, as one step that Undo takes back. Only joints that differ get a key; the Avatar Position follows the hip. It is greyed with the reason when no animation is open, while playing, on a locked first frame, when the live link is off, or when the Aurora build cannot send poses back.
- [ ] 3. **Start** with the live link on sends the whole animation once, and Aurora plays it with its loop from the same place; Stop stops it and the single poses take over again. An Aurora without `anim` keeps getting the single poses of each frame, as before.
- [ ] 4. Automatic tests: the link's messages and answers against a stand-in Aurora in `tests/tst_auroralink.cpp`, the pose reading and the keys in `tests/aurorapose`, the menu item, its reasons and the mockup in `tests/menutexts`; the fork's own tests for its side. How it looks on the avatar goes to `docs/testing/next-beta.md` as optional owner tests.

## Limits

- Needs the fork's branch `feat/livemesh-pose-read-anim` built on the owner's PC; nothing is sent to the real Aurora project.
- The Poser in Aurora closes when an animation starts playing there (Aurora holds the avatar still while the Poser edits). Take the pose back before you press Start.
- PinglyMotion leads: Start, Stop and the place to start from go to Aurora; pressing play or pause in Aurora does not come back to PinglyMotion.
- An animation longer than 60 seconds is refused by Aurora, as by Second Life.
- Nothing here is tested in Second Life or in Aurora on a real avatar yet.
