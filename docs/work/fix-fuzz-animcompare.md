Branch: fix/fuzz-animcompare
Status: done
Pull request: pending
Files:
- fuzz/CMakeLists.txt

## What

Puts `src/animcompare.cpp` back into the fuzz control target: a merge in the WP-03 signed update part 2 (pull request 557) dropped the line, so `fuzz_control` no longer links.
