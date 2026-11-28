Branch: ci/wp03-deeper-fuzzing
Status: active
Pull request: pending
Files:
- .github/workflows/fuzz.yml
- fuzz/fuzz_anim.cpp
- fuzz/CMakeLists.txt
- fuzz/README.md
- docs/packages/WP-03-audit-release-cleanup.md

## What

WP-03 task 5: the nightly fuzz run keeps its found inputs between runs, limits time and memory per input, and `fuzz_anim` also converts accepted `.anim` files onto the skeleton.
