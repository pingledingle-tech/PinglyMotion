Branch: claude/project-thread-5pe33g
Status: active
Pull request: (draft, opened right after the first push)
Files:
- .github/workflows/codeql.yml
- .github/workflows/strip-ai-lines.yml
- tools/watch.py
- tests/test_watch.py
- tools/strip_ai_lines.py
- tests/test_strip_ai_lines.py
- tests/test_get_pinglyscript.py
- src/handplant.h
- docs/DEV.md
- docs/CONTROL.md
- docs/packages/WISHES.md
- docs/work/**

## What

Fixes from the audit of 7 Dec 2026 (the report is kept outside the repository), part 1, nothing on screen:
the nightly CodeQL C++ run gets a time limit it fits in (150 minutes; stopped at 90 on 6 Dec) and the
watch says when a nightly CodeQL run fails or is stopped; the hourly Strip AI lines sweep also cleans pull
requests closed in the last 48 hours; a code comment no longer tells about a private clip library; the
test's fake programs get permissions 0700 (CodeQL alert 29). Old commits are not rewritten.
