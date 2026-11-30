ID: WP-08
Title: Script Test Command Line (pinglyscript)
Status: running
Owner-approved: yes
Priority: 8
Reason: The project owner approved parts 1 and 2 on 30 Nov 2026 («1 og 2, bygg på det vi har») and the rest of the plan on 30 Nov 2026 16:21 Oslo («Ok kjør på billigst måte»). Comparing LSL with real Second Life and the upkeep part wait for the owner.

## Tasks

- [x] 1. Command-line tool `pinglyscript` on the existing Script Lab core, no new interpreter: `check` (compile errors and lint), `run` (the sandbox with a JSON test file and expectations), `rlv` (RLV lines), `scenario` (`.rlvtest`); plain answers with file, line, column and a code, `--json`, exit codes 0/1/2; the help says the sandbox is a simulation, not Second Life ([SCRIPT_CLI.md](../SCRIPT_CLI.md))
- [x] 2. Pack the tool next to the program in the pull-request zip and the release zip (the release's SHA-256 sums and signature cover it), and `pinglyscript capabilities --json`: version, commands, codes, expect keys, how many LSL functions run. Not in the AppImage (it has one entry point); the tool is built from source on Linux
- [x] 3. Ready GitHub set-up in the shared workflow that the template `rlv-tools-template/` calls: `pinglyscript check` on every `.lsl` file and `run` on every `*.pinglytest.json`, with findings as GitHub annotations on the right line (`tools/ci/pinglyscript_annotate.py`); read-only permissions, a time limit, no secrets (changes workflow files, so no `auto-merge` label)
- [x] 4. Labels on the answers, how sure each is: `syntax-checked` (check), `source-checked` (rlv: compared with RLVa's source and the RLV specification), `simulated` (run, scenario), `runtime-unsupported` for a function the sandbox does not run yet; nothing is called live-verified until part 5 has real answers
- [x] 5. The question script for Second Life and the comparison, built: `tools/firestorm/lsl_questions.lsl` (43 questions: numbers and text, strings and lists, the length of a message, how long `llSleep` and `llDialog` wait), `tools/firestorm/compare_lsl_chat.py` (runs the same script in the sandbox and lists SAME, DIFFERENT, ONLY-SL, ONLY-BOX), `reference/lsl/known.txt` (fixed, deliberate, unresolved), test `tests/test_lslref.py`
- [x] 5a. Measurements of the rezless project (MIT, "from rezless, not measured by us") taken in on 30 Nov 2026 («Vi kan lagre lua svarene i en tabbel? Til senere. Men også a of be»): 92 LSL answers in `reference/lsl/rezless.cases` run in the sandbox by `tools/firestorm/check_rezless_cases.py` (85 agree, 7 about malformed JSON are listed as unresolved in `reference/lsl/rezless_known.txt`; fixed on the way: text of zero and tiny negative floats, integer text over the limit, `llToUpper`, details of `llJson*`); the RLV command names compared as a checklist (`docs/rezless/rlv-checklist.md`: all RLVa commands rezless lists as enforced are known, 5 names it lists as unsupported are not); the SLua probe answers kept as a table, not connected to anything (`docs/rezless/slua-measurements.md`)
- [x] 5c. The RLV checklist checked against the code on 30 Nov 2026: 49 of the 57 names are known in the default (RLVa) mode, `--mode rlv` leaves them out on purpose (it follows the RLV wiki), and 8 are unknown in both; the checklist page says so now. Nothing was added to plain RLV mode because the only source for «Kokua runs it» is rezless's list, which did not probe Kokua. Waiting for the project owner: which of the 25 names Kokua really runs (a short test in Kokua, or Kokua's source)
- [ ] 5b. Waiting: the project owner runs the script once in Firestorm (optional, about 5 minutes, steps in `docs/testing/next-beta.md`) and gives the chat to an AI; the differences are fixed or listed, and until then LSL answers stay `simulated`. Same open item as in WP-07
- [ ] 6. Waiting: upkeep and bug hunting: the automatic tests run on every change (they already do in CI), and every bug found in the tool or the sandbox gets a test that fails first, then the fix (the rule of WP-07, "Rule for who is right")

- [ ] 7. Build the 67 LSL functions the sandbox does not run yet (everything except the 12 pathfinding and 3 god-mode functions), in groups, one pull request after the other; every answer labelled simulated unless rezless measured it ([LSL_GAP_FUNCTIONS.md](../LSL_GAP_FUNCTIONS.md)). Approved by the project owner on 30 Nov 2026 18:01 Oslo («Vi skal ha alt!!!!!!!» and «Start alt»). Groups: 1 colour, notecards, protected data, link sound, materials (18); 2 sky and sun (19); 3 damage and health, sitting; 4 rez, inventory and ownership, experience, game control, viewer and world, RSA signature

## Background

The plan was written on 30 Nov 2026 after a review of the existing code (Drive notes `FUNN_skripttest_motor.md` and `PLAN_skripttest_cli.md`). The LSL interpreter (447 of 526 functions run), the RLV core and the `.rlvtest` format already existed, so each part is a thin layer on top. Rough estimate: 2 to 3 hours of work for parts 1 to 4, 3 to 4 hours from start to merged because of the checks.

Not in this package: running SLua, a remote MCP server on the internet.
