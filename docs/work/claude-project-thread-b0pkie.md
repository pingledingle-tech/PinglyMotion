Branch: claude/project-thread-b0pkie
Status: active
Pull request: pending
Files:
- src/bvh.cpp
- tests/aurorapose/tst_aurorapose.cpp
- docs/packages/WISHES.md

## What

Issue 627: a .bvh from Aurora's Poser opened in PinglyMotion gave a different left arm. Opening a .bvh now keeps every joint's turn when the file writes the rotation channels in another order than the program's skeleton (Aurora writes Z X Y on every joint). Test with the owner's "Armtest" numbers.
