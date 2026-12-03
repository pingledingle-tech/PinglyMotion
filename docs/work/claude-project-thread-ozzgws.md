Branch: claude/project-thread-ozzgws
Status: active
Pull request: pending
Files:
- docs/packages/WP-12-foot-lock.md
- docs/packages/PARKED.md
- docs/STATUS.md
- src/footlock.*
- src/footlockopen.*
- src/importoptions.*
- src/retargetdialog.*
- src/menuspec.h
- src/pinglymotionwindow.h
- src/pinglymotionwindowbuild.cpp
- src/pinglymotionwindowfootlock.cpp
- src/CMakeLists.txt
- tests/footlock/**
- tests/importoptions/**
- tests/retargetdialog/**
- tests/menutexts/**
- docs/mockup/index.html
- docs/MANUAL*.md
- docs/manual*.html
- docs/PRODUCT.md
- docs/UX_DECISIONS.md
- docs/VIDEO_GUIDE.md
- docs/testing/next-beta.md
- translations/pinglymotion_en.ts

## What

WP-12, idea 2 of the parked list: foot lock in the program's own windows. The import window gets the choice "Keep the feet on the floor", and Edit > Keep the feet still runs the same lock on the open animation as one Undo step. The lock itself (src/footlock.*) already existed.
