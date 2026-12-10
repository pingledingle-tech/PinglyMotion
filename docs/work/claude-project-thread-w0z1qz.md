Branch: claude/project-thread-w0z1qz
Status: done
Pull request: #855
Files:
- src/scriptlab/lsl/interp.cpp
- src/scriptlab/lsl/interp.h
- src/scriptlab/lsl/builtins.cpp
- src/scriptlab/lsl/builtins_comm.cpp
- src/scriptlab/lsl/builtins_gap.cpp
- src/cli/sl_verified.h
- tools/gen_sl_verified.py
- tools/firestorm/lsl_questions_events.pinglytest.json
- reference/lsl/firestorm_2026-12-10_events.lslref
- reference/lsl/known_events.txt
- tests/test_lslref.py
- tests/tst_lslinterp.cpp
- tests/test_pinglyscript_wave2.py
- docs/SCRIPT_LAB.md
- docs/SCRIPT_CLI.md
- docs/packages/WP-08-script-test-cli.md

## What

The event and time answers the project owner recorded in Second Life on 10 Dec 2026 (WP-08 task 41): kept in `reference/lsl/`, and the two differences fixed in the sandbox (a timer that falls due during a sleep, the fastest timer).

## Wishes

| 2026-12-10 | owner | A ready comparison test between Second Life and the sandbox, to measure how well the sandbox matches real Second Life («Lag en egen tråd som er klar», 10 Dec 01:04) | The sandbox's guesses about timing, event order and limits are checked against real Second Life, so a script that passes in the script checker behaves the same in-world | Done: question script (pull request 850) run twice in Firestorm by the owner on 10 Dec; 27 of 29 answers the same, the 2 differences (timer during llSleep, fastest timer 20 a second) fixed and the answers kept in reference/lsl (pull request 855, WP-08 tasks 40-41) | [WP-08](WP-08-script-test-cli.md) |
