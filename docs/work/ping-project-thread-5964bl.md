Branch: ping/project-thread-5964bl
Status: active
Pull request: pending
Files:
- CREDITS.md
- docs/CONTROL.md
- docs/SCRIPT_CLI.md
- docs/SCRIPT_LAB.md
- docs/packages/WP-08-script-test-cli.md
- examples/simscan/tests/people_hud.pinglytest.json
- examples/simscan/tests/simscan_people_edges.pinglytest.json
- src/cli/pinglyscript.cpp
- src/controlapi.cpp
- src/scriptlab/labimproveview.cpp
- src/scriptlab/labweight.cpp
- src/scriptlab/lsl/builtins_detail_prims.h
- src/scriptlab/lsl/builtins_lists.cpp
- src/scriptlab/lsl/builtins_region.cpp
- src/scriptlab/lsl/control.cpp
- src/scriptlab/lsl/control_read_world.cpp
- src/scriptlab/lsl/interp.cpp
- src/scriptlab/lsl/interp.h
- src/scriptlab/lsl/lint.cpp
- src/scriptlab/lsl/memmodel.cpp
- src/scriptlab/lsl/memmodel.h
- src/scriptlab/lsl/parser.cpp
- src/scriptlab/lsl/sandbox.cpp
- src/scriptlab/lsl/sandbox.h
- src/scriptlab/lsl/sandbox_input.cpp
- src/scriptlab/lsl/sandbox_internal.h
- src/scriptlab/lsl/sandbox_objects.cpp
- src/scriptlab/lsl/sltiming.cpp
- src/scriptlab/lsl/sltiming.h
- src/scriptlab/lsl/soak.cpp
- src/scriptlab/lsl/soak.h
- src/scriptlab/lsl/world.cpp
- src/scriptlab/lsl/world.h
- tests/pinglyscript/busy_region.json
- tests/pinglyscript/busy_region.lsl
- tests/pinglyscript/region_mainland.json
- tests/pinglyscript/same_name_listed.json
- tests/pinglyscript/same_name_touched.lsl
- tests/scriptlabpanel/tst_labimproveview.cpp
- tests/test_pinglyscript.py
- tests/test_pinglyscript_slua.py
- tests/tst_labweight.cpp
- tests/tst_lslanswers.cpp
- tests/tst_lslavatar.cpp
- tests/tst_lsllint.cpp
- tests/tst_lslmemory.cpp
- tests/tst_lslparcels.cpp
- tests/tst_lslparser.cpp
- tests/tst_lslregion.cpp
- tests/tst_lsltiming.cpp
- tests/tst_lslworld.cpp
- tools/agent/codes.json
- tools/agent/make_schemas.py
- tools/agent/schemas/pinglycrawl.schema.json
- tools/agent/schemas/pinglytest.schema.json
- tools/mcp/commands.json
- translations/pinglymotion_en.ts
- translations/pinglymotion_ja.ts
- translations/pinglymotion_zh_CN.ts
- docs/STATUS.md
- docs/work/**
- docs/packages/WISHES.md

## What

The script checker's wrong answers that rest on facts, WP-08 task 51: the project owner, 29 Dec 2026 18:58 Oslo:
«Jeg vil ha alt rettet hvis det er basert på fakta». Follows pull request 906.

## Wishes

| 2026-12-29 | owner | Fix everything in the 29 Dec script checker analysis that rests on facts («Jeg vil ha alt rettet hvis det er basert på fakta») | A green script check means more, because the known wrong answers are gone | Done: the OpenCollar fixes (PR 906), then WP-08 task 51: event names, wrong answers, busy regions, land limits, memory estimate, script count | [WP-08](../packages/WP-08-script-test-cli.md) |
