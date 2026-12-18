Branch: claude/project-thread-u0feo9
Status: active
Pull request: pending
Files:
- src/usersettings.*
- src/settings.*
- src/CMakeLists.txt
- tests/usersettings/**
- tests/animfile/CMakeLists.txt

## What

Audit 18 Dec, phase 2 (simplify code and remove duplicates), step 1: UserSettings keeps its values in one
file-local struct and reads and writes the plain settings through small tables (key, value when missing,
getter, setter) instead of one hand-written line per key in two places; the ~120 private static members
and key strings leave the header. Settings, a QObject that only forwarded eight calls to a QSettings
member, becomes a QSettings subclass with only a constructor. Same keys, same values, same file: a new
characterization test pins every key name and value and passed on the old code first. Nothing changes on
screen. Production code: about 310 lines fewer.

## Wishes

| 2026-12-18 | owner | Full engineering audit, simplification and stabilisation of the whole repository, security first | Safer, smaller and easier to maintain program, with measured evidence | Running: phase 2 simplification, settings code about 310 lines shorter (pull request pending) | - |
