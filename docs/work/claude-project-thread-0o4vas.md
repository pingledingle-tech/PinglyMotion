Branch: claude/project-thread-0o4vas
Status: done
Pull request: #793
Files:
- src/handplant.*
- src/motionimport.*
- src/controlapi.cpp
- src/controlapiimport.cpp
- src/CMakeLists.txt
- tools/motion2sl_bvh.cpp
- tools/mcp/commands.json
- tests/handplant/**
- tests/retargetsoma/tst_motion2sl.cpp
- CMakeLists.txt
- docs/CONTROL.md
- docs/ASSISTANT_GUIDE.md
- translations/pinglymotion_en.ts
- docs/packages/WISHES.md
- docs/STATUS.md

## What

Hands on the floor for a crawl: a crawl from another skeleton or a text-to-motion tool keeps its knees on the floor but
its hands 6 to 16 inches in the air on the Second Life skeleton. New step `plant_hands` (src/handplant.*) bends the
back and hip forward as far as the arms need, lays the hands flat and holds them still while they carry; the legs keep
their place exactly. On by default in `import_motion`, and in the folder tool (`--plant-hands-only`, `--hands-report`).
