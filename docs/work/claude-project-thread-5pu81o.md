Branch: claude/project-thread-5pu81o
Status: active
Pull request: pending
Files:
- src/scriptlab/lsl/crawl.*
- src/cli/pinglyscript.cpp
- tests/test_pinglyscript.py
- tests/pinglyscript/crawl_*
- docs/SCRIPT_CLI.md
- docs/CONTROL.md
- docs/packages/WP-29-menu-crawler.md
- docs/STATUS.md

## What

Menu crawler 2.0 (WP-29 task 2, plan PLAN_pinglyscript_testplattform_8des task 3): a coverage report of which
buttons were pressed and which were not, fewer fresh starts of the world per crawl (several presses in one run),
and less noise from `dialog-no-close` (the viewer's own Ignore button closes every dialog). Only the crawl block
of `src/cli/pinglyscript.cpp`, the crawl section of `docs/SCRIPT_CLI.md` and new test functions in
`tests/test_pinglyscript.py` change, so the lines do not meet pull request 831 (one shared world).

## Wishes

| 2026-12-08 | owner | Menu crawler 2.0: say which buttons were pressed, start the world again less often, less noise from dialog-no-close | Knows how much of the menus a crawl tested, faster crawls, fewer false findings | Running: pull request pending | [WP-29](../packages/WP-29-menu-crawler.md) |
