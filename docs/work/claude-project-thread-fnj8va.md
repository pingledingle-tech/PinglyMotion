Branch: claude/project-thread-fnj8va
Status: done
Pull request: #894
Files:
- src/scriptlab/lsl/crawl.*
- src/scriptlab/lsl/lint.cpp
- src/scriptlab/lsl/sandbox.h
- src/scriptlab/lsl/sandbox_input.cpp
- src/scriptlab/lsl/sandbox_scripts.cpp
- src/scriptlab/lsl/sandbox_objects.cpp
- src/scriptlab/lsl/control.cpp
- src/scriptlab/lsl/control_read.cpp
- src/scriptlab/lsl/control_read_world.cpp
- src/scriptlab/lsl/interp.*
- src/scriptlab/lsl/interp_events.cpp
- src/cli/pinglyscript_commands.cpp
- tests/test_pinglyscript.py
- tests/tst_lslworld.cpp
- tests/pinglyscript/oc3_*
- tests/pinglyscript/crawl_oc3_*
- src/controlapi.cpp
- tools/mcp/commands.json
- tools/agent/schemas/*
- tools/agent/make_schemas.py
- docs/SCRIPT_CLI.md
- docs/SCRIPT_LAB.md
- docs/CONTROL.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md

## What

Script checker gaps found by the OpenCollar test, round 3 (19 Dec 2026), only where a fact backs them (the project
owner, 19 Dec 02:10: «husk fakta»): a cross can be a teleport (CHANGED_TELEPORT) and a rezzed object with "stays" is left
in its region (chat and llRegionSayTo do not leave a region); the crawler confirms a silent button by waiting 10 seconds
more (OpenCollar's own 2 to 5 second timeout, read in its source), and takes "skip" and "max_seconds"; key-not-null warns
when the key is also set to "" ("" is not NULL_KEY); list-compare is quiet for the length check before an item compare.
Also fixed: CHANGED_TELEPORT is 0x200, not 0x400 (CHANGED_REGION_START), for the arrival memory peak. Not changed: RLV
restrictions stay over a relog (the project owner, 19 Dec 02:09).

## Wishes

| 2026-12-19 | owner | Check every OpenCollar button, stress them, and fix the script checker's gaps from the OpenCollar test, round 3 («sjekk alle knapper og stress det», «fiks scriptchecker også», 19 Dec 01:40 and 01:43) | A crawl reaches every button of a big menu without false "silent button" alarms, and teleport and two lint checks answer like Second Life, so a green test means more | Running: pull request 894 | [WP-08](../packages/WP-08-script-test-cli.md) |
