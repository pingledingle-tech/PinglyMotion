Branch: claude/lsl-constants-split
Status: done
Pull request: #843
Files:
- tools/gen_lsl_constants.py
- tests/test_gen_lsl_constants.py
- tests/CMakeLists.txt
- tests/tst_lslshared.cpp
- tests/tst_lslgap.cpp
- src/CMakeLists.txt
- fuzz/CMakeLists.txt
- src/cli/pinglyscript.cpp
- src/cli/pinglyscript_commands.cpp
- src/cli/pinglyscript_internal.h
- src/scriptlab/lsl/lsl_constants.h
- src/scriptlab/lsl/builtins.cpp
- src/scriptlab/lsl/builtins_gap.cpp
- src/scriptlab/lsl/builtins_pathfinding.cpp
- src/scriptlab/lsl/interp.cpp
- src/scriptlab/lsl/interp.h
- src/scriptlab/lsl/interp_damage.cpp
- src/scriptlab/lsl/world.h
- src/scriptlab/lsl/sandbox.h
- src/scriptlab/lsl/sandbox.cpp
- src/scriptlab/lsl/sandbox_damage.cpp
- src/scriptlab/lsl/sandbox_input.cpp
- src/scriptlab/lsl/sandbox_rez.cpp
- src/scriptlab/lsl/sandbox_scripts.cpp
- docs/DEV.md
- docs/LSL_GAP_FUNCTIONS.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md

## What

WP-08 task 35 (the project owner on 9 Dec 2026: «Fiks alt»; the last points of the code review of 8 Dec 2026): named LSL constants generated from the Linden definitions instead of bare numbers in the sandbox, and the source files that passed 1200 lines split (pathfinding, damage a script takes, three pinglyscript commands). No change in behaviour. Also renumbers the previous job's task 30 to 34, because main already had tasks 30 and 33.

## Wishes

| 2026-12-09 | owner | Fix the rest of the code review of 8 Dec: healing, several hits in one on_damage, respawn, attach order | Damage and healing scripts are tested like in Second Life | Done: pull request 841 merged | [WP-08](../packages/WP-08-script-test-cli.md) |
| 2026-12-09 | owner | Fix the last points of the code review of 8 Dec: named constants, files over 1200 lines | Fewer silent mistakes from wrong numbers; code easier to change | Running: this job's pull request | [WP-08](../packages/WP-08-script-test-cli.md) |
