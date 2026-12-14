Branch: claude/project-thread-xoohuh
Status: active
Pull request: pending
Files:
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
- docs/RELEASE_SIGNING.md

## What

Review of everything new since the 8 Dec audit and getting the next signed test build ready: the version
becomes 0.9.0 (the owner chose the name v0.9.0-beta.1 on 14 Dec 2026, after v0.3.0-beta.10), with a
bin/NEWS entry, the update check tested from beta.10 to 0.9.0-beta.1, the beta checklist renamed, and the
SLua download given a second address so one refused download no longer stops a build (nightly fuzz,
13 Dec). No tag is made: the owner says when.

## Wishes

| 2026-12-14 | owner | A solid review of the code and the next test build made ready, with refactoring («Kan du gjøre en solid gjennomgang av koden og klargjør for beta 9.0», «Refactor og slikt», 14 Dec 16:49; name v0.9.0-beta.1 chosen 16:50) | A tested, tidy build to try, and code that stays easy to change | Running: pull request pending | - |
