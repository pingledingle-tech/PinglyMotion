Branch: claude/project-thread-y3c7uh
Status: active
Pull request: pending
Files:
- src/scriptlab/lsl/lint.cpp
- src/scriptlab/lsl/builtins_physics.cpp
- src/scriptlab/lsl/interp.h
- src/scriptlab/lsl/interp.cpp
- src/scriptlab/lsl/interp_events.cpp
- src/controlapi.cpp
- tools/mcp/commands.json
- tools/agent/make_schemas.py
- tools/agent/schemas/**
- tools/firestorm/lsl_questions_limits.lsl
- tools/firestorm/compare_lsl_chat.py
- tools/firestorm/README.md
- tests/tst_lsllint.cpp
- tests/test_pinglyscript.py
- tests/test_lslref.py
- tests/pinglyscript/**
- docs/SCRIPT_LAB.md
- docs/SCRIPT_CLI.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md

## What

The rest of the script checker list of 11 Dec (items 3, 5 and 6) and the memory peak on arrival from the 17 Dec
measure log: key-not-null stays quiet for a key the script also compares with "" (the two other OpenCollar round 2
leftovers were already fixed), commands.json describes chaos, contracts, memory_curve and timing of lsl_run,
llGetSPMaxMemory shows the arrival peak for 15 seconds after a region crossing or teleport, and a new question script
for Second Life limits (forced delays not measured yet, llDialog limits, chat throttles) that the project owner runs
in Second Life. Shares files with the job of pull request 870 (same area, asked for by the job chat); the second to
merge updates from main.

## Wishes
