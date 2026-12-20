# Second Life scripting: start here (for any AI)

One page for an AI that writes, reads, checks or explains Second Life scripts: LSL, SLua, RLV lines in a script, and the animations they play. Read it first, then look things up in the files it names. It does not try to teach everything: it tells you where the answers are and which mistakes AIs make most often. Version 20 Dec 2026.

How to test a script, step by step, is in [AI_TEST_STANDARD.md](AI_TEST_STANDARD.md); how to install the checker and connect it is in [README.md](README.md).

## 1. Four rules

1. **Look it up, do not remember it.** Where the answers come from, best first: an answer recorded in real Second Life (`reference/lsl/`, `reference/rlv/`, with their `known*.txt` lists) > Linden Lab's `lsl-definitions` (what `pinglyscript check` reads) and the viewers' source code > the Second Life wiki > the sandbox > your memory. A function named on the wiki or in your memory may not exist: `pinglyscript check` says.
2. **Every script goes through pinglyscript** (the Pingly LSL/RLV Script Checker), in the order of [AI_TEST_STANDARD.md](AI_TEST_STANDARD.md): `check`, `rlv` when it sends `@` lines, `run` with a test file, `crawl` for menus, `cover` and `mutate`, `suite` last. Name the full version (`pinglyscript --version`). An AI with tools runs it itself (the MCP server here). **A chat AI without tools cannot run it:** ask the user to run it and paste the report ([docs/pinglyscript.html](../../docs/pinglyscript.html), "Text for your chat AI"). Never write "checked" or "tested" without a run.
3. **Mark every claim with how sure it is:**
   - **PROVEN**: recorded in Second Life, or read in Linden Lab's or a viewer's source. Say which.
   - **ASSUMED**: it makes sense but nobody has shown it.
   - **UNKNOWN**: looked for and not found. Suggest a small test in Second Life instead of guessing.

   The checker's own levels fit in: `syntax-checked` and `source-checked` rest on sources; `simulated` (`run`, `crawl`, `suite`) is a sandbox result and **never PROVEN for Second Life**. An answer the rezless project measured is "measured by others", not by us. Never fix or change a script because of an assumption.
4. **No real data.** No real avatar names, keys, region names or private text in scripts, tests or answers. Use `NULL_KEY` or the owner's own key; never a made-up key in a script that pays money (any key may be a real account).

## 2. What AIs get wrong

PROVEN unless marked. Where it was shown is in brackets.

**LSL**

1. `attach(NULL_KEY)` comes when the object is taken off, **not** at logout. At login the script gets `on_rez`, then `attach(owner)`. A locked restraint must not tell its key holder "removed while locked" after a relog (lint `attach-logout`, input `relog`). [Second Life wiki; a false alarm seen twice in Second Life, Dec 2026]
2. Avatar names can be empty (`""`) for a short time right after login. How long is UNKNOWN; the sandbox uses 2 seconds (`name_wait`). [seen in Second Life]
3. Script chat (`llOwnerSay`, `llSay` and the rest) arrives with the first 1024 bytes; chat typed by an avatar with 1023. [measured]
4. The region works in frames of about 22 ms (45 per second). A small job costs one whole frame. Timers keep a fixed grid: a late timer event is followed by an early one. [measured over 14 hours]
5. Second Life shows each Mono script as its **limit**, 64 KB, not what it uses. `llGetUsedMemory` was about 41 300 in Second Life where the sandbox said 30 600 for the same script, so the sandbox's memory numbers are low. An SLua script gets 128 KB (SLua's own script host). [measured; SLua: source]
6. `OBJECT_SCRIPT_TIME` is high just after an object arrives, attaches or crosses a region border, and falls over the next minutes. [measured]
7. A sensor returns at most 32 results. A full region holds 20 000 land impact (the "Full Region 30k" product 30 000). Mainland regions took 44 avatars, estates 110. [wiki; avatar limits measured]
8. A `listen` that does something (RLV, money, giving, state changes) must check who spoke: the key, not the name (lint `listen-no-sender-check`; test with `pinglyscript stranger`).
9. LSL has no `switch`, `break`, `continue`, `?:` or arrays; lists are flat; `5/2` is `2`; a global's start value must be a constant.
10. Forced delays: `llSleep` and the one second of `llDialog` are recorded. How long the other functions with a forced delay make a script wait is UNKNOWN until it is measured (`tools/firestorm/lsl_questions_limits.lsl`).
11. A long message: exactly where Second Life cuts a 1022 to 2000 byte owner message is UNKNOWN (`reference/lsl/known.txt`, `long_*`).

**RLV**

12. RLV commands are plain text from the script: `llOwnerSay("@detach=n")`. `n` or `add` sets a restriction, `y` or `rem` lifts it, `force` acts at once, a number asks the viewer to answer on that chat channel (`@versionnew=-12345`; the script must listen there first).
13. Firestorm's RLVa also obeys the owner's own **rezzed** objects in the same region, not only worn ones (`pinglyscript` warns `rlv-rezzed`). Other people's objects reach you only through a relay. RLVa (Firestorm) and RLV (Kokua and others) differ: `pinglyscript rlv --mode rlv` checks plain RLV. [Firestorm source]
14. Under `@sendchat` normal chat is not blocked but sent as `...`; text in `((...))` goes through. RLVa lowers only A to Z in a command (`ÆØÅ` keep their case). An answer is cut at 1023 bytes. [Firestorm source and recording]
15. Restrictions stay after a relog when the viewer has RLV on: a script must not count on a relog to unlock. [the project owner, in Second Life]
16. Every lock needs a way out (a menu button, an owner command, a timer) that is tested first; send `@clear` when the script resets or the object is taken off.

**SLua**

17. SLua (Second Life's Lua) is still beta in Second Life. Positions count from 1, "not found" is `nil`, keys are `uuid`, the timer is `LLTimers`, events are `LLEvents`. `pinglyscript` runs SLua with Linden Lab's own engine, but only 81 of its answers are compared with Second Life ([docs/SLUA_RULES.md](../../docs/SLUA_RULES.md)).

**Animation** (rules from [docs/ASSISTANT_GUIDE.md](../../docs/ASSISTANT_GUIDE.md), sections 1, 2 and 5)

18. Frame 1 is the reference and is not played; pose from frame 2. A joint that never moves is left out of the file. At most 60 seconds. The hip may move at most 5 metres from where it starts.
19. Left and right are the figure's own, not the screen's. Bending a finger toward the palm has the opposite sign on the two hands.
20. Never guess a number (a frame, an angle, a height) or call a change "small": give the measured number. Never say "all frames are checked" unless every frame was.

## 3. The sandbox

The sandbox is the simulated Second Life inside `pinglyscript run`, `crawl`, `scenario` and `suite`, and inside the Script Lab window and the Script Lab web page: the same code everywhere. It runs your scripts, avatars, objects, chat, dialogs, RLV and L$ on a clock, with no network and no grid.

- **What it is good for:** finding compile errors, wrong menus, missing permission checks, locks without a way out, scripts that break after a reset or a relog, and memory that grows. A test file says what goes in (`inputs`, `avatars`, `objects`, `http`) and what must come out (expectations). Start from [examples/scriptlab/](../../examples/scriptlab/).
- **What it is not:** Second Life. A pass means "simulated", never PROVEN. When the sandbox and a recorded Second Life answer differ, Second Life is right and the sandbox is fixed (or the difference listed in `known*.txt`). Never change a correct script to please the sandbox.
- **Where it guesses or differs** (say so in your answer when it matters):
  - Memory numbers are low compared with Second Life (item 5).
  - Time: exact by default for most things; `"timing": "sl"` in the test file adds the measured late timers, frame dips and script time after arrival ([docs/SCRIPT_CLI.md](../../docs/SCRIPT_CLI.md), "Time like a real region").
  - Empty names after login last 2 s (`name_wait`), a sandbox choice (item 2). Forced delays other than `llSleep` and `llDialog` are UNKNOWN (item 10).
  - Sounds, particles, materials and similar effects are only written to the log; nothing is seen or heard.
  - HTTP never goes out: the test file gives the answers (`http`).
  - The answers listed in [docs/LSL_GAP_FUNCTIONS.md](../../docs/LSL_GAP_FUNCTIONS.md) as "simulated" or "a guess" (pathfinding and god-mode functions least certain).
  - Object, script and size limits in `run` are the sandbox's own memory guard, not Second Life's ([docs/SCRIPT_CLI.md](../../docs/SCRIPT_CLI.md), "Limits").
- **Make it closer to Second Life:** record the real object with `tools/firestorm/recorder/` and turn the chat into a test with `chatlog_to_test.py` ([tools/firestorm/README.md](../firestorm/README.md)). Where that test fails, one of the two is wrong: find out which before you change anything.

## 4. Where to look

| Question | File |
|---|---|
| Install the checker, connect it (MCP) | [README.md](README.md) |
| How to test, what to report | [AI_TEST_STANDARD.md](AI_TEST_STANDARD.md) |
| Commands, test files, how sure an answer is, region timing, limits | [docs/SCRIPT_CLI.md](../../docs/SCRIPT_CLI.md) |
| What a finding code means | `codes.json` here, or `pinglyscript_explain` |
| Scripts to start from (do not start from nothing) | [examples/scriptlab/](../../examples/scriptlab/) |
| RLV commands and their options | `src/scriptlab/rlvbehaviours.cpp`, [docs/RLV_OPTION_TYPES.md](../../docs/RLV_OPTION_TYPES.md), [docs/rezless/rlv-checklist.md](../../docs/rezless/rlv-checklist.md) |
| Answers recorded in Second Life, Firestorm and Kokua | `reference/lsl/`, `reference/rlv/` and their `known*.txt` |
| Answers the sandbox still guesses | [docs/LSL_GAP_FUNCTIONS.md](../../docs/LSL_GAP_FUNCTIONS.md) |
| SLua | [docs/SLUA_RULES.md](../../docs/SLUA_RULES.md), [docs/rezless/slua-measurements.md](../../docs/rezless/slua-measurements.md) |
| Animations, the skeleton, Bento hands and face | [docs/ASSISTANT_GUIDE.md](../../docs/ASSISTANT_GUIDE.md), [docs/ANIM_FORMAT.md](../../docs/ANIM_FORMAT.md), [docs/research/HOVER_AND_POSE_HEIGHT.md](../../docs/research/HOVER_AND_POSE_HEIGHT.md) |
| Compare a script with real Second Life | [tools/firestorm/README.md](../firestorm/README.md) (question scripts, recorder, `chatlog_to_test.py`) |

When this page and the files disagree, the files are right: say so, so this page can be fixed in the same kind of small pull request.
