Branch: claude/project-thread-w4xpmf
Status: done
Pull request: #674
Files:
- CLAUDE.md
- README.md
- docs/STATUS.md
- docs/ROADMAP.md
- docs/PRODUCT.md
- docs/IDEAS.md
- docs/README.md
- docs/packages/**
- docs/testing/next-beta.md
- docs/work/*.md
- docs/work/archive/**
- tools/work.py
- tools/site/check_docs.py
- tools/ci/changes.py
- tests/test_work.py
- tests/test_site_docs_current.py
- tests/test_ci_changes.py
- tests/test_ci_auto_merge.py

## What

Text job: corrects the roadmap, status files, README and product text, archives finished job files, and tidies the ideas list (nine unlisted ideas go into PARKED.md, ranked by user value). Adds `tools/site/check_docs.py`, run by `tests/test_site_docs_current.py`, which fails when STATUS.md, the clip counts, the package statuses or the document index drift. STATUS.md no longer lists open pull requests (the list was stale as soon as one merged).
