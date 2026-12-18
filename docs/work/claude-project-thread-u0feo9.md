Branch: claude/project-thread-u0feo9
Status: active
Pull request: pending
Files:
- tests/CMakeLists.txt
- tests/aboutdialog/CMakeLists.txt
- tests/animimportconvert/CMakeLists.txt
- tests/dialogfit/CMakeLists.txt
- tests/emptystate/CMakeLists.txt
- tests/gltfimportdialog/CMakeLists.txt
- tests/guidance/CMakeLists.txt
- tests/helpermode/CMakeLists.txt
- tests/linedraw/CMakeLists.txt
- tests/propsinfile/CMakeLists.txt
- tests/reasonline/CMakeLists.txt
- tests/scriptlabbeginner/CMakeLists.txt
- tests/scriptlabcontroller/CMakeLists.txt
- tests/scriptlabpanel/CMakeLists.txt
- tests/selectedjoint/CMakeLists.txt
- tests/setupdialog/CMakeLists.txt
- tests/updatecheck/CMakeLists.txt
- tests/updateinstall/CMakeLists.txt

## What

Audit 18 Dec, phase 2, step 3: 21 test programs compiled 66 program files a second time, although the same
files are already built into the static library pinglymotion_app. They now link the library instead, as the
mainwindow and tooltips tests already did: 66 fewer compile steps in every full build (876 to 810 objects;
with the animfile test in pull request 876 80 fewer), on each CI platform. Two tests keep their own copies on
purpose: keyboardfocus has a stand-in 3D view, and glsurface builds its widget with PINGLYMOTION_GL_IMAGE.
No program code changes.

## Wishes

| 2026-12-18 | owner | Audit phase 2: simplify code and remove duplicates and dead code («Ikke stopp med slike ting, beslutt og kjør videre selv») | Less code to maintain and cheaper builds, same behaviour | Running: settings code 312 lines shorter (pull request 875), dead code and small duplicates 119 lines (pull request 876), 80 fewer compile steps per build (pull request 876 and pending) | - |
