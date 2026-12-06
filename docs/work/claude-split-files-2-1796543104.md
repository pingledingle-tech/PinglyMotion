Branch: claude/split-files-2-1796543104
Status: active
Pull request: pending
Files:
- src/scriptlab/lsl/interp.cpp
- src/scriptlab/lsl/interp_eval.cpp
- src/scriptlab/labeditor.cpp
- src/scriptlab/labcodeedit.cpp
- src/scriptlab/scriptlabpanellive.cpp
- src/scriptlab/scriptlabpanelwatch.cpp
- src/controlapi.cpp
- src/controlapimotion.cpp
- src/controlapilibrary.cpp
- src/controlapiscriptlab.cpp
- src/controlapilimits.h
- src/CMakeLists.txt
- tools/check_tr.py
- docs/DEV.md
- docs/packages/WISHES.md

## What

Part 2 of splitting the source files over 1,200 lines (5 Dec audit): the LSL interpreter (interp.cpp), the
script editor (labeditor.cpp), the Script Lab Live page (scriptlabpanellive.cpp) and the control commands
(controlapi.cpp) are moved into smaller files. Pure move: no behaviour changes, nothing on screen changes.
