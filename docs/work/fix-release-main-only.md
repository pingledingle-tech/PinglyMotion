Branch: fix/release-claude-codeql
Status: done
Pull request: pending
Files:
- .github/workflows/release.yml

## What

A release is only built from a commit that is on main, and the publish job uses the environment `release` so the project owner can require an approval there.
