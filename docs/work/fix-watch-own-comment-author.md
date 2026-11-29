Branch: fix/watch-own-comment-author
Status: active
Pull request: pending
Files:
- tools/watch.py
- tests/test_watch.py
- docs/DEV.md

## What

The watch reads its own comment (and the rerun counts in it) only when `github-actions[bot]` wrote it, so a copied marker in someone else's comment cannot change what it does.
