Branch: claude/project-thread-vhfdm1
Status: active
Pull request: pending
Files:
- src/scriptlab/lsl/world.h
- src/scriptlab/lsl/world.cpp
- src/scriptlab/lsl/interp_events.cpp
- src/scriptlab/lsl/rlvworld.cpp
- src/scriptlab/lsl/lint.cpp
- src/scriptlab/lsl/builtins_detail_objects.h
- tests/tst_lsllint.cpp
- tests/tst_lslchat.cpp
- tests/test_pinglyscript.py
- tests/pinglyscript/chat_cut.*
- tests/pinglyscript/money_bump.*
- tools/agent/codes.json
- tools/slmeasure/slm_logger.lsl
- tools/slmeasure/tests/**
- tests/CMakeLists.txt
- tests/lsl*/**
- docs/SCRIPT_CLI.md
- docs/SCRIPT_LAB.md
- docs/packages/WP-08-script-test-cli.md

## What

Sandbox and script checker fixes learned from the project owner's Second Life chat log of 16 Dec 2026: script chat is cut after 1024 bytes as in Second Life, and the log now says so; a new lint warning for money paid from a collision event without a pause (one bump gives many collision events); a current `sim_version`; and the SL measure HUD's dump no longer loses the end of a message over 1024 bytes.

## Wishes

| 2026-12-16 | owner | Learn about Second Life from the owner's chat logs and fix what that shows in the sandbox («detter er fra logg verktøyet så du kan lære mer om sl til tools og andre ting», «og rett evt ting du finner i sandkassa») | Scripts that are tested in the sandbox behave more like in Second Life, and the script checker warns about mistakes seen in real products | Running: pull request pending | [WP-08](../packages/WP-08-script-test-cli.md) |
