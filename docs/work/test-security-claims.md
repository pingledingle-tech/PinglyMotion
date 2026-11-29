Branch: test/security-claims
Status: done
Pull request: pending
Files:
- src/releaseinfo.*
- src/updatechecker.cpp
- tests/tst_control.cpp
- tests/tst_auroralink.cpp
- tests/tst_bento.cpp
- tests/smoke_control.py

## What

Automatic tests for claims in docs/SECURITY_PRIVACY.md that were only read in the code: the update check's User-Agent and 7-day timing, a new key on every start and the key file deleted when off, the control server and the Aurora link only on 127.0.0.1, the Aurora link off at start, no control server without --control, the window title, and the Script Lab watch writing nothing.
