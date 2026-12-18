Branch: claude/project-thread-76hzq7
Status: done
Pull request: #870
Files:
- src/scriptlab/lsl/sltiming.h
- src/scriptlab/lsl/sltiming.cpp
- src/scriptlab/lsl/lint.cpp
- src/scriptlab/lsl/world.h
- src/scriptlab/lsl/world.cpp
- src/scriptlab/lsl/interp.h
- src/scriptlab/lsl/interp.cpp
- src/scriptlab/lsl/interp_events.cpp
- src/scriptlab/lsl/builtins_detail_objects.h
- src/scriptlab/lsl/builtins_region.cpp
- src/scriptlab/lsl/builtins_object.cpp
- src/scriptlab/lsl/control.cpp
- src/scriptlab/lsl/control_read.cpp
- src/scriptlab/lsl/control_read_world.cpp
- src/scriptlab/lsl/control_internal.h
- src/scriptlab/lsl/sandbox.h
- src/scriptlab/lsl/sandbox_input.cpp
- src/scriptlab/lsl/sandbox_internal.h
- src/scriptlab/lsl/sandbox_objects.cpp
- src/scriptlab/lsl/sandbox_scripts.cpp
- src/scriptlab/lsl/sandbox_snapshot.cpp
- tools/agent/codes.json
- tools/agent/schemas/**
- tools/mcp/commands.json
- src/controlapi.cpp
- src/cli/**
- tests/tst_lsl*.cpp
- tests/tst_labwatcher.cpp
- tests/data/scriptlab/scenarios.json
- tests/test_pinglyscript*.py
- tests/pinglyscript/**
- docs/SCRIPT_LAB.md
- docs/SCRIPT_CLI.md
- docs/CONTROL.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md

## What

Sandbox and script checker fixes learned from the project owner's third Second Life chat log (17 Dec 2026): a lint warning for locked restraints that report "removed while locked" from attach(NULL_KEY) without telling a logout from a detach, a "relog" input (log out and in again), the "Luau" channel and mainland/estate region sizes as region options, empty avatar names for a moment after login, and OBJECT_SCRIPT_TIME as total time divided by the time since arrival.

## Wishes

| 2026-12-18 | owner | Fix what gives value from the third chat log («Fiks det som gir verdi»): locked cuffs that warn «removed while locked» after a relog, the Luau channel and region sizes, empty name right after login, script time after a crossing | Scripts tested in the sandbox behave more like in Second Life, and false alarms to key holders are found before a product ships | Done: relog input (log out and in again), lint attach-logout, empty names for a moment after a login, region channel (Luau) and land (mainland 44, estate 110), OBJECT_SCRIPT_TIME as total over time since arrival (pull request 870); the small memory peak after a teleport was left out (low value) and the two Pingle-Works items belong to that repository | [WP-08](../packages/WP-08-script-test-cli.md) task 46 |
