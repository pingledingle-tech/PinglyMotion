Branch: claude/project-thread-mn4yif
Status: active
Pull request: #722
Files:
- src/webfiles.*
- src/CMakeLists.txt
- src/pinglymotionwindow.h
- src/pinglymotionwindow.cpp
- src/pinglymotionwindowfile.cpp
- src/pinglymotionwindowprops.cpp
- src/pinglymotionwindowlayer.cpp
- src/pinglymotionwindowjoints.cpp
- src/pinglymotionwindowaurora.cpp
- src/scriptlab/scriptlabpanellive.cpp
- src/scriptlab/labguideview.cpp
- tests/webfiles/**
- tests/CMakeLists.txt
- tools/web/**
- .github/workflows/web.yml
- docs/DEV.md
- docs/packages/WP-05-web-and-slua.md
- docs/packages/WISHES.md
- docs/STATUS.md
- docs/testing/next-beta.md
- translations/pinglymotion_en.ts

## What

WP-05, the rest of the program in the browser: every file the program opens or saves
(open, save, import, export for Second Life, props, mesh props, dance layer, second figure)
works through the browser's upload and download; desktop-only parts give a plain message;
the web test opens, saves and exports a file in headless Chromium. Publishing the page is not part of it.
