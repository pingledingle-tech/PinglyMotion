ID: WP-32
Title: Posing Animesh (the live link drives a selected Animesh object)
Status: done
Owner-approved: yes
Priority: 32
Reason: Done: the project owner said OK on 10 Dec 2026 (tasks 1 to 4 built; the optional Second Life check is in next-beta.md). Parked idea 9 ([PARKED.md](PARKED.md), [IDEAS.md](../IDEAS.md)). The project owner started it on 5 Dec 2026 10:12 Oslo («Start 1, 2, 3, 4, 5»; item 5 was Animesh posing, video to animation and the shared pose library). Gain: people who make Animesh creatures, pets and NPCs see their animation on the Animesh object in Aurora while they edit, and get a ready script that plays it. The project owner started it again on 9 Dec 2026 15:57 Oslo («2 start den»); tasks 1 and 2 merged in pull request 845; task 4 in pull request 849, task 3 in the fork's branch `feat/livemesh-pose-target` (a draft pull request in the fork only).

## Tasks

- [x] 1. An LSL template for Animesh in `examples/animesh/`: an Animesh object plays the animations in its contents (`llStartObjectAnimation`), on touch or in a loop, with a short guide. Checked and run with pinglyscript (`check`, and `run` with a test file); a pass is a result in the sandbox, not in Second Life.
- [x] 2. Script Lab and pinglyscript know the Animesh calls (`llStartObjectAnimation`, `llStopObjectAnimation`, `llGetObjectAnimationNames`) well enough to run the template: the object's animations are listed in the log and the web figure can show them.
- [x] 3. In our own Aurora fork (never sent to the Aurora team without the owner's say): the live link can pose a selected Animesh object instead of the avatar, shown only on the user's own screen, like the avatar preview today.
- [x] 4. In the program: the Aurora link panel gets a target choice ("My avatar" / "Selected Animesh"), with automated tests; an optional owner test in Second Life goes on `docs/testing/next-beta.md`.

## Estimate

4 to 6 pull requests, about 10 to 15 hours. Parts 1 and 2 with the standard model; part 3 (viewer C++ in the fork) with the strong model.

## Risks

- **Viewer side:** an Animesh object is a different kind of avatar inside the viewer; driving it locally may need more fork code than the avatar preview did. Part 3 starts with a short look at the viewer source and stops with a report if it is too big.
- **Testing:** only the owner can see it in Second Life; automated tests cover the program side.
- **Fewer users** than avatar animation, so the parts are kept small.

## Not built

- Nothing is sent to the Aurora team, and no pull request or issue is opened there, unless the project owner says so (Aurora rules, project memory).
- The live preview never changes what other people see in Second Life.
- No Animesh rigging or mesh making; only posing and playing animations.
