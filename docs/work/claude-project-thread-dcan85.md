Branch: claude/project-thread-dcan85
Status: active
Pull request: pending
Files:
- .github/workflows/release.yml
- tests/test_update_manifest_tool.py
- docs/site/release.json
- docs/download.html
- docs/index*.html

## What

Release v0.3.0-beta.4. The first tag run stopped before any job (startup_failure): the release workflow
calls build.yml and codeql.yml without the `pull-requests: read` permission their first jobs ask for.
Give it, and test that release.yml gives every permission the called workflows ask for. Afterwards the
website's download buttons switch to beta.4 (after the release is published).
