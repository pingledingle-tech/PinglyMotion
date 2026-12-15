Branch: claude/project-thread-7mb8pc
Status: done
Pull request: #866
Files:
- src/scriptlab/lsl/sltiming.*
- src/scriptlab/lsl/world.h
- src/scriptlab/lsl/interp.h
- src/scriptlab/lsl/interp.cpp
- src/scriptlab/lsl/interp_events.cpp
- src/scriptlab/lsl/builtins_comm.cpp
- src/scriptlab/lsl/builtins_region.cpp
- src/scriptlab/lsl/builtins_detail_objects.h
- src/scriptlab/lsl/builtins_detail_prims.h
- src/scriptlab/lsl/control.cpp
- src/scriptlab/lsl/control_read.cpp
- src/scriptlab/lsl/sandbox.h
- src/scriptlab/lsl/sandbox_input.cpp
- src/scriptlab/lsl/sandbox_objects.cpp
- src/scriptlab/lua/sluahost.cpp
- src/CMakeLists.txt
- tests/tst_lsltiming.cpp
- tests/CMakeLists.txt
- tests/test_pinglyscript.py
- tests/tst_lslworld.cpp
- tests/tst_lslsteps19.cpp
- tests/tst_labwatcher.cpp
- tests/tst_lslmoney.cpp
- tests/tst_lslownobject.cpp
- tests/data/scriptlab/scenarios.json
- tools/slmeasure/tests/*.pinglytest.json
- examples/simscan/tests/*.pinglytest.json
- tests/pinglyscript/sl_timing.*
- tools/agent/make_schemas.py
- tools/agent/schemas/*
- fuzz/control.dict
- fuzz/scripttest.dict
- fuzz/corpus/control/61.json
- docs/SCRIPT_LAB.md
- docs/SCRIPT_CLI.md
- docs/CONTROL.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md

## What

Makes the Script Lab sandbox (and so pinglyscript) keep time more like a real Second Life region, from the project
owner's own measurements of 14 and 15 Dec 2026 (only the summary numbers; the logs stay private): a long event moves
the script's clock one server frame, OBJECT_SCRIPT_TIME follows a start/attach/crossing model, optional late timer
events and region dips from a seed, and a new `cross` input for region crossings. The project owner said «start 2»
(15 Dec 2026 01:52 Oslo) to point 2 of the measurement report.

## Wishes

| 2026-12-15 | owner | Use the measurement logs for the sandbox too («buke til sandkassa også», «eller lære om sl») | Script tests see the timing of a real region: busy events take a frame, late timers, region dips, crossings and script time | Done: frames and script time on by default, late timers, region dips and region crossings in tests (`timing` option, `cross` input), from the owner's measurements; pull request 866. Not modelled: dilation slowing timers, longer frames under load | [WP-08](../packages/WP-08-script-test-cli.md) |
