Branch: feat/wp01-part-c-props-examples
Status: active
Pull request: #540
Files:
- src/animationview.*
- src/propedit.*
- src/propdelete.*
- src/CMakeLists.txt
- src/prop.*
- src/camera.*
- src/viewcolours.h
- src/pinglymotionwindow.cpp
- src/pinglymotionwindow.h
- src/pinglymotionwindowprops.cpp
- src/pinglymotionwindowbuild.cpp
- src/librarypanel.*
- src/libraryindex.*
- src/scriptlabcontroller*
- src/scriptlab/scriptlabpanel.h
- src/scriptlab/scriptlabpanel.cpp
- src/scriptlab/scriptlabpanelbeginner.cpp
- src/scriptlab/scriptlabpanellive.cpp
- src/scriptlab/scriptlabpanelview.cpp
- src/scriptlab/labbeginner.*
- tests/propedit/**
- tests/camerahabits/**
- tests/librarypanel/**
- tests/scriptlabbeginner/**
- tests/scriptlabpanel/tst_scriptlabdesign.cpp
- translations/pinglymotion_en.ts
- docs/packages/WP-01-ux-beta2.md
- docs/STATUS.md
- docs/testing/next-beta.md
- docs/SCRIPT_LAB.md
- docs/UX_DECISIONS.md
- docs/DESIGN_SYSTEM.md

## What

WP-01 Part C (props, 3D controls and examples, from the project owner's beta.2 test): Delete removes the
picked prop (a warning first when a Script Lab script uses it); in Script Lab the 3D view uses the
Second Life (Firestorm) camera and edit keys whatever camera habit is chosen, and a clicked prop blinks
briefly; the Library shows every example toy with props under Examples; Script Lab can remove an
example project and find more examples; and it can open a whole folder from the File menu and the
Live page.
