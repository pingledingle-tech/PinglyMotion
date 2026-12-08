Branch: claude/project-thread-jcu08b
Status: active
Pull request: pending
Files:
- src/cli/suite.cpp
- src/cli/pinglyscript.cpp
- tests/test_pinglyscript_suite.py
- tests/pinglysuite/covered/**
- rlv-tools-template/pinglysuite.json
- rlv-tools-template/README.md
- docs/SCRIPT_CLI.md
- CLAUDE.md
- docs/STATUS.md

## What

The test method for every LSL script (owner, 8 Dec 2026: «Lag en skikkelig solid og god oppsett»). `pinglyscript suite`
gets coverage and mutation goals from `"coverage"` in `pinglysuite.json` (and `--cover`, `--mutate`), so a project
fails its suite when its tests reach too few lines or miss too many mutants. The six rules of the method stand in
`docs/SCRIPT_CLI.md` ("The test method") and as one rule in `CLAUDE.md`, so every AI follows them. The RLV tools
template sets the goals (70 % lines, 80 % mutants killed).

## Wishes

| 2026-12-08 | owner | One solid test method and process for all tests («Men jeg mener generelt for alle tester. Metode og prosess», «Lag en skikkelig solid og god oppsett») | Every script gets tests that are measured, so weak tests are found before a fault reaches Second Life | Done: six rules in CLAUDE.md and docs/SCRIPT_CLI.md; `pinglyscript suite` fails when the coverage or mutation goals in `pinglysuite.json` are missed (pull request pending) | [WP-08](../packages/WP-08-script-test-cli.md) |
