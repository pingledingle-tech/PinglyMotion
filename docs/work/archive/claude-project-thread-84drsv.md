Branch: claude/project-thread-84drsv
Status: done
Pull request: #631
Files:
- reference/lsl/rezless.cases
- reference/lsl/rezless_known.txt
- tools/firestorm/check_rezless_cases.py
- tools/firestorm/README.md
- tests/test_rezlesscases.py
- tests/test_site_licence_notices.py
- tests/tst_lslpure.cpp
- tests/pinglyscript/CMakeLists.txt
- docs/rezless/**
- src/scriptlab/lsl/ast.cpp
- src/scriptlab/lsl/builtins_internal.h
- src/scriptlab/lsl/builtins_lists.cpp
- src/scriptlab/lsl/builtins_strings.cpp
- licenses/rezless-MIT.txt
- CREDITS.md
- THIRD_PARTY_NOTICES.md
- README.md
- docs/packages/WP-08-script-test-cli.md
- docs/work/claude-project-thread-84drsv.md

## What

WP-08 part 5b, from the project owner's wish to take in the measurements of the rezless project (MIT): 92 LSL
answers it reports for Second Life are written as cases and run in the sandbox (85 agreed after fixes, 7 listed as
unresolved); five sandbox rules were fixed (float text of zero, integer text over the limit, `llToUpper`, `llJson*`
details); the RLV command names are compared as a checklist; the SLua probe answers are kept as a table. All of it is
marked "from rezless, not measured by us".
