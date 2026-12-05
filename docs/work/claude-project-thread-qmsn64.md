Branch: claude/project-thread-qmsn64
Status: active
Pull request: pending
Files:
- src/helpermode.*
- src/selectedjointpanel.*
- src/timelineview.cpp
- src/pinglymotionwindow.cpp
- src/pinglymotionwindowbuild.cpp
- src/scriptlab/labeditor.*
- src/scriptlab/labwatcher.cpp
- src/scriptlab/rlvgate.cpp
- src/scriptlab/rlvbehaviours.h
- src/scriptlab/lua/sluascript.cpp
- src/scriptlab/lsl/interp.h
- src/scriptlabcontroller.h
- src/chainlines.h
- src/animfile.h
- src/motionscript.cpp
- tests/helpermode/tst_helpermode.cpp
- tests/selectedjoint/tst_selectedjoint.cpp
- tests/timelinerows/tst_timelinerows.cpp
- tests/tst_timelineview.cpp
- tests/guidance/tst_guidance.cpp
- tests/limbpull/tst_limbpull.cpp
- tests/scriptlabpanel/tst_labeditor.cpp
- translations/pinglymotion_en.ts
- docs/packages/WISHES.md
- docs/STATUS.md

## What

Audit 5 Dec, part 2: at first start one guide at a time (the helper steps aside while the welcome card is open, and the Selected joint panel leaves out the steps the helper's "Pick a joint" card already says), no easing row before the first key (its heading stood alone over the frame slider), all build warnings gone, and a Script Lab file larger than 4 MB is never cut on save (old finding R1a-02).
