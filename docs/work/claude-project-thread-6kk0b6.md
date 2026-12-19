Branch: claude/project-thread-6kk0b6
Status: active
Pull request: pending
Files:
- examples/simscan/simscan_people.lsl
- examples/simscan/simscan_ui.lsl
- examples/simscan/simscan_export.lsl
- examples/simscan/simscan_core.lsl
- examples/simscan/simscan_land.lsl
- examples/simscan/*.md
- examples/simscan/tests/
- tools/slmeasure/FORMAT.md
- tools/slmeasure/slmformat.py
- tests/test_simscan.py

## What

Sim Analyzer HUD 1.2, job A2 of the script-limit plan (V5, V7, V8, V9): what each avatar wears, counted per avatar
with no names or keys (A1, A2 ...); owner mode, the land impact of each owner on every parcel from
llGetParcelPrimOwners when the wearer has the rights; a page of running against stopped scripts, stopped per model;
and a guide to the true numbers in the viewer (Active Scripts, Script Info, Top Scripts) with the test that shows
whether stopped scripts count. New export lines SA, SW and SN, read by slmformat.parse_scan.

## Wishes

| 2026-12-19 | owner | Better region measuring for a region near its script limit, general for every region, not just one («Ikke lag noe bare for dette. Men bruk dette til forbedring», «Lag alle og jobb», 19 Dec) | The sim analyser HUD finds every parcel, says how much it has not seen per parcel and height, and can measure a big region in one session without double rows | Running: part A2 (scripts worn per avatar, owner mode, running and stopped scripts, guide to the true numbers) in this job | [examples/simscan](../../examples/simscan/README.md) |
