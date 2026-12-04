Branch: claude/project-thread-l58nnz
Status: active
Pull request: pending
Files:
- src/animation.cpp
- src/animation.h
- src/animationview.cpp
- src/animationview.h
- src/avatarprofile.cpp
- src/avatarprofile.h
- src/bvh.cpp
- src/bvh.h
- src/bvhnode.cpp
- src/bvhnode.h
- src/controlindicator.cpp
- src/controlindicator.h
- src/handpose.cpp
- src/handpose.h
- src/helpermode.cpp
- src/helpermode.h
- src/pinglymotionwindow.h
- src/pinglymotionwindowfile.cpp
- src/scriptlab/labchannelmap.cpp
- src/scriptlab/labchannelmap.h
- src/scriptlab/labimprove.cpp
- src/scriptlab/labsubtabs.cpp
- src/scriptlab/labsubtabs.h
- src/scriptlab/lsl/luair.cpp
- src/scriptlab/lsl/luair.h
- src/scriptlab/lsl/sandbox.cpp
- src/scriptlab/lsl/sandbox.h
- src/scriptlab/lsl/world.cpp
- src/scriptlab/lsl/world.h
- src/timelinenotes.cpp
- src/timelinenotes.h
- src/updatechecker.cpp
- src/updatechecker.h

## What

Refactoring after the 4 Dec review, part 3: remove functions that nothing calls (found by linking every program and test with --gc-sections and checking each by hand), and a missing check in the old IK code (Animation::applyIK used a joint before checking that it exists).
