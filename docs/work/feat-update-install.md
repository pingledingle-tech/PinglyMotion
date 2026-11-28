Branch: feat/update-install
Status: active
Pull request: pending
Files:
- src/updateinstall.*
- src/updateinstaller.*
- src/updatechecker.*
- src/updatenotificationdialog.*
- src/updatersettings.*
- src/aboutdialog.*
- src/logging.h
- src/CMakeLists.txt
- CMakeLists.txt
- tests/updateinstall/**
- translations/pinglymotion_en.ts
- docs/SECURITY_PRIVACY.md
- docs/RELEASE_SIGNING.md
- docs/TEACHING.md
- docs/packages/WP-03-audit-release-cleanup.md
- docs/STATUS.md

## What

WP-03, signed automatic update, part 3 of 4: after the user says "Update now", download the signed manifest and the file for this system, check signature and SHA-256, and install when PinglyMotion closes (AppImage swap on Linux, a helper script on Windows). The offer can be turned off in Help, About.
