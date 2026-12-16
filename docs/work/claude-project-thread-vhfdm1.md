Branch: claude/project-thread-vhfdm1
Status: done
Pull request: #869
Files:
- src/scriptlab/lsl/world.h
- src/scriptlab/lsl/world.cpp
- src/scriptlab/lsl/interp_events.cpp
- src/scriptlab/lsl/builtins_detail_objects.h
- tests/tst_lsl*.cpp
- tools/slmeasure/slm_logger.lsl
- tools/slmeasure/tests/**
- docs/SCRIPT_LAB.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md

## What

Sandbox and script checker fixes learned from the project owner's Second Life chat log of 16 Dec 2026: script chat is cut after 1024 bytes as in Second Life, and the log now says so; a current `sim_version`; and the SL measure HUD's dump no longer loses the end of a message over 1024 bytes.

## Wishes

| 2026-12-16 | owner | Learn about Second Life from the owner's chat logs and fix what that shows in the sandbox («detter er fra logg verktøyet så du kan lære mer om sl til tools og andre ting», «og rett evt ting du finner i sandkassa») | Scripts that are tested in the sandbox behave more like in Second Life | Done: chat cut at 1024 bytes with a note, current sim_version, measure HUD dump in parts under 1024 bytes (pull request 869); a money-on-collision warning was built and removed again, the owner chose «B» (paying on bump is intended) | [WP-08](../packages/WP-08-script-test-cli.md) |
