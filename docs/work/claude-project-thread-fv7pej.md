Branch: claude/project-thread-fv7pej
Status: done
Pull request: #781
Files:
- src/floorfit.*
- src/flooropen.*
- src/motionimport.*
- src/importoptions.*
- src/controlapi.cpp
- src/controlapi.h
- src/controlapiimport.cpp
- src/CMakeLists.txt
- CMakeLists.txt
- tools/motion2sl_bvh.cpp
- tools/kimodo/README.md
- tools/mcp/commands.json
- tests/floorfit/**
- fuzz/fuzz_retargetbvh.cpp
- tests/importoptions/tst_importoptions.cpp
- tests/motionimport/tst_motionimport.cpp
- tests/retargetsoma/tst_motion2sl.cpp
- tests/tst_control.cpp
- tests/retargetdialog/tst_retargetdialog.cpp
- translations/pinglymotion_en.ts
- docs/CONTROL.md
- docs/ASSISTANT_GUIDE.md
- docs/packages/WISHES.md
- docs/testing/next-beta.md
- docs/STATUS.md

## What

Clips made with a text-to-motion tool float or sink: the retarget stands the first frame of the file at standing height, so a clip that does not start standing straight comes out in the air. A new floor step puts the lowest point of the body on the floor of frame 1 (on by default in the import window, `import_motion` and `motion2sl_bvh`), the control command `put_on_floor` does it for the open animation, and `motion2sl_bvh --report` / `--floor-only` measure and fix a folder converted before.
