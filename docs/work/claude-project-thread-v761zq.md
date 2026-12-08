Branch: claude/project-thread-v761zq
Status: active
Pull request: pending
Files:
- CLAUDE.md
- docs/work/README.md
- tools/work.py
- tests/test_work.py
- .github/pull_request_template.md

## What

Up to five parallel jobs without more CI: `work.py preflight` finds file conflicts before a job starts, `work.py capacity` sets today's limit (2 to 5) from merge conflicts, failed builds and the CI queue, `work.py gitslot` keeps git network operations at two at once, and wish rows live in the job file and are folded into WISHES.md after the merge (WISHES.md caused 51 of 75 updates from main since 5 Dec).

## Wishes

| 2026-12-08 | owner | Higher parallelism without lower quality: up to five jobs at once when independent, at most two git operations at once, conflict check before a job starts, one merge queue, shared lists coordinated, fewer commits and CI runs, limit that adapts («Optimaliser utviklingsmetoden for høyere parallellitet», 8 Dec 09:35) | More jobs finish per hour without more merge conflicts or CI runs | Done: `work.py preflight`, `capacity` and `gitslot`; wish rows ride in the job file and are folded into WISHES.md after the merge; CLAUDE.md "Parallel jobs", "Merge queue", "Fewer CI runs" (pull request pending). Branch deletion was done by the branch job (pull request 829) | - |
