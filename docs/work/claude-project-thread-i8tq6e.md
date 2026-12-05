Branch: claude/project-thread-i8tq6e
Status: active
Pull request: pending
Files:
- fuzz/**
- .github/workflows/fuzz.yml
- src/bodyshape.*
- tests/bodyshape/tst_bodyshape.cpp
- docs/packages/WISHES.md
- docs/STATUS.md

## What

New fuzz targets for the readers the audit of 5 Dec (finding 4) found without random-input tests: SLua scripts (fuzz_slua), the body shape from a shape XML file, from Aurora and from body_shape.json (fuzz_bodyshape), and pinglyscript's test files for run and crawl (fuzz_scripttest). They run in the nightly Fuzz workflow like the others, so a crash or hang is found by the machine, not by users.
