Branch: claude/project-thread-9nxt7t
Status: done
Pull request: #859
Files:
- tools/slmeasure/
- tests/test_slmeasure.py
- tests/pinglyscript/CMakeLists.txt

## What

A measuring and logging kit for Second Life (`tools/slmeasure/`): scripts that the owner wears or puts on a
cart log memory, lag, region crossings and the region by themselves over time into the object's Linkset Data
(a ring buffer), and print the whole log as CSV lines on a chat command. A generator makes the fixed A/B
memory test scripts, and a reader takes the chat log or a CSV file, keeps it with the date in a folder outside
this repository (for example a private git repository), compares the memory tests with the script checker's
estimate and writes a report over time. Only code and empty templates are in this repository; no log, region
name, avatar name or key. Nothing leaves Second Life (no HTTP).

## Wishes

| 2026-12-14 | owner | «Lag et fullt ferdig logg system med alt!» – a measuring and logging kit for Second Life (memory, lag, region crossings, carts), stored on the object and read out later | The owner can see how scripts and carts behave in real Second Life over time and check the script checker's memory estimate against it | Done: tools/slmeasure/ with logger, pong, 23 generated memory tests, the reader slm.py (read, compare, report) and FORMAT.md (pull request 859); the owner's first run in Second Life is still to come | - |
| 2026-12-14 | owner | «Kanskje med hud ?» – a HUD with buttons for the loggers | The owner works the loggers on the body and on the cart from one menu and sees their answers without typing chat commands | Done: slm_hud.lsl (pull request 859) | - |
