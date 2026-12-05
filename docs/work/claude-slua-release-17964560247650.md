Branch: claude/slua-release-17964560247650
Status: active
Pull request: pending
Files:
- .github/workflows/release.yml
- .github/workflows/latest.yml
- .github/workflows/build.yml
- licenses/SLua-MIT.txt
- THIRD_PARTY_NOTICES.md
- CREDITS.md
- tests/test_site_licence_notices.py
- docs/DEV.md
- docs/packages/WP-20-slua-checker.md
- docs/packages/WISHES.md
- docs/STATUS.md
- docs/work/claude-slua-release-17964560247650.md

## What

WP-20 part 3a: the SLua engine in the release builds (Windows zip, Linux AppImage) and the
latest test build, so the shipped program and pinglyscript check and run SLua scripts instead of
saying "SLua is not in this build". The SLua licence text ships in the packages. The release
workflow keeps its signing and checks; nothing is published by this change. Part 3b (the web
Script Lab page) follows separately.
