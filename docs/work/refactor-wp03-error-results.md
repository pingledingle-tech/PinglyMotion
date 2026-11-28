Branch: refactor/wp03-error-results
Status: active
Pull request: pending
Files:
- src/jointinfo.*
- src/pinglymotionwindowjoints.cpp
- src/scriptlab/labbeginner.*
- src/scriptlab/labguideview.*
- src/scriptlab/scriptlabpanelbeginner.cpp
- tests/tst_jointinfo.cpp
- tests/tst_jointlist.cpp
- tests/handstab/tst_handstab.cpp
- tests/scriptlabbeginner/tst_scriptlabbeginner.cpp
- docs/DEV.md
- docs/packages/WP-03-audit-release-cleanup.md

## What

WP-03 task 3 (issue 207), first part: JointInfo::load and the Script Lab example and folder functions return small result structs instead of using a `QString*` error parameter. No visible change. The save functions (Animation::saveBVH, the BVH writers) and ControlServer are left for a second PR, because the open WP-02 job claims the control files and tests/tst_control.cpp, which the save change must touch.
