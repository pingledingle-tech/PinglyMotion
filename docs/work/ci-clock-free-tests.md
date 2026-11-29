Branch: ci/clock-free-tests
Status: done
Pull request: #598
Files:
- src/scriptlab/lsl/interp.*
- tests/lslclock.h
- tests/tst_lslinterp.cpp
- tests/tst_labfolder.cpp
- tests/tst_control.cpp
- cmake/test_locks.cmake

## What

Issue 580 follow-up 1: the three tests that failed only on a busy machine (control, lslinterp,
labfolder) no longer depend on how fast the machine is. The Script Lab real-time limit reads a clock
that tests can freeze or step (`lsl::WallClock`, `tests/lslclock.h`); the control server tests wait
for the server to act instead of measuring milliseconds.
