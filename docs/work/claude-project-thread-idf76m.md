Branch: claude/project-thread-idf76m
Status: active
Pull request: #692
Files:
- src/glsurfacewidget.*
- src/animationview.*
- src/CMakeLists.txt
- CMakeLists.txt
- tests/glsurface/**
- tools/web/smoke.mjs
- docs/DEV.md
- docs/packages/WP-05-web-and-slua.md
- docs/STATUS.md

## What

WP-05 part 2 (A-2), approved by the project owner on 4 Dec 2026: the main window's 3D view in the browser. In the web build the view is a plain widget that draws with its own context offscreen and paints the picture (the way the web 3D trial proved), so the panels and labels over the view keep working.
