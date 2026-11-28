Branch: fix/dingle-roundtrip-text-float
Status: active
Pull request: pending
Files:
- src/dingle.cpp
- tests/dingle/tst_dingle.cpp
- fuzz/corpus/dingle/good_fuzz_*

## What

Fixes two round-trip bugs found by fuzz_dingle (a .dingle file that reads did not read back the same after save):
the writer split characters above U+FFFF and lone surrogates into replacement characters, and the reader refused
the 9-digit form of the largest float (3.40282347e+38) that the writer itself prints. Adds regression tests and
corpus seeds.
