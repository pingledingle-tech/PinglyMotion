Branch: claude/project-thread-e39ok4
Status: active
Pull request: pending
Files:
- src/scriptlab/rlvgate.*
- src/scriptlab/rlvstate.*
- src/scriptlab/lsl/rlvworld.*
- src/scriptlab/lsl/sandbox.*
- src/scriptlab/labrecipe.*
- src/scriptlab/labchannelmap.cpp
- src/CMakeLists.txt
- tests/CMakeLists.txt
- tests/tst_lslrlvgate.cpp
- tests/tst_labrecipe.cpp
- tests/tst_lslworld.cpp
- tests/**
- examples/**
- rlv-tools-template/**
- docs/SCRIPT_LAB.md
- docs/CONTROL.md
- docs/DECISIONS.md
- docs/packages/WP-08-script-test-cli.md
- docs/packages/PARKED.md
- docs/STATUS.md
- translations/pinglymotion_en.ts

## What

RLV in the Script Lab sandbox made real, asked for by the project owner on 3 Dec 2026 («start 1, 2. du har nok data til relay»): held restrictions now stop the owner's chat, touch, sit, stand, attach and detach inputs; only a worn object controls RLV in a world of several objects (a rezzed one goes through the built-in relay); and `.rlvtest` recipes can wear the relay.
