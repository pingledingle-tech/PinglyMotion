Branch: claude/project-thread-w0z1qz
Status: done
Pull request: #850
Files:
- tools/firestorm/lsl_questions_events.lsl
- tools/firestorm/lsl_questions_events.pinglytest.json
- tools/firestorm/README.md
- tests/test_lslref.py
- docs/packages/WP-08-script-test-cli.md

## What

A ready comparison test between Second Life and the sandbox for events and time (WP-08 task 40): a question script that says `LSLREF|` lines (forced delays, link message order and queue, state change, timer rate, listen limit), its sandbox test file and checks, and a step in `docs/testing/next-beta.md`. Not yet run in Second Life.

## Wishes

| 2026-12-10 | owner | A ready comparison test between Second Life and the sandbox, to measure how well the sandbox matches real Second Life («Lag en egen tråd som er klar», 10 Dec 01:04) | The sandbox's guesses about timing, event order and limits are checked against real Second Life, so a script that passes in the script checker behaves the same in-world | Done: question script `tools/firestorm/lsl_questions_events.lsl` with up to 35 questions and a step in next-beta.md, ready to run in Second Life (pull request 850, WP-08 task 40); not yet run in Second Life | [WP-08](WP-08-script-test-cli.md) |
