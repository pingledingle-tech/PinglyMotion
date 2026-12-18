Branch: claude/project-thread-u0feo9
Status: active
Pull request: pending
Files:
- src/scriptlab/lsl/interp.*
- src/scriptlab/lsl/interp_events.cpp
- src/scriptlab/lsl/sandbox.h
- src/scriptlab/lsl/sandbox_rez.cpp
- src/scriptlab/labcoverage.*
- src/figurehold.*
- src/mathutil.h
- src/easing.cpp
- src/posedescribe.cpp
- fuzz/fuzz_lsl.cpp
- fuzz/fuzz_slua.cpp
- tests/mathutil/**
- tests/animfile/CMakeLists.txt

## What

Audit 18 Dec, phase 2, step 2: remove verified dead code and two small duplicates. The script interpreter's
own run loop and input queue (Interpreter::runUntil, addInput, Input, deliverInput) were only used by the
fuzz targets since the Sandbox drives every script; the fuzz targets keep their Sandbox part, which already
sends chat and touch to the same script. Also unused: LabCoverage::lineWords, FigureHold::jointInScene and a
const Sandbox::avatarInventory. MathUtil::clamp01 replaces the copy in easing.cpp, and posedescribe uses
MathUtil::round2/round3 (no undefined behaviour from qRound on huge numbers). The animfile test no longer
compiles 14 program files a second time (it links pinglymotion_core, which has them). Nothing on screen
changes. Production code: 119 lines fewer.

## Wishes

| 2026-12-18 | owner | Full engineering audit, simplification and stabilisation of the whole repository, security first | Safer, smaller and easier to maintain program, with measured evidence | Running: phase 2 simplification, settings code 312 lines shorter (pull request 875, merged), dead code and small duplicates 119 lines (pull request pending) | - |
