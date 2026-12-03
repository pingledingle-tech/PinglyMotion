ID: WP-12
Title: Foot Lock on Import and on Open Animations
Status: done
Owner-approved: yes
Priority: 12
Reason: Idea 2 of the parked list (foot lock on import), merged on 3 Dec 2026 (pull request "Foot lock in the import window and Edit > Keep the feet still"). The project owner started it on 3 Dec 2026 19:05 Oslo («1 og 2 start»). The foot lock function itself (`src/footlock.*`) and the `foot_lock` choice of the `import_motion` control command were already built and tested; this package puts it in the program's own windows.

## Tasks

- [x] 1. The import window for BVH and glTF (File > Import BVH from another skeleton, File > Import glTF animation) gets the choice **Keep the feet on the floor** with the other clean-up choices: off by default, remembered between imports like them, run after smoothing and before **Keep it in one place** (the order of `src/footlock.h` and `import_motion`), with the joint limits of `SL.lim`.
- [x] 2. **Edit > Keep the feet still** runs the same foot lock on the animation that is open (an imported clip, a library clip, a saved `.dingle`), as one step that Undo takes back. Only the thighs, knees and ankles change, and only around the frames where a foot stands on the floor; keys outside that stretch stay as they were. The status line says how many foot contacts were held, or that none were found.
- [x] 3. Automatic tests: the choice in `tests/importoptions` and `tests/retargetdialog`, the key changes for an open animation in `tests/footlock`, the menu item and the mockup in `tests/menutexts`. Owner test steps (how it looks) in `docs/testing/next-beta.md`.

## Limits

- A foot counts as planted when its ankle is within 2 inches of the lowest ankle of the clip and moves slower than 0.2 m a second for at least 3 frames (`src/footlock.h`). A foot that slides on purpose (a dance slide) is held too: switch the choice off, or press Undo.
- A walk that stays in one place slides its planted foot back on purpose (Second Life moves the avatar forward); the lock holds it only where the hip itself does not travel.
- Nothing here is tested in Second Life.
