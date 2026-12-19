Branch: claude/project-thread-efulm4
Status: done
Pull request: pending
Files:
- tools/slmeasure/slmscan.py
- tools/slmeasure/slm.py
- tools/slmeasure/README.md
- tests/test_slmscan.py
- tests/CMakeLists.txt

## What

Job B of the script-limit plan (V6 and the coverage map): `slm.py scan` joins the Sim Analyzer's exports, removes
repeats, and writes a report (estimate with a range, land impact not seen, room not found, what the rest must hold
to reach a number, gain per removal per model, coverage) and a one-page coverage map from the export data (no names).
Reads only. `slm.py read` now also keeps exports that hold no logger rows.

## Wishes

| 2026-12-19 | owner | See on a map where the region is measured and where not («Hva med å vite visuelt?», 19 Dec 23:24 Oslo): parcels and heights coloured by coverage, drawn from the exported data with no personal data | The owner sees at a glance which parts of a region, also the sky, are still unmeasured | Done: `slm.py scan` writes a one-page map of the 8 x 8 squares of 32 m coloured by scripts seen, hatched where never scanned, plus the scanned heights (pull request pending). Parcel borders are not in the export, so the map shows squares, not parcels | [tools/slmeasure](../../tools/slmeasure/README.md) |
| 2026-12-19 | owner | The reader does the arithmetic itself (V6 of the script-limit plan, «Lag alle og jobb», 19 Dec 22:22 Oslo) | Merges exports, removes repeats, gives an estimate with a range per parcel and says which models give the most per removal, in a minute instead of by hand | Done: `slm.py scan` (pull request pending) | [tools/slmeasure](../../tools/slmeasure/README.md) |
