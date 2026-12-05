Branch: claude/project-thread-fp2hqu
Status: active
Pull request: pending
Files:
- .github/workflows/strip-ai-lines.yml
- tools/strip_ai_lines.py
- tests/test_strip_ai_lines.py
- docs/packages/WISHES.md

## What

The Strip AI lines workflow has not started for pull request texts since 3 Dec 2026:
GitHub blocks `pull_request_target` in public repositories since 2 Dec, so every run
ended as startup_failure. Switch to `pull_request` (branches of this repository),
add an hourly sweep of open pull requests, and let a manual run clean closed pull
requests by number, so the texts of pull requests 707-767 can be cleaned.
