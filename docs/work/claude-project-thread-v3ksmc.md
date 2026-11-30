Branch: claude/project-thread-v3ksmc
Status: done
Pull request: pending
Files:
- src/scriptlab/lsl/**
- src/CMakeLists.txt
- tests/tst_lslgap*.cpp
- tests/lslgap_rsa_testdata.h
- tests/tst_labweight.cpp
- tests/tst_lslnewfunctions.cpp
- tests/tst_lsllink.cpp
- tests/tst_lslpure.cpp
- docs/LSL_GAP_FUNCTIONS.md
- tests/CMakeLists.txt
- reference/lsl/**
- docs/SCRIPT_LAB.md
- docs/LSL_DEFINITION_CHECK.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md
- docs/work/claude-project-thread-v3ksmc.md
- docs/CONTROL.md
- tests/tst_lslmoney.cpp
- tests/tst_labwatcher.cpp
- tests/tst_lslsteps19.cpp
- tests/tst_lslworld.cpp
- tests/data/scriptlab/scenarios.json

## What

WP-08 follow-up, "build all the missing LSL functions": the 67 functions of Linden Lab's `lsl-definitions` that the
sandbox does not run yet, in small groups, one pull request after the other. Every answer that was not measured in
real Second Life is labelled simulated; measurements of the rezless project (MIT, credited) are used where they exist.
Pathfinding (12) and god-mode functions (3) stay out on purpose. Group 1 here: colour conversion, notecard sync reads,
protected Linkset Data, per-link sound, render materials.
