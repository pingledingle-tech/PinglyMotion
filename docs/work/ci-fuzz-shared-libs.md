Branch: ci/fuzz-shared-libs
Status: done
Pull request: pending
Files:
- fuzz/CMakeLists.txt

## What

Issue 580 follow-up 2: the fuzz targets link the program's libraries (pinglymotion_core,
pinglymotion_shared, pinglymotion_monocypher, compiled with the fuzz flags in a fuzz build) instead of
listing program files by hand, so a new helper file no longer breaks the fuzz build.
