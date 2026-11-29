Branch: feat/wp02-c-hands
Status: done
Pull request: #572
Files:
- src/handaxes.*
- src/handpose.*
- src/controlapihand.cpp
- src/controlapi.*
- src/posedescribe.*
- src/CMakeLists.txt
- tests/handaxes/**
- tests/CMakeLists.txt
- tests/tst_control.cpp
- CMakeLists.txt
- docs/CONTROL.md
- docs/ASSISTANT_GUIDE.md
- docs/packages/WP-02-ai-scriptlab-tools.md
- docs/STATUS.md
- tools/mcp/**
- fuzz/CMakeLists.txt
- fuzz/README.md
- fuzz/control.dict
- fuzz/corpus/control/43.json

## What

WP-02 part C, tasks C1 to C3: finger joints calibrated in the hand's own axes (bend, spread, twist; thumb words), a `set_hand` control command, and `describe_pose` with bend per finger, spread, nearest preset, contacts and crossing fingers. C4 to C6 follow in their own pull requests.
