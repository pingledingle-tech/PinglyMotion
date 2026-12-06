Branch: claude/project-thread-fwz1lu
Status: active
Pull request: pending
Files:
- src/scriptlab/lsl/sandbox*
- src/scriptlab/lsl/builtins_internal.h
- src/scriptlab/lsl/builtins_detail_*.h
- src/scriptlab/lsl/control.cpp
- src/scriptlab/lsl/control_*
- src/CMakeLists.txt
- docs/DEV.md

## What

Part 1 of splitting the source files over 1,200 lines (the last open point of the 5 Dec audit): the Script Lab
sandbox (`sandbox.cpp`), the helpers of the built-in functions (`builtins_internal.h`) and the control command
lsl_run (`control.cpp`) are moved into smaller files. Pure move: no behaviour changes, nothing on screen changes.
