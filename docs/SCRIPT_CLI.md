# pinglyscript: check and run Second Life scripts from the command line

`pinglyscript` is a small program without a window. It checks LSL scripts, runs one script (or a few objects) in the Script Lab sandbox with a test file, checks RLV lines, and runs `.rlvtest` scenarios. It is made for AI tools and scripts: every answer is plain text with file, line, column and a fixed code, or JSON with `--json`.

It uses the same code as the Script Lab in the program (`src/scriptlab/`): the LSL parser and lint behind `lsl_check` and `lsl_lint`, the interpreter and sandbox behind `lsl_run`, the RLV parser and table, and the `.rlvtest` recipes. There is no second interpreter, so the program, the control commands and this tool give the same answers. Source: `src/cli/pinglyscript.cpp`. Tests: `tests/test_pinglyscript.py` (ctest `pinglyscript`) with the files in `tests/pinglyscript/`.

**The sandbox is a simulation, not Second Life.** `run` and `scenario` use a simulated clock and a simulated world. About 450 of Second Life's 526 LSL functions run; the others stop the script with `runtime-unsupported`. A script that passes here can still behave differently in Second Life. Test the final script there too.

Work package: [WP-08](packages/WP-08-script-test-cli.md) (approved by the project owner on 30 November 2026). Not part of it: running SLua.

## Build

It is built with the program, on Linux and Windows, and needs only QtCore (no display):

```
cmake -S . -B /tmp/build
cmake --build /tmp/build --target pinglyscript
/tmp/build/src/pinglyscript help
```

## Linux

Every pull-request run of `build.yml` also makes the artifact `pinglyscript-linux`: a folder with the program, its libraries and a start script, `./pinglyscript help`. It needs no window and no installed Qt, only the C library of the machine. For an AI that works on Linux (the Windows `.exe` does not run there). It is not in the release yet.

## Commands

| Command | What it does |
|---|---|
| `pinglyscript check <file.lsl> ... [--strict] [--json]` | Compiles each script as Second Life does (errors) and adds the lint warnings. Nothing runs. |
| `pinglyscript run <file.lsl> [--test <test.json>] [--seconds N] [--mode rlva\|rlv] [--json]` | Runs the script in the sandbox (default 10 simulated seconds), prints the event log and checks the test file's expectations. |
| `pinglyscript run --test <test.json> ...` | The same with several objects, given in the test file. |
| `pinglyscript rlv <file> ... [--mode rlva\|rlv] [--strict] [--json]` | Checks RLV lines: a text file with one `@` line per line (`#` and `//` lines are skipped), or the `llOwnerSay("@...")` text of a `.lsl` script. |
| `pinglyscript scenario <file.rlvtest\|folder> ... [--objects <folder>] [--mode rlva\|rlv] [--json]` | Runs `.rlvtest` scenarios, as `pinglymotion_rlvtest` does ([SCRIPT_LAB.md](SCRIPT_LAB.md), "Tests with pass or fail"). |
| `pinglyscript capabilities [--json]` | What this build can do: version, commands, codes, lint ids, expect keys, the levels, and how many LSL functions run in the sandbox. |
| `pinglyscript help` | The short help, which also says that the sandbox is a simulation. |

The file name `-` reads standard input (`check`, `run`, `rlv`). `--mode` picks the RLV dialect: `rlva` (RLVa as in Firestorm, the default) or `rlv` (the RLV specification and Kokua). `--strict` makes warnings fail too.

## Output

One finding per line, then one last line that starts with `RESULT` and ends with the level in brackets (see "How sure an answer is" below):

```
bad.lsl:6:21: error compile: Cannot set the integer x to a string.
bad.lsl:7:9: error compile: There is no function named llFoo.
RESULT check: FAIL (2 errors, 0 warnings in 1 file) [syntax-checked]
```

The form is `<file>:<line>:<column>: <error|warning> <code>: <message>`. A finding about the whole file has no line and column (`missing.lsl: error file: ...`). `run` also prints the simulation note first, one `LOG t=<seconds> <type> key=value ...` line per log entry, an `END` line (time, stopped, state, timer, open listens), `RLV held:` with the restrictions held at the end, and `EXPECT ok expect <n> {...}` for each met expectation.

Codes:

| Code | Meaning |
|---|---|
| `compile` | The script does not compile (as in Second Life). Error. |
| `not-simulated` | Valid LSL that the sandbox does not run yet (a function or an event). Warning. |
| a lint id | Valid LSL that is most likely a mistake: `unused-local`, `unused-param`, `unused-global`, `unused-function`, `shadowed`, `unreachable`, `assign-in-condition`, `empty-body`, `self-assign`, `list-compare`, `divide-by-zero`, `deprecated`. Warning. |
| `rlv-syntax`, `rlv-unknown`, `rlv-param` | An RLV line that is badly formed, a behaviour the viewer does not know, a parameter or option the behaviour does not take. Error. |
| `rlv-option` | An option value that does not fit (RLVa mode only), for example a word where a key belongs. Warning. |
| `runtime-error`, `runtime-limit` | The script stopped while running: a run-time error, or a limit (memory, list length, time). Error. |
| `runtime-unsupported` | The script reached a function the sandbox does not run yet. Warning: a gap of the sandbox, not of the script. |
| `expect-failed` | An expectation of the test file or scenario was not met. Error. |
| `test-file`, `scenario-file` | The test file or scenario itself is wrong (bad JSON, unknown key). Error. |
| `scenario-empty`, `scenario-not-run`, `step-skipped` | A scenario without `expect` lines, a scenario whose object did not run, a step that could not be done. |
| `file`, `run` | A file that cannot be read, or a run the sandbox refused (the message says why). Error. |

Exit code: `0` passed, `1` errors or failed expectations, `2` the command line itself was wrong (unknown command or option, missing file name).

With `--json` the answer is one JSON object: `command`, `level`, `passed`, the counts and `findings` (each with `file`, `line`, `column`, `severity`, `code`, `message`). `run --json` adds `simulation`, `expects`, `expects_passed` and `answer`, the whole `lsl_run` answer ([CONTROL.md](CONTROL.md)).

## How sure an answer is

Every answer says how far it can be trusted, as its level:

| Level | Command | Meaning |
|---|---|---|
| `syntax-checked` | `check` (and `run` when the script did not compile) | The compiler rules, built from Linden Lab's LSL definitions ([LSL_DEFINITION_CHECK.md](LSL_DEFINITION_CHECK.md)). |
| `source-checked` | `rlv` | The RLV table, compared with RLVa's source in Firestorm and with the RLV specification (`tests/tst_rlvsources.cpp`). |
| `simulated` | `run`, `scenario` | A run in the sandbox. |

To get the first real answers there is a question script for Second Life, `tools/firestorm/lsl_questions.lsl`, and `tools/firestorm/compare_lsl_chat.py`, which compares the chat it makes with the sandbox ([tools/firestorm/README.md](../tools/firestorm/README.md)); until it has been run in Second Life and the differences are listed in `reference/lsl/known.txt`, nothing is live-verified.

A function the sandbox does not run yet is reported as `runtime-unsupported` (a warning, the sandbox's gap). No answer is called live-verified yet: no LSL or RLV answer of this tool has been compared with real Second Life (WP-08, part 5). `capabilities --json` says so with `"live_verified": false`.

## Test files for `run`

A test file is one JSON object. It takes every option of the control command `lsl_run` ([CONTROL.md](CONTROL.md)) except `source`: `seconds`, `inputs` (chat, touches, dialog answers, text box answers with `textbox`, attach, sit ...), `avatars`, `http`, `permissions`, `relay`, `objects` and so on. In `objects` (and in `scripts` inside an object) an entry can give `file`, a `.lsl` file next to the test file, instead of `source`. `note` is free text and is ignored.

`expect` is a list of expectations, checked once at the end of the run. Each is an object with one or more of these keys (all must be met):

| Key | Met when |
|---|---|
| `said` | A chat line (owner_say, say, whisper, shout, region_say, region_say_to, instant_message) contains the text (any case). With `"exact": true` it must be the same text. |
| `not_said` | No chat line contains the text (or is equal to it with `exact`). |
| `log` | A log entry has every field given: text contains the given text (any case), numbers and true/false are equal, a list holds every given item. For example `{"type": "dialog", "buttons": ["Lock"]}`. |
| `no_log` | No log entry matches. A field name that no log entry can have (a typo) is a `test-file` error in `log` and `no_log`, because it would otherwise pass for nothing. |
| `state` | The script is in this state at the end (one script only). |
| `stopped` | `true` or `false`: the script has stopped. |
| `timer` | The timer interval at the end (one script only). |
| `listens` | The number of open listens at the end (one script only). |
| `restriction`, `no_restriction` | The RLV restriction (for example `detach` or `sendim:<key>`) is, or is not, held at the end. |
| `linkset_data` | The object's linkset data has these keys and values. `object` names the object (default the first). |
| `dialog_buttons` | The buttons of the last `llDialog`, in order. |
| `no_errors` | `true`: no script stopped with a run-time error or a limit. |

Example (`tests/pinglyscript/hud.json`):

```json
{
  "seconds": 5,
  "inputs": [
    {"at": 1, "channel": 7, "text": "menu"},
    {"at": 2, "channel": 7, "text": "free"}
  ],
  "expect": [
    {"said": "Ready"},
    {"dialog_buttons": ["Lock", "Unlock"]},
    {"state": "free"},
    {"no_restriction": "detach"},
    {"no_errors": true}
  ]
}
```

Two objects from files (`tests/pinglyscript/pair.json`): `pinglyscript run --test pair.json`.

## In the download

The Windows zip of every pull request and of every release holds `pinglyscript.exe` next to `PinglyMotion.exe` (it uses the same Qt files, so it runs from that folder; the release's SHA-256 sums and signature cover the whole zip). It is a console program that loads only `Qt6Core.dll` and the three MinGW files `libgcc_s_seh-1.dll`, `libstdc++-6.dll` and `libwinpthread-1.dll`, no window parts of Qt (`tests/test_pinglyscript.py` checks this). To run it from another folder, copy these four files next to it; without them Windows stops it with a message such as "Qt6Core.dll was not found" before the tool itself can say anything. The AppImage has only the program: build the tool from source on Linux (see Build above). Run `pinglyscript capabilities --json` to see the version and what this build can do.

## In VS Code

Ready tasks and a problem matcher put the findings of `check` in VS Code's Problems panel: [VSCODE.md](VSCODE.md).

## On GitHub

The shared workflow `.github/workflows/rlv-scenarios.yml` (the one the template in `rlv-tools-template/` calls, [RLV_TOOLS_REPO.md](RLV_TOOLS_REPO.md)) also builds `pinglyscript` and runs `tools/ci/pinglyscript_annotate.py` on the folder:

- every `*.lsl` file goes through `pinglyscript check`: a compile error fails the run, lint warnings are only shown;
- every `*.pinglytest.json` file runs as the test of the script next to it (`hud.lsl` and `hud.pinglytest.json`), or with its own `objects` (see "Test files for `run`"), and a failed expectation fails the run.

Findings show up as GitHub annotations on the right line of the pull request (`::error file=...,line=...,col=...`). The job has read-only permission, a time limit and no secrets; the scripts run in the sandbox, which never goes on the network. Run the same thing by hand: `python3 tools/ci/pinglyscript_annotate.py <pinglyscript> <folder> [--strict]` (`--strict` makes warnings fail too). A pass is a result in the sandbox, never a result in Second Life.

## How an AI uses it

1. Write the script to a file.
2. `pinglyscript check hud.lsl` and fix every `error` line; read the `warning` lines.
3. `pinglyscript rlv hud.lsl` when the script sends RLV commands (`check` reports the same RLV findings as lint warnings; `rlv` makes them errors and can also check a plain list of `@` lines with `--mode rlv` for the RLV specification).
4. Write a test file with the inputs a person would give and what must be true afterwards, and run `pinglyscript run hud.lsl --test hud.json`. Read the `LOG` lines to see what happened, fix, and run again until the last line is `RESULT run: PASS`.
5. Test the final script in Second Life: the sandbox is a simulation.

The exit code makes it usable in scripts and CI: anything but 0 means look at the lines above `RESULT`.

## Limits

- Inputs are checked as `lsl_run` checks them: at most 3600 simulated seconds, 200 inputs, 16 objects, 262144 characters of source per script and 1048576 in all, 1 MB per test file, 200 expectations. Hard limits stop a script that loops forever or uses too much memory.
- Expectations are checked at the end of the run, not at a given time; for checks between steps use a `.rlvtest` scenario.
- The sandbox never goes on the network. The tool reads only the files and folders named on the command line and in the test file, and writes nothing.
- RLV answers follow RLVa's code and the RLV specification, checked against recorded answers where they exist ([SCRIPT_LAB.md](SCRIPT_LAB.md), "Reference answers from Second Life"). LSL answers from real Second Life are not recorded yet (WP-07).
