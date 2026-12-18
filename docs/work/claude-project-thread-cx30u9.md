Branch: claude/project-thread-cx30u9
Status: active
Pull request: pending
Files:
- tools/slmeasure/slm.py
- tools/slmeasure/README.md
- tests/test_slmeasure.py
- tools/agent/get_pinglyscript.ps1
- tools/agent/README.md
- tests/test_security_claims.py

## What

Two security leftovers from the 14 Dec audit, still open in the 18 Dec full audit (points B and C):
`slm.py read --push` now pushes only to a folder on this PC or a GitHub repository that is not public
(checked before anything is written), and `get_pinglyscript.ps1` takes a release only when the release's
update manifest carries a valid Ed25519 signature of the key in `src/updatekey.h` (the test build "latest"
is not signed and says so). Tests: `tests/test_slmeasure.py`, `tests/test_security_claims.py`.

## Wishes

| 2026-12-18 | owner | «PinglyMotion – Full Engineering Audit, Simplification and Stabilization» (security first) | Private SL logs cannot be pushed to a public repository by mistake, and the Windows installer refuses a changed release | Running: SL log push checks the repository is private, Windows installer checks the release signature (pull request pending) | - |
