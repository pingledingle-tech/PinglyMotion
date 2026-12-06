ID: WP-16
Title: Text to Motion on the User's Own PC: Combine Clips, Better Search, a Recipe
Status: done
Owner-approved: yes
Priority: 1
Reason: The project owner approved the plan "text to motion v2" on 4 Dec 2026 09:34 Oslo: «ok lag den, den kommer først av all» (make it, it comes first of all). Steps 1 to 3 of the plan only: a user types for example "sits and waves" and gets a draft Second Life animation from the clips of the library, on their own PC, at no cost. Builds on the text-to-motion bridge `import_motion` (WP-02 task F1). A model on a rented machine (Kimodo, step 4 of the plan) is not approved and stays out (it costs money). Gain: a sentence becomes a first draft made from real motion capture, which the user or the AI finishes in PinglyMotion.

## Tasks

- [x] 1. New control command `combine_motion`: the whole body from one clip (base) and chosen body parts (arms, left_arm, right_arm, hands, head, spine, legs) from another (top); both at 30 frames a second, start poses left out, the length of either clip or a number of seconds, the shorter clip repeats with a soft seam or holds; foot lock, in place, loop seam and start pose. Maths in `src/motioncombine.*`, tests in `tests/motioncombine` and `tests/tst_control.cpp`, fuzzed in `fuzz_retargetbvh` and `fuzz_control`, docs in `docs/CONTROL.md`.
- [x] 2. Better search: `find_reference` with `sentence` splits a sentence into phrases ("sits" + "waves"), reads them through a word list in English and Norwegian (actions, moods, places, left and right), ranks the clips of each phrase (clear licence first), finds a clip with every action and suggests `load_reference` or `combine_motion`. Maths in `src/motionsearch.*`; the fixed test set of 20 sentences is `tests/motionsearch/sentences.json` (tests in `tests/motionsearch` and `tests/tst_control.cpp`).
- [x] 3. A recipe in `docs/ASSISTANT_GUIDE.md` (step 3a of the work rhythm and Recipe E "sits and waves", run against the real program by `tests/assistant/recipes.py`): sentence, search, combine, foot lock, check, two variants. `tests/texttomotion` runs the recipe on the 20 sentences of `tests/motionsearch/sentences.json`: 40 drafts (two variants each), every one passes `check_animation` with no error. One optional look for the owner in `docs/testing/next-beta.md`.
- [x] 4. Face and hands from the sentence (owner «Kjør alt untatt lua tingene», 6 Dec 04:44): `find_reference` with `sentence` also reads face words (smiles, laughs, winks, sleeps, happy, sad, surprised; smiler, ler, blunker, glad, trist, overrasket) and hand words (thumbs up, fist, okay sign; tommel opp, knyttet neve, ok-tegn; a wave opens the hand, pointing points) and answers `extras`: `set_face` and `set_hand` on frame 2. Maths in `src/motionsearch.*` (`faceWords`, `handSteps`), tests in `tests/motionsearch` and `tests/tst_control.cpp`.
- [x] 5. The AI guide in plain Norwegian (same approval): `docs/ASSISTANT_GUIDE.md` tells the AI to answer in the user's language and has a Norwegian word list from the Norwegian manual (section 6, "Norwegian users"); the MCP server's start text says the same. Commands stay English.

## Limits

- Only clips in the library (and files the user already has) can be combined: a motion that no clip has cannot be made this way.
- Only CC0 and CC BY clips go into examples and tests (Mesh2Motion CC0 in the library). CMU clips have an unclear licence for sold work and are never used in examples; the answer always carries the licence and credit of both clips.
- How the motion looks cannot be judged by the tests: one optional point for the owner goes into `docs/testing/next-beta.md`.
- No model is built into the program and no key; nothing is sent anywhere.
