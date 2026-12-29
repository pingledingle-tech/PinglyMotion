Branch: ping/project-thread-5964bl
Status: done
Pull request: #908
Files:
- docs/CONTROL.md
- docs/SCRIPT_CLI.md
- docs/SCRIPT_LAB.md
- docs/packages/WP-08-script-test-cli.md
- src/controlapi.cpp
- src/scriptlab/lsl/sltiming.cpp
- src/scriptlab/lsl/sltiming.h
- tests/pinglyscript/busy_region.json
- tests/pinglyscript/busy_region.lsl
- tests/pinglyscript/overloaded_region.json
- tests/test_pinglyscript.py
- tests/tst_lsltiming.cpp
- tools/agent/schemas/pinglycrawl.schema.json
- tools/agent/schemas/pinglytest.schema.json
- tools/mcp/commands.json
- docs/STATUS.md
- docs/work/**
- docs/packages/WISHES.md

## What

`"timing": "busy"` was measured in the worst region of ten, not in a normal busy one (the project owner pointed this out on
29 Dec 2026). It is now the ordinary busy region (89 percent), and the extreme is called `"overloaded"` (21 percent). WP-08 task 51.
