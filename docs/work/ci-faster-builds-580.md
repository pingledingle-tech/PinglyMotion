Branch: ci/faster-builds-580
Status: active
Pull request: pending
Files:
- .github/workflows/build.yml
- tools/ci/auto_merge.py
- tests/test_ci_auto_merge.py
- CMakeLists.txt
- cmake/test_locks.cmake
- tools/check_test_locks.py
- tests/test_check_test_locks.py
- docs/DEV.md

## What

Faster builds from the issue 580 audit: tests run four at a time (with locks for tests that
share a user file), pull requests no longer save their own compiler cache (main's caches stop
being pushed out of the 10 GB), smaller sanitizer cache (-g1), sanitizer build -j 4, Ninja on
Linux, ccache on Windows from the pinned GitHub zip instead of Chocolatey, the file tests run
once in the sanitizer job, and the run after a merge is only the quick Linux check.
