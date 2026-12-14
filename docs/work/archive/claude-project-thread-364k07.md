Branch: claude/project-thread-364k07
Status: done
Pull request: #858
Files:
- src/scriptlab/lsl/memmodel.*
- src/scriptlab/lsl/interp.h
- src/scriptlab/lsl/interp.cpp
- src/scriptlab/lsl/builtins_object.cpp
- src/scriptlab/lsl/builtins_physics.cpp
- src/CMakeLists.txt
- tests/tst_lslmemory.cpp
- tests/tst_labfolder.cpp
- tests/tst_labweight.cpp
- tests/scriptlabpanel/tst_labimproveview.cpp
- tests/test_pinglyscript.py
- tests/pinglyscript/**
- tests/CMakeLists.txt
- docs/SCRIPT_LAB.md
- docs/CONTROL.md
- docs/MANUAL.md
- docs/manual*.html
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md

## What

The script checker's memory estimate comes closer to Second Life: `llGetFreeMemory` gives the lowest free memory
the script has had, memory a script took is not given back while it runs (only a reset or a state change frees it),
and the code size is built from its parts (a fixed base, global variables by type, built-in calls, stack blocks of
512 bytes with 12 slots where a handler calls a built-in function, about 23 bytes for each other line) instead of
9 bytes for each token. The numbers that are not measured in Second Life yet are constants in one place and the
docs say so.

## Wishes

| 2026-12-14 | owner | Fix what we know about the script checker's memory estimate first and test in Second Life later («Kan du fikse det du vet først? Så tester vi senere i SL?», 14 Dec 02:56) | Scripts that check their own memory (llGetFreeMemory, llGetUsedMemory) get answers close to Second Life in the sandbox, and the memory warning comes nearer to where Second Life stops a script | Done: improved memory estimate, merged in pull request 858 | [WP-08](../packages/WP-08-script-test-cli.md) |
