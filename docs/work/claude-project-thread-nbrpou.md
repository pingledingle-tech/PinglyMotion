Branch: claude/project-thread-nbrpou
Status: done
Pull request: #654
Files:
- .github/workflows/latest.yml
- .github/workflows/build.yml
- tools/ci/latest_changes.py
- tests/test_latest_changes.py
- tests/tst_bento.cpp
- docs/DEV.md
- CLAUDE.md
- tools/ci/changes.py

## What

Fixed "latest" test downloads (Windows program, Linux program, pinglyscript for Linux) in an
unsigned pre-release with the tag `latest`, rebuilt after a push to main only for the kinds whose
files changed. The update check never offers it.
