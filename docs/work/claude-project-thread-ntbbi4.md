Branch: claude/project-thread-ntbbi4
Status: done
Pull request: #829
Files:
- CLAUDE.md
- docs/work/README.md
- tools/work.py
- tools/ci/auto_merge.py
- tools/weekly_report.py
- tests/test_work.py
- tests/test_ci_auto_merge.py
- tests/test_weekly_report.py
- docs/packages/WISHES.md
- docs/STATUS.md

## What

Tidier branches and job files: the auto-merge workflow deletes the branch of a merged pull request (also old ones whose tip is the merged head), `work.py archive` finds the pull request of a done job file that still says "pending", and the nightly report lists branches without an open pull request, stale job files and the jobs running. CLAUDE.md gets the branch rules (descriptive names, branches after the merge, status edits ride in an existing pull request).
