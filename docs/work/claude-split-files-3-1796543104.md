Branch: claude/split-files-3-1796543104
Status: active
Pull request: pending
Files:
- src/pinglymotionwindow.cpp
- src/pinglymotionwindowscene.cpp
- src/pinglymotionwindowjoints.cpp
- src/pinglymotionwindowfields.cpp
- src/pinglymotionwindowfile.cpp
- src/pinglymotionwindowimport.cpp
- src/handstab.cpp
- src/handspanel.cpp
- src/handstabui.h
- src/retarget.cpp
- src/retargetmotion.cpp
- src/retarget_internal.h
- src/animationview.cpp
- src/animationviewinput.cpp
- src/animationviewdraw.cpp
- src/animationviewselect.cpp
- src/gltfimport.cpp
- src/gltfmeshopt.*
- src/gltfsource.cpp
- src/gltfimport_internal.h
- src/CMakeLists.txt
- tests/windowsource.h
- tests/documentsafety/tst_documentsafety.cpp
- tests/tst_animation.cpp
- tests/uxcolours/tst_uxcolours.cpp
- tests/viewtimeline/tst_viewtimeline.cpp
- tests/twofigures/tst_twofigures.cpp
- tests/animlayer/tst_animlayer.cpp
- tests/propedit/tst_propedit.cpp
- tests/camerahabits/tst_camerahabits.cpp
- tests/viewtools/tst_viewtools.cpp
- tests/oldmenus/tst_oldmenus.cpp
- tests/jointrings/tst_jointrings.cpp
- docs/DEV.md
- docs/packages/WISHES.md
- docs/STATUS.md

## What

Part 3 of splitting the source files over 1,200 lines (5 Dec audit): the main window (pinglymotionwindow.cpp,
pinglymotionwindowjoints.cpp, pinglymotionwindowfile.cpp), the 3D view (animationview.cpp), the Hands tab
(handstab.cpp), the retargeting core (retarget.cpp) and the glTF import (gltfimport.cpp) are moved into smaller
files. Tests that read the window's or the view's code read all their files. Pure move: no behaviour changes,
nothing on screen changes.
