Branch: claude/project-thread-i2je42
Status: active
Pull request: pending
Files:
- tools/merge_lines.py
- tools/setup_clone.sh
- .gitattributes
- CLAUDE.md
- tests/test_work.py
- docs/packages/WISHES.md

## What

Stop merge conflicts piling up: the shared list files (STATUS.md, WISHES.md, PARKED.md,
next-beta.md) are merged line by line by a git merge driver, `tools/merge_lines.py sync`
updates a branch from main in one command, and CLAUDE.md gets the rule for jobs and the
merge queue. The project owner asked: «kan ikke du styre git mer aktivt slik at det ikke
blir så mye krøll?» (5 Dec 2026).
