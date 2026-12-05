Branch: claude/project-thread-gmcvk7
Status: active
Pull request: #727
Files:
- src/scriptlab/lua/**
- src/scriptlab/lsl/interp.*
- src/scriptlab/lsl/ast.h
- src/scriptlab/lsl/sandbox.*
- src/scriptlab/lsl/control.cpp
- src/cli/pinglyscript.*
- src/CMakeLists.txt
- CMakeLists.txt
- cmake/slua.cmake
- tests/tst_sluarun.cpp
- tests/pinglyscript/slua_*
- tests/test_pinglyscript.py
- tests/test_pinglyscript_slua.py
- tests/pinglyscript/CMakeLists.txt
- docs/SCRIPT_CLI.md
- docs/SLUA_RULES.md
- docs/SCRIPT_LAB.md
- docs/CONTROL.md
- docs/rezless/slua-measurements.md
- docs/DEV.md
- docs/ROADMAP.md
- docs/packages/WP-20-slua-checker.md
- docs/packages/WP-05-web-and-slua.md
- docs/packages/WISHES.md
- docs/STATUS.md
- docs/README.md
- CREDITS.md

## What

WP-20 part 1: SLua (Second Life's Lua) in the Pingly LSL/RLV Script Checker. `pinglyscript check` and `run` take `.luau` files: Linden Lab's SLua engine compiles them, a lint checks `ll` names and argument counts, and the script runs in the same sandbox as LSL scripts.
