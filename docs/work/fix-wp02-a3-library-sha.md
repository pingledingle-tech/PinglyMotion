Branch: fix/wp02-a3-library-sha
Status: active
Pull request: pending
Files:
- .gitattributes
- src/controlapi.cpp
- tests/tst_control.cpp
- tests/test_reference_library.py
- docs/CONTROL.md
- docs/REFERENCE_LIBRARY_SCHEMA.md
- docs/packages/WP-02-ai-scriptlab-tools.md
- docs/STATUS.md

## What

WP-02 task A3: library clips marked loadable were refused with "The clip's file does not match the library index". Cause: Windows line-end conversion (CRLF) on checkout changes each clip's size and SHA-256. Fix: keep `library/` unconverted in `.gitattributes`, and accept a CRLF copy that matches the index exactly once turned back into LF.
