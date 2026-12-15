Branch: claude/project-thread-kq1hk8
Status: done
Pull request: pending
Files:
- src/scriptlab/lsl/builtins_physics.cpp
- src/scriptlab/lsl/builtins_region.cpp
- src/scriptlab/lsl/interp.cpp
- tests/tst_lslsteps19.cpp

## What

Script checker: `llGetSPMaxMemory` counts the code too, like `llGetUsedMemory`. The owner's measuring HUD
(tools/slmeasure) logged 212 rows in Second Life on 14 Dec 2026: there the profiler's peak was never below
`llGetUsedMemory` (about 41 000 bytes for the logger), while the sandbox gave only the values (about 3 400),
ten times too low. Nothing changes on screen.

## Wishes

| 2026-12-15 | owner | Use the measurements from Second Life for the sandbox and to learn how Second Life behaves, not only to look for crashes («det var egentlig så du skulle buke til sandkassa også», «eller lære om sl», 15 Dec 01:24) | The script checker gives numbers closer to Second Life, and real lag and crossing numbers are written down | Running: first fix (llGetSPMaxMemory) in this pull request; the other comparisons are in a private note | - |
