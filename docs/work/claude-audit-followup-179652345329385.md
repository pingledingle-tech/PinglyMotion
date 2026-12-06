Branch: claude/audit-followup-179652345329385
Status: done
Pull request: #782
Files:
- src/versionnumber.cpp
- src/aiassistant.cpp
- tests/tst_bento.cpp
- tests/aiassistant/tst_aiassistant.cpp
- tests/tst_lslparser.cpp
- docs/mockup/index.html
- docs/VIDEO_GUIDE.md
- .github/workflows/build.yml
- .github/workflows/codeql.yml
- .github/workflows/release.yml
- .github/workflows/latest.yml
- .github/workflows/web.yml
- .github/workflows/scriptlab-web.yml
- .github/workflows/weekly-report.yml
- .github/dependabot.yml
- tools/ci/aqt-requirements.txt
- tools/ci/aqt-web-requirements.txt
- tools/third_party_check.py
- tests/test_ci_changes.py
- tests/test_third_party.py
- docs/THIRD_PARTY.md
- docs/README.md
- docs/packages/WISHES.md
- docs/STATUS.md

## What

Audit follow-up (owner «4 ja», «5 ja», «6 Dette må vi sikre, samt rutiner for at vi har oppdatert 3. part i alle ledd», 6 Dec 2026): old findings R1a-07 (version compare), R1b-03 (backup rights), R1c-02 (test on a 1 MiB stack), R5-03 (the build-skip rule is read from main), R5-08 (aqtinstall and its parts by SHA-256) with a routine for third-party parts (Dependabot for Python, a nightly check of hand-pinned parts, docs/THIRD_PARTY.md); the mockup shows the new first start; the video guide says the macOS app is XR Animator's, not PinglyMotion's.
