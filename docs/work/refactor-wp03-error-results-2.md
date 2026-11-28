Branch: refactor/wp03-error-results-2
Status: active
Pull request: pending
Files:
- src/animation.*
- src/bvh.*
- src/controlserver.*
- src/pinglymotionwindow.cpp
- src/pinglymotionwindowfile.cpp
- fuzz/fuzz_controlserver.cpp
- tests/tst_control.cpp
- tests/tst_bento.cpp
- tests/tst_roundtrip.cpp
- tests/animfile/**
- tests/documentsafety/**
- tests/easingtiles/**
- tests/handstab/**
- tests/propsinfile/**
- tests/timelineclip/**
- tests/timelinenotes/**
- tests/twofigures/**
- tests/undo/**
- translations/pinglymotion_en.ts
- docs/DEV.md
- docs/packages/WP-03-audit-release-cleanup.md

## What

WP-03 task 3 (issue 207), part 2: `Animation::saveBVH`, the BVH write functions and `ControlServer::start` / `writeConnectionFile` return result structs instead of using a `QString*` error parameter. No visible change.
