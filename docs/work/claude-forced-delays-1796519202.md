Branch: claude/forced-delays-1796519202
Status: active
Pull request: pending
Files:
- src/scriptlab/lsl/builtins.cpp
- src/scriptlab/lsl/builtins.h
- src/scriptlab/lsl/builtins_comm.cpp
- src/scriptlab/lsl/builtins_gap.cpp
- src/scriptlab/lsl/interp.h
- src/scriptlab/lsl/forced_delays.inc
- tools/gen_lsl_delays.py
- tests/test_gen_lsl_delays.py
- tests/CMakeLists.txt
- tests/tst_lslworld.cpp
- tests/tst_lslanswers.cpp
- tests/tst_lslgap.cpp
- tests/data/scriptlab/scenarios.json
- tests/pinglyscript/forced_delay*
- tests/test_pinglyscript.py
- docs/CONTROL.md
- docs/SCRIPT_LAB.md
- docs/packages/WP-08-script-test-cli.md
- docs/packages/WISHES.md
- docs/STATUS.md

## What

Job 3 of the 6 Dec script checker list (owner «start 1 2 og 3»): Second Life's forced delays (llInstantMessage 2 s,
llGiveInventoryList 3 s, llSetPos 0.2 s and 59 more, from Linden Lab's lsl-definitions) simulated in the Script Lab
sandbox, so Script Lab and pinglyscript move the clock on and log a sleep entry with the function.
