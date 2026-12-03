Branch: claude/project-thread-pbola8
Status: active
Pull request: pending
Files:
- src/animlayer.*
- src/pinglymotionwindowlayer.cpp
- src/animexport.*
- src/animexportdialog.*
- src/animationview.*
- src/controlapi.*
- src/pinglymotionwindow.h
- src/pinglymotionwindow.cpp
- src/pinglymotionwindowfile.cpp
- src/CMakeLists.txt
- tests/animlayer/**
- tests/animexport/**
- tests/animexportdialog/**
- tests/tst_animation.cpp
- tests/tst_control.cpp
- tests/CMakeLists.txt
- cmake/test_locks.cmake
- tools/mcp/commands.json
- translations/pinglymotion_en.ts
- docs/packages/WP-11-layered-animations.md
- docs/packages/PARKED.md
- docs/STATUS.md
- docs/CONTROL.md
- docs/PRODUCT.md
- docs/TEACHING.md
- docs/testing/next-beta.md

## What

WP-11, layered animations: File > Preview on top of a dance... plays the open animation on top of a dance in the 3D view (the joints it moves on top, every other joint from the dance), the export can write only the joints that move (a layer, priority 5), and the control commands get export_anim layer and dance_preview.
