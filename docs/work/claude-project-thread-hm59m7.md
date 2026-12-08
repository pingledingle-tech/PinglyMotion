Branch: claude/project-thread-hm59m7
Status: done
Pull request: #823
Files:
- src/scriptlab/lsl/chatthrottle.h
- src/scriptlab/lsl/builtins_comm.cpp
- src/scriptlab/lsl/interp.h
- src/scriptlab/lsl/world.h
- src/scriptlab/lsl/sandbox.h
- src/scriptlab/lsl/sandbox_internal.h
- src/scriptlab/lsl/control.cpp
- src/scriptlab/lsl/expect.cpp
- tests/tst_lslchatthrottle.cpp
- tests/CMakeLists.txt
- tests/pinglyscript/**
- tests/test_pinglyscript.py
- docs/CONTROL.md
- docs/SCRIPT_CLI.md
- docs/SCRIPT_LAB.md
- docs/packages/WP-08-script-test-cli.md
- docs/packages/WISHES.md
- docs/STATUS.md

## What

Item 5 of the sandbox gap list (the project owner on 8 Dec 2026: «Start alle»): the
Script Lab sandbox gets Second Life's chat throttles (channel 0 and DEBUG_CHANNEL,
llRegionSayTo, llInstantMessage) from the Second Life wiki, with a run warning and tests.
