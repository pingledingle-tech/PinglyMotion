Branch: claude/project-thread-rtzpth
Status: done
Pull request: pending
Files:
- src/animcheck.cpp

## What

Full engineering audit 18 Dec 2026, finding P2-3: `AnimCheck::check` (check_animation) was one
function of about 620 lines with a complexity of 205. It is now 15 named steps in the same file, one
per check (length, what moves, frame 1, joint limits, fingers, hip offset, under the floor,
floating, foot sliding, jerks, dead start, loop seam, identical keys) plus the motion sampling and
the answer, sharing one small `Check` struct. The code inside each step is unchanged, so the answer
is the same: compared byte for byte on every .bvh and .dingle file in the repository before and after.
Nothing changes on screen or in the control answer.

## Wishes

| 2026-12-18 | owner | Full engineering audit, simplification and stabilisation of the whole repository, security first | Safer, smaller and easier to maintain program, with measured evidence | Running: CodeQL v4.39.7 (pull request 872), idle redraw fix (873), unsaved work kept after a crash (877), icons made once (878); check_animation split into named steps in this pull request | - |
