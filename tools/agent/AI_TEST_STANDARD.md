# AI test standard for Second Life scripts (pinglyscript)

The shared rules every AI agent follows when it writes, changes, checks or tests a Second Life script (LSL, SLua, or RLV lines in one) with the Pingly LSL/RLV Script Checker, `pinglyscript`. They hold for every agent (Claude, Codex, Antigravity, others), in every project, public or private. Version 1.1, 8 Dec 2026 (WP-08 item 32, the AI agent kit). Set-up: [README.md](README.md). Command reference: [docs/SCRIPT_CLI.md](../../docs/SCRIPT_CLI.md).

## 1. Get the tool and name its version

- Linux (also a cloud AI session): `bash tools/get_pinglyscript.sh --dir /tmp/pinglyscript-linux`. Windows: `get_pinglyscript.ps1` in this folder. Both check the SHA-256 of the download.
- Through MCP: `pinglyscript_mcp.py` in this folder (no PinglyMotion window needed).
- Write the full version (`pinglyscript --version`, or the MCP tool `pinglyscript_version`, for example `0.3.0-beta.9-13-497d0d1`) in every answer that reports a result.
- Read `pinglyscript capabilities --json` (MCP: `pinglyscript_capabilities`) once per task: it says which commands, codes, expect keys and languages this build has. Do not use what it does not list.

## 2. Where tests live

- A test file is `<name>.pinglytest.json`, next to the script `<name>.lsl` (or `.luau`, `.slua`), or in a `tests/` folder beside the scripts. A test with several objects names its scripts with `"file"` in `objects`.
- A menu crawl is `<name>.pinglycrawl.json`, found the same way. RLV scenarios are `*.rlvtest`.
- The schemas are in `schemas/` here: `pinglytest.schema.json` and `pinglycrawl.schema.json`. Check a new file against them (MCP: `pinglyscript_validate_test`) before you run it.
- `pinglyscript suite <folder>` finds all of them by these names. A file with another name is not run.

## 3. The order

1. `check` every script you touched; fix every `error`. Read the warnings (MCP `pinglyscript_explain <code>` says what a code means).
2. `rlv` when the script sends RLV lines (`llOwnerSay("@...")`).
3. `run` with a test file: inputs a person would give, and what must be true afterwards.
4. `crawl` when the script shows `llDialog` menus; read the coverage (`COVERAGE crawl: ...`) and the `NOT PRESSED` lines.
5. `cover`, then `mutate`, until the goals in section 5 are met.
6. `suite` on the whole folder last. It must end with `RESULT suite: PASS`.

## 4. What every test file has

- `{"no_errors": true}` in `expect`, so a run-time error, a debug-channel error, a lost input or a refused RLV line fails the test.
- At least one expectation about what the script must do (`said`, `state`, `restriction`, `dialog_buttons`, `log`, ...). `no_errors` alone proves only that nothing crashed.
- A fixed `seed` when it uses `"order": "shuffle"`, so the run can be repeated exactly.
- `seconds` long enough for every input and its answer (the `END` line says `waiting=` when events were still waiting).
- No secrets, real avatar names, real keys or private text: use made-up names and keys.

## 5. The test method (five rules)

1. **The fault first.** When you find a bug, write the test that shows it and see it fail, then fix the script and see the test pass. Keep the test. A crawl finding or a `suite-order` failure gives the inputs or the seed to put in that test.
2. **Coverage is a requirement.** `pinglyscript cover --test ...` (MCP: `pinglyscript_cover`) must show at least **70 % of the lines** of every script you wrote or changed run by its tests. Read the `NOT RUN`, `BRANCH` and `STATE` lines and add tests for what matters; say in your answer why a part stays untested.
3. **Mutants before a job is done.** Before you call a job finished, run `pinglyscript mutate --test ...` (MCP: `pinglyscript_mutate`): at least **80 % of the mutants killed**. For each `SURVIVED` line add the expectation that would notice it, or say why the change makes no difference (an equivalent mutant).
4. **Real Second Life answers win.** Where a recording from real Second Life exists (the reference answers in `reference/lsl/` and `reference/rlv/`, `known.txt`, chat logs from the question scripts in `tools/firestorm/`), the expectation follows the recording, not the sandbox or the wiki. When the sandbox differs from a recording, say so; never change a test to fit the sandbox against a recording.
5. **One command at the end.** `pinglyscript suite <folder>` runs everything and must end with `RESULT suite: PASS`. The goal is that suite also shows the coverage and fails when a goal of rules 2 and 3 is not met; until the build you use can do that (`pinglyscript suite --help`), run `cover` and `mutate` yourself before `suite` and report their numbers.

The numbers 70 and 80 are the project owner's starting goals (8 Dec 2026); a project may set others, and must then say so in its README.

## 6. Say how sure the answer is

- Name the level of each result: `syntax-checked` (check), `source-checked` (rlv), `simulated` (run, crawl, scenario, suite).
- Always say that a pass is a result in the sandbox, not in Second Life, and that the final script must be tested in Second Life.
- Say "verified in Second Life" only about something that was measured there. `pinglyscript` has `"live_verified": false`.
- `pinglyscript` runs SLua with Linden Lab's SLua engine; SLua itself is still beta in Second Life: say so for SLua results.
- If you could not run the tool, say so plainly and why. Never write "checked" or "tested" without a run.

## 7. Private projects

- Code, test files and results of a private project stay on its owner's computer: no copies into public repositories, issues, pull requests or chats outside the project.
- Do not use GitHub-hosted Actions or any other outside service to test a private project unless its owner asks for it. `suite` runs locally; its results stay in `.pinglytest/`, which git ignores.
- The MCP server only reads and writes inside the folders it was started with (`--root`). Start it with `--read-only` when the agent must not write.

## 8. Reporting

One short block per task: the tool version, the commands run, the last `RESULT` line of each (or the suite counts), the line coverage and mutation score, what failed and what you changed, the level, and the sentence that this is the sandbox, not Second Life.
