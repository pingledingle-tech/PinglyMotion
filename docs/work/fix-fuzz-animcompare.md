Branch: fix/fuzz-animcompare
Status: done
Pull request: #570
Files:
- fuzz/CMakeLists.txt
- docs/packages/WP-03-audit-release-cleanup.md
- docs/STATUS.md

## What

Puts `src/animcompare.cpp` back into the fuzz control target: a merge in the WP-03 signed update part 2 (pull request 557) dropped the line, so `fuzz_control` no longer links.
