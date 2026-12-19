Branch: claude/project-thread-ojy2jd
Status: done
Pull request: #895
Files:
- examples/simscan/
- tools/slmeasure/FORMAT.md
- tools/slmeasure/slmformat.py
- tests/test_simscan.py
- tests/test_slmeasure.py
- tests/CMakeLists.txt

## What

Sim Analyzer HUD, job A1 of the script-limit plan (V1-V4): find every parcel on the 4 m land grid and check the
sum against the region's area and prim limit; coverage per parcel and per height; fixed object keys and a salted
owner hash so several exports can be merged; export in batches as SLM lines when the HUD's memory fills up.
FORMAT.md and slmformat.py describe and read the new lines.

## Wishes

| 2026-12-19 | owner | Better region measuring for a region near its script limit, general for every region, not just one («Ikke lag noe bare for dette. Men bruk dette til forbedring», «Lag alle og jobb», 19 Dec) | The sim analyser HUD finds every parcel, says how much it has not seen per parcel and height, and can measure a big region in one session without double rows | Done: part A1 (find all parcels on the 4 m land grid and check the sum against the region's area, coverage per parcel and per 64 m height band, fixed keys and a salted owner hash, export in batches as SLM lines when memory fills; pull request 895). Part A2 waits for its own job | [examples/simscan](../../examples/simscan/README.md) |
| 2026-12-19 | owner | See on a map where the region is measured and where not («Hva med å vite visuelt?», 19 Dec 23:24 Oslo): parcels and heights coloured by coverage, drawn from the exported data with no personal data | The owner sees at a glance which parts of a region, also the sky, are still unmeasured | Waiting: needs the owner's «start»; the export from part A1 holds the parcel and coverage lines it needs | [examples/simscan/LATER.md](../../examples/simscan/LATER.md) |
| 2026-12-14 | owner | A sim analyser HUD to give away, with statistics and AI («Kan du lage den som hud jeg kan gi bort? Lag deg skikkelig bra. Verdens beste sim analyse hud med statistikk og KI», 14 Dec 03:40 Oslo) | Anyone in Second Life can see what makes a region slow or cluttered, follow it over time and get an AI's advice on what to tidy first, without changing anything | Done: version 1 merged (pull request 860); version 1.1 adds parcels, heights and export (pull request 895) | [examples/simscan](../../examples/simscan/README.md) |
| 2026-12-14 | owner | Later versions of the sim analyser HUD: built-in AI call (opt-in, privacy plan first), report as SLM lines, map as a picture, FPS warning, go-there button, several regions | More comfort and history once version 1 is tried in Second Life | Waiting: needs the owner's «start»; the AI call also needs the owner to read the privacy plan. Report as SLM lines is done in version 1.1 (pull request 895) | [examples/simscan/LATER.md](../../examples/simscan/LATER.md) |
