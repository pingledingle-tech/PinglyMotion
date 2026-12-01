Branch: claude/project-thread-nbrpou
Status: active
Pull request: pending
Files:
- .github/workflows/latest.yml

## What

Fix the first run of the latest test build: the checksum check in the publish job refused the
Windows line ("<hash> *<name>" from Git Bash), so nothing was published. Earlier part: #654.
