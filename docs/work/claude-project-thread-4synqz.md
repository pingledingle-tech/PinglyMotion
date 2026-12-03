Branch: claude/project-thread-4synqz
Status: active
Pull request: pending
Files:
- docs/site/**
- docs/index*.html
- docs/download.html
- tools/site/build_front.py
- tools/site/sync_release.py
- tests/test_site_release.py
- tests/test_site_landing.py
- docs/work/claude-project-thread-4synqz.md

## What
Switch the download buttons (front page in six languages, download page) from v0.3.0-beta.2 to the signed
v0.3.0-beta.3. The version now lives in docs/site/release.json, so the next release is one edit plus two scripts,
and a test fails when a page names another version.
