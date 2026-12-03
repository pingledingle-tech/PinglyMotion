Branch: claude/project-thread-w4xpmf
Status: done
Pull request: #676
Files:
- tools/site/check_docs.py
- tools/prepush.py
- tests/test_site_docs_current.py
- docs/DEV.md
- docs/SCRIPT_CLI.md
- tools/ci/latest_changes.py
- tests/test_latest_changes.py

## What

pinglyscript is built again with every program build in the "latest" channel (it lags no more), the docs say so. Pre-push warning that the overview texts (work packages, STATUS, ROADMAP, PRODUCT, next-beta) are touched when the program (src, library, bin/data) changes, so the overviews are updated together with the app.
