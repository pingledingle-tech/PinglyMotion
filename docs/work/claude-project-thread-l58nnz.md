Branch: claude/project-thread-l58nnz
Status: active
Pull request: pending
Files:
- src/mathutil.h
- tests/mathutil/**
- CMakeLists.txt
- docs/DEV.md
- src/animcheck.cpp
- src/animcompare.cpp
- src/animexport.cpp
- src/animfile.h
- src/animimportconvert.cpp
- src/avatarprofile.cpp
- src/bodydescribe.cpp
- src/controlapi.cpp
- src/dingle.cpp
- src/footlock.cpp
- src/gltfimport.cpp
- src/handaxes.cpp
- src/handpose.cpp
- src/jointpositions.cpp
- src/librarycard.cpp
- src/motioncleanup.cpp
- src/motiondescribe.cpp
- src/retarget.cpp
- src/wornmesh.cpp

## What

Refactoring after the 4 Dec review, part 2: one shared copy of the small maths helpers (angle between rotations, rounding, finite vector, channel kind, joint list) instead of 2 to 7 local copies that did not all compute the same.
