Branch: claude/project-thread-ojy2jd
Status: active
Pull request: pending
Files:
- examples/simscan/
- tools/slmeasure/FORMAT.md
- tools/slmeasure/slmformat.py
- tools/slmeasure/tests/test_slmformat_scan.py
- tests/test_simscan.py
- tests/test_slmeasure.py
- tests/CMakeLists.txt

## What

Sim Analyzer HUD, job A1 of the script-limit plan (V1-V4): find every parcel on the 4 m land grid and check the
sum against the region's area and prim limit; coverage per parcel and per height; fixed object keys and a salted
owner hash so several exports can be merged; export in batches as SLM lines when the HUD's memory fills up.
FORMAT.md and slmformat.py describe and read the new lines.

## Wishes

| 2026-12-19 | owner | Better region measuring for a region near its script limit, general for every region, not just one («Ikke lag noe bare for dette. Men bruk dette til forbedring», «Lag alle og jobb», 19 Dec) | The sim analyser HUD finds every parcel, says how much it has not seen per parcel and height, and can measure a big region in one session without double rows | Running: part A1 (find all parcels, coverage per parcel and height, fixed keys, export in batches), pull request pending | [examples/simscan](../../examples/simscan/README.md) |
| 2026-12-19 | owner | See on a map where the region is measured and where not («Hva med å vite visuelt?», 19 Dec 23:24 Oslo): parcels and heights coloured by coverage, drawn from the exported data with no personal data | The owner sees at a glance which parts of a region, also the sky, are still unmeasured | Waiting: needs the owner's «start»; the export from part A1 holds the parcel and coverage lines it needs | [examples/simscan/LATER.md](../../examples/simscan/LATER.md) |
