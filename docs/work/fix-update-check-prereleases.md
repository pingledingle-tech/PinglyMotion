Branch: fix/update-check-prereleases
Status: active
Pull request: pending
Files:
- src/releaseinfo.*
- src/updatechecker.*
- src/constants.*
- src/buildinfo.h.in
- CMakeLists.txt
- tests/tst_bento.cpp
- fuzz/CMakeLists.txt
- fuzz/fuzz_updatemanifest.cpp
- fuzz/updatemanifest.dict
- fuzz/corpus/updatemanifest/**
- fuzz/README.md
- docs/SECURITY_PRIVACY.md
- docs/DEV.md
- docs/packages/WP-03-audit-release-cleanup.md
- docs/STATUS.md

## What

WP-03, signed automatic update, part 2 of 4: the update check reads GitHub's list of releases, so it finds pre-releases (releases/latest answered 404 while every release is a pre-release), compares with the full release version including the beta number, and is off in the web build.
