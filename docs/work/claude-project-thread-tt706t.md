Branch: claude/project-thread-tt706t
Status: active
Pull request: pending
Files:
- src/cli/suite.*
- tests/test_pinglyscript_suite.py
- rlv-tools-template/README.md

## What

Optional git hook for the Test Center (the project owner's «Hook ja», 8 Dec 2026): `pinglyscript suite <folder> --install-hook` writes `.git/hooks/pre-push`, which runs `pinglyscript suite . --changed` before each push from that computer and stops the push when a test fails; `--remove-hook` takes it away. Never installed by itself, never over a hook pinglyscript did not write.

## Wishes

| 2026-12-08 | owner | Optional git hook for the Test Center: test what changed before each push («Hook ja», 8 Dec 14:32) | A broken script is caught before it is pushed, on the owner's own computer only; nothing runs when the computer is off | Running: pull request pending | [WP-08](../packages/WP-08-script-test-cli.md) |
