# Firestorm files

`avatar_skeleton.xml` is copied unchanged from the Firestorm viewer:
https://github.com/FirestormViewer/phoenix-firestorm/blob/master/indra/newview/character/avatar_skeleton.xml
(commit 6759a401ee7ca65e6a39c00180b9808b7b823fa7)

Copyright Linden Research, Inc. and the Firestorm project. Licensed under the
GNU Lesser General Public License version 2.1. Section 3 of that licence allows
it to be used under the GNU GPL, which PinglyMotion uses.

## LSL questions for Second Life (WP-08, part 5)

`lsl_questions.lsl` is a small script you paste into a box in Second Life. It asks LSL small questions (how a float becomes text, what an integer does when it overflows, how a string function cuts, how long `llSleep` and `llDialog` wait, where `llOwnerSay` cuts a long message) and says the answers in local chat as `LSLREF|<id>|<value>`. It sends no money, message or email and changes nothing; the only side effect is one dialog box to you. How to use it step by step is in `docs/testing/next-beta.md` (WP-08).

`compare_lsl_chat.py` takes the copied chat, runs the same script in the PinglyMotion sandbox (`pinglyscript run`) and lists every answer as SAME, DIFFERENT, ONLY-SL or ONLY-BOX. A difference that is understood goes into `reference/lsl/known.txt` as fixed, deliberate or unresolved. `--save reference/lsl/firestorm_<date>.lslref` keeps the recorded answers. The comparison refuses text that looks like an e-mail address, a web address or a key, so look at the chat before it goes into the public repository. The tests are `tests/test_lslref.py`. The first run in Second Life (Firestorm, 4 Dec 2026) is `reference/lsl/firestorm_2026-12-04.lslref`; the same day's RLV answers are `reference/rlv/firestorm_2026-12-04.rlvref`. Every difference found was fixed in the sandbox (`docs/SCRIPT_LAB.md`, "Firestorm findings in the sandbox"); other LSL answers of `pinglyscript` stay `simulated`.

## RLV questions with two worn objects

`rlv_two_objects.lsl` (the first object) and `rlv_two_objects_helper.lsl` (the second) ask what happens when two worn objects hold restrictions: the first object sends the lines marked `object second` to the helper on a private channel, and the helper passes on only lines that start with `@` from objects of the same owner. The chat lines are the same `RLVREF|` lines as `rlv_questions.lsl`, so `chat_to_rlvref.py` turns them into a reference file. Not run in Second Life yet; steps in `docs/testing/next-beta.md`. A second avatar is not part of it.

### More question scripts

The same way, with the same `LSLREF|` lines, for the answers the sandbox only guesses (`docs/LSL_GAP_FUNCTIONS.md`):

- `lsl_questions_pathfinding.lsl`: pathfinding (group 5). The box turns itself into a character for about 15 seconds and may walk up to 2 metres; rez it on the ground.
- `lsl_questions_misc.lsl`: the god-mode functions (group 6), protected linkset data and render materials (group 1), the day offset and ground textures (group 2). It only tries to change the box's own next-owner permission and wipes its own linkset data at the end.

- `lsl_questions_events.lsl`: events and time, the part of the sandbox that is guessed most and measured least: how long 13 functions make the script wait (`llSetPos`, `llSetTexture`, `llSetPrimitiveParams`, `llRequestAgentData` and others), the memory limit, the order of link messages to the script itself and how many of 100 the event queue keeps, events that come during `llSleep`, what a state change keeps (the timer, a waiting link message) and in which order `state_exit` and `state_entry` come, how many timer events a second `llSetTimerEvent(0.01)` gives, how soon the first timer event comes and whether `llSetTimerEvent(0.0)` stops it, and how many listens a script may open (the 66th stops the script in the sandbox, so the chat may end with a script error instead of `done`). The box keeps its place, size and colour; only its texture becomes plain white. `lsl_questions_events.pinglytest.json` holds the sandbox's answers up to the listen questions (89 % of the lines, 85 % of the tried mutants killed).
- `lsl_questions_limits.lsl` (18 Dec 2026): the limits the sandbox takes from the wiki: how long 24 more functions make the script wait (the forced delays not measured before, such as `llInstantMessage`, `llGetSimulatorHostname`, the media and parcel media functions and the old XML-RPC ones), which `llDialog` menus Second Life shows and which it refuses (a refused menu does not make the script wait: message of 511 and 512 bytes, 12 and 13 buttons, labels of 24 and 25 bytes and of 12 and 13 two-byte letters, empty, space and number labels, no buttons), and the chat throttle (250 `llOwnerSay` lines, then 250 `llSay` lines on channel 0, as fast as the script can). `compare_lsl_chat.py` counts the flood lines (`count_owner_say`, `count_say`: the number that arrived) instead of comparing them one by one, and reads `llSay` lines on channel 0 too. It changes nothing on the land; the owner gets one instant message, a link dialog, the map twice and about eight menus. `lsl_questions_limits.pinglytest.json` holds the sandbox's answers (100 % of the lines, 89 % of the mutants killed).
- `lsl_questions_lifecycle.lsl`: what an object keeps when it is taken, rezzed again, copied, reset, rezzed by another object and given to a second avatar of the owner (WP-09). The steps are done by hand in Second Life (in the script's head and in `docs/testing/next-beta.md`); `lsl_questions_lifecycle.json` does the same steps in the sandbox. Compare with `compare_lsl_chat.py <chat.txt> --test tools/firestorm/lsl_questions_lifecycle.json --known reference/lsl/known_lifecycle.txt --pinglyscript <path>`. The answer names hold a count, so a different count shows as ONLY-SL and ONLY-BOX; read those as one difference. The last step needs a second avatar: the box then speaks to its new owner, so that avatar's chat is copied too. Its `rez_new_owner_copy`, `_modify` and `_transfer` answers depend on the next-owner permissions the viewer gives a new box (Preferences, default upload and creation permissions); the sandbox gives transfer only.

Compare with `compare_lsl_chat.py <chat.txt> --script tools/firestorm/<script> --pinglyscript <path>`. Script errors that Second Life shows in chat (for example "You must call llCreateCharacter before ...") are not `LSLREF|` lines, so the comparison does not read them; keep them with the copied chat.

## Record any object in Second Life (WP-08 task 38)

`recorder/pingly_recorder.lsl` goes into an object in Second Life next to its own scripts and says one `PINGLYREC|...` line per touch, chat, link message (with `recorder/recorder_linker.lsl`), change, attach and detach to the owner, with no names or keys of people. `chatlog_to_test.py` turns the copied chat into a `pinglyscript` test file (`python3 tools/firestorm/chatlog_to_test.py chat.txt --object "My HUD" --script my_hud.lsl --out my_hud.pinglytest.json`) and refuses chat with an e-mail address, a web address or a key. The steps are in [docs/SCRIPT_CLI.md](../../docs/SCRIPT_CLI.md), "Compare with Second Life as a routine". `recorder/` has its own tests (`pinglyscript suite tools/firestorm/recorder --mutate`).

## Measurements from the rezless project

`reference/lsl/rezless.cases` holds LSL expressions and the answer the rezless project (MIT licence, <https://github.com/i-doll/rezless>) reports for Second Life; `check_rezless_cases.py` runs them in the sandbox and lists SAME, DIFFERENT, NO-ANSWER, KNOWN or STALE (`reference/lsl/rezless_known.txt` holds the understood differences). These answers are rezless's, not measured by us; the test is `tests/test_rezlesscases.py`. More: `docs/rezless/rlv-checklist.md`, `docs/rezless/slua-measurements.md`.
