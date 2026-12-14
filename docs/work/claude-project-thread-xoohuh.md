Branch: claude/project-thread-xoohuh
Status: done
Pull request: #862
Files:
- docs/site/release.json
- docs/download.html
- docs/index*.html
- CMakeLists.txt
- src/pinglymotion.rc
- bin/NEWS
- tools/mcp/mcpb/manifest.json
- tools/mcp/pinglymotion_mcp.js
- tests/updateverify/tst_updateverify.cpp
- tests/tst_bento.cpp
- cmake/slua.cmake
- docs/MANUAL*.md
- docs/PinglyMotion-Manual*.pdf
- docs/manual*.html
- docs/DEV.md
- src/CMakeLists.txt
- src/scriptlab/lsl/interp.cpp
- src/scriptlab/lsl/interp_events.cpp
- src/scriptlab/lua/sluascript.cpp
- docs/scriptlab/figure.js
- tools/work.py
- tools/slmeasure/slmformat.py

## What

Review of everything new since the 8 Dec audit and getting the next signed test build ready: the version
becomes 0.9.0 (the owner chose the name v0.9.0-beta.1 on 14 Dec 2026, after v0.3.0-beta.10), with a
bin/NEWS entry, the update check tested from beta.10 to 0.9.0-beta.1, the beta checklist renamed, and the
SLua download given a second address so one refused download no longer stops a build (nightly fuzz,
13 Dec). No tag is made: the owner says when.

Refactoring from the review: `interp.cpp` (1262 lines) is split again under the 1200-line rule
(the events that reach a script move to `interp_events.cpp`, no code changed), unused imports and an unused
variable go from `tools/work.py` and `tools/slmeasure/slmformat.py`.

## Wishes

| 2026-12-14 | owner | A solid review of the code and the next test build made ready, with refactoring («Kan du gjøre en solid gjennomgang av koden og klargjør for beta 9.0», «Refactor og slikt», 14 Dec 16:49; name v0.9.0-beta.1 chosen 16:50) | A tested, tidy build to try, and code that stays easy to change | Done: review and version 0.9.0 (pull request 862), signed v0.9.0-beta.1 published 14 Dec 2026, website download buttons (pull request pending) | - |
