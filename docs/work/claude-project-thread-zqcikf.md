Branch: claude/project-thread-zqcikf
Status: done
Pull request: #670
Files:
- src/updatechecker.*
- tests/updatecheck/**
- tests/CMakeLists.txt
- tests/test_security_claims.py
- cmake/test_locks.cmake
- .github/workflows/build.yml
- tools/ci/changes.py
- docs/SECURITY_PRIVACY.md
- SECURITY.md

## What

Automated tests for the claims in `SECURITY.md` and `docs/SECURITY_PRIVACY.md` that were marked "not tested": the update check's `Accept` header, its 1 MB limit, a failed check tried again, What's new before the check, the settings that are on by default, which source files may use the network, no update check in the web version, and the release files (`SHA256SUMS`, attestation). The text changes go in a later draft pull request on the same branch, which the project owner reads before it is merged.
