# Pingly LSL/RLV Script Checker: check and run Second Life scripts from the command line

Pingly LSL/RLV Script Checker is a small program without a window. The command you type, the file names and the download names are still `pinglyscript` (the name was changed on 3 December 2026; the old command keeps working). It checks LSL scripts, runs one script (or a few objects) in the Script Lab sandbox with a test file, checks RLV lines, and runs `.rlvtest` scenarios. It is made for AI tools and scripts: every answer is plain text with file, line, column and a fixed code, or JSON with `--json`.

It uses the same code as the Script Lab in the program (`src/scriptlab/`): the LSL parser and lint behind `lsl_check` and `lsl_lint`, the interpreter and sandbox behind `lsl_run`, the RLV parser and table, and the `.rlvtest` recipes. There is no second interpreter, so the program, the control commands and this tool give the same answers. Source: `src/cli/pinglyscript.cpp`. Tests: `tests/test_pinglyscript.py` (ctest `pinglyscript`) with the files in `tests/pinglyscript/`.

**The sandbox is a simulation, not Second Life.** `run` and `scenario` use a simulated clock and a simulated world. All 529 functions of Linden Lab's own `lsl-definitions` run, as simulated answers (the Second Life wiki and what rezless measured, not Second Life itself); a function a future list adds stops the script with `runtime-unsupported`. A script that passes here can still behave differently in Second Life. Test the final script there too.

Work package: [WP-08](packages/WP-08-script-test-cli.md) (approved by the project owner on 30 November 2026). SLua scripts (`.luau`, Second Life's Lua) are checked and run too since WP-20 (see "SLua" below).

## Build

It is built with the program, on Linux and Windows, and needs only QtCore (no display):

```
cmake -S . -B /tmp/build
cmake --build /tmp/build --target pinglyscript
/tmp/build/src/pinglyscript help
```

## Linux

The packed Linux tool is a folder with the program, its libraries, a start script and `VERSION.txt`: run `./pinglyscript help`. It needs no window and no installed Qt, only the C library of the machine: **glibc 2.35 or newer** (Ubuntu 22.04 and later, so also Ubuntu 24.04 with glibc 2.39 as in Claude sessions). It is built on Ubuntu 22.04 for that reason; built on a newer Ubuntu it asked for glibc 2.43 and did not start on 24.04. Every build checks it with `tools/ci/check_pinglyscript_linux.sh`: no file asks for a C library newer than 2.35, and it starts and runs a script inside plain Ubuntu 22.04 and 24.04 containers. The Windows `.exe` does not run on Linux.

Where to get it, newest first:

| Where | What | Name |
|---|---|---|
| `tools/get_pinglyscript.sh` | Downloads the newest test build from `main` (or `--release` for the newest release), checks the SHA-256 and unpacks it. It asks GitHub's API (`api.github.com`) first and takes the direct download (`github.com/.../releases/download`) when the API fails, so it works where either one answers 403 (both happen in Claude sessions). `--way api` or `--way direct` uses only one; `--tag <tag>` names a release when the release list is blocked. `--keep <folder>` also keeps the `.tar.gz`. | folder `pinglyscript-linux/` |
| Release `latest` (test build, not signed) | Rebuilt from `main` with every program build, so it always comes from the same commit as the program (`latest.yml`); release builds make it together with the app (`release.yml`). The same file twice: a fixed name, and one with the version and build date in the name. Only the newest dated file is kept. | `pinglyscript-latest-linux.tar.gz`, `pinglyscript-0.3.0-beta.3-12-e92f9e2-2026-12-02-linux-x86_64.tar.gz` |
| A release (`v0.x.y`) | From the next release on, next to the zip and the AppImage, in `SHA256SUMS` and with a signed build record. | `pinglyscript-v0.3.0-beta.4-linux-x86_64.tar.gz` |
| `build.yml` artifacts | Every pull-request run: `pinglyscript-linux` (the folder) and `pinglyscript-linux-file` (the dated `.tar.gz` and its `.sha256`). Needs a GitHub login to download. | as in `latest` |

In a Claude session, from the root of a clone of this repository (or with the script copied from it):

```
bash tools/get_pinglyscript.sh --dir /tmp/pinglyscript-linux
/tmp/pinglyscript-linux/pinglyscript --version
```

To keep a working copy in another repository (for example under `tests/bin/`), run `bash tools/get_pinglyscript.sh --keep tests/bin`, commit the dated `.tar.gz` and unpack it there with `tar -xzf`. Its name says which build it is.

## Which version is this?

`pinglyscript --version` (also `pinglyscript version` and `-V`) prints two lines; `--json` gives the same as JSON, and `pinglyscript capabilities` starts with the same two lines:

```
pinglyscript 0.3.0-beta.3-12-e92f9e2
Commit: e92f9e2. Built: 2026-12-02 14:01:30 UTC. From: main.
```

The first line is the **full version**, the same string in the file names and, for a release, in the tag:

| Full version | Means |
|---|---|
| `0.3.0-beta.3` | The release with the tag `v0.3.0-beta.3`. |
| `0.3.0-beta.3-12-e92f9e2` | Built from commit `e92f9e2`, 12 commits after the release `v0.3.0-beta.3`: newer than beta.3, not a release. |
| `0.3.0-dev-e92f9e2` | Built from commit `e92f9e2` where git had no release tags (a shallow clone or a source zip): look the commit up to see how new it is. |

The second line gives the commit, the build time in UTC and where it was built (`main`, `latest`, `PR #12`, a branch, or `dev` for a build on your own PC). A test result from this tool should name the full version, so anyone can tell which build it came from. The rule lives in `CMakeLists.txt` (`PINGLYMOTION_FULL_VERSION`); the release workflow stops when the tag and the tool's version do not agree.

## Commands

| Command | What it does |
|---|---|
| `pinglyscript check <file.lsl\|file.luau> ... [--strict] [--language lsl\|slua] [--json]` | Compiles each script as Second Life does (errors) and adds the lint warnings. Nothing runs. SLua files: see "SLua". |
| `pinglyscript run <file.lsl\|file.luau> [--test <test.json>] [--seconds N] [--seed N] [--chaos N] [--mode rlva\|rlv] [--language lsl\|slua] [--json]` | Runs the script in the sandbox (default 10 simulated seconds), prints the event log and checks the test file's expectations. `--seed N` runs the scripts in a shuffled order with that seed (as `"order": "shuffle", "seed": N` in the test file), so a failure that `suite --repeat` found can be run again. `--chaos N` adds faults from that seed (see "Chaos, repeat inputs, memory curve and contracts"). |
| `pinglyscript run --test <test.json> ...` | The same with several objects, given in the test file. |
| `pinglyscript rlv <file> ... [--mode rlva\|rlv] [--strict] [--json]` | Checks RLV lines: a text file with one `@` line per line (`#` and `//` lines are skipped), or the `llOwnerSay("@...")` text of a `.lsl` script. |
| `pinglyscript scenario <file.rlvtest\|folder> ... [--objects <folder>] [--mode rlva\|rlv] [--json]` | Runs `.rlvtest` scenarios, as `pinglymotion_rlvtest` does ([SCRIPT_LAB.md](SCRIPT_LAB.md), "Tests with pass or fail"). |
| `pinglyscript compare <old> <new> [--seconds N] [--mode rlva\|rlv] [--json]` | Runs two versions (two `.lsl` scripts or two test files) and shows them side by side (see "Compare two versions: compare"). |
| `pinglyscript crawl <file.lsl> [--test <test.json>] [--entry touch\|touch:<object>\|<input JSON>] [--textbox "<part>=<answer>"] [--max-runs N] [--mode rlva\|rlv] [--json]` | Presses every button of every menu (`llDialog`) the script shows, many presses in one run of the whole world, and lists each dialog, what is wrong with the menus and which buttons were not pressed (see "Press every menu button: crawl"). |
| `pinglyscript suite [<folder>] [--changed] [--repeat N] [--chaos N] [--seed N] [--cover] [--mutate] [--junit <file>] [--store <folder>] [--no-store] [--strict] [--mode rlva\|rlv] [--json]` | Test Center: tests every script, test file and scenario below the folder and keeps the results on this computer in `.pinglytest/`; with coverage goals it also says how much the tests reach and notice (see "Test a whole project: suite" and "The test method"). |
| `pinglyscript cover [<file.lsl>] --test <test.json> [--test ...] [--min P] [--json]` | Code coverage: runs the tests and shows which lines, branches, event handlers, functions, states and state changes of each LSL script they never reached (see "Coverage, mutants and states"). |
| `pinglyscript mutate [<file.lsl>] --test <test.json> [--test ...] [--max N] [--min-score P] [--json]` | Mutation test: makes small changes to the scripts and lists the ones no test noticed. |
| `pinglyscript states <file.lsl> ... [--test <test.json>] [--dot] [--json]` | The state graph: every state and state change, the unreachable states, and with `--test` how often each change was taken. |
| `pinglyscript relay-check <relay.lsl> ... [--start S] [--accept <button>] [--mode rlva\|rlv] [--json]` | Tests an RLV relay against the relay protocol with a trap that speaks to it (see "Protocol and stranger tests"). |
| `pinglyscript stranger <file.lsl> [--test <test.json>] [--mode rlva\|rlv] [--json]` | Runs the test's inputs as the owner, then as a stranger, then as an object with the owner's name, and warns when the script obeys the others too. |
| `pinglyscript capabilities [--json]` | What this build can do: version (with commit and build time), commands, codes, lint ids, expect keys, the levels, how many LSL functions run in the sandbox, and which answers were compared with Second Life (`verified_in_sl`). |
| `pinglyscript version [--json]` (also `--version`, `-V`) | Which build this is: the full version, the commit, the build time and where it was built (see "Which version is this?"). |
| `pinglyscript help` | The short help, which also says that the sandbox is a simulation. |

The file name `-` reads standard input (`check`, `run`, `rlv`, `crawl`). `--mode` picks the RLV dialect: `rlva` (RLVa as in Firestorm, the default) or `rlv` (the RLV specification and Kokua). `--strict` makes warnings fail too. `--language slua` (or `lsl`) says which language every file is; without it a `.luau`, `.slua` or `.lua` file is SLua and anything else is LSL (since 20 Dec 2026 `.lua` counts too: before, `check x.lua` read the file as LSL and gave a false error).

## SLua

SLua is Second Life's Lua (Luau), in beta in Second Life (WP-20, approved by the project owner on 5 December 2026). The tool uses Linden Lab's own SLua engine (https://github.com/secondlife/slua, MIT, the commit pinned in `cmake/slua.cmake`; `capabilities` names it as `slua_engine`):

- `check hud.luau` compiles the script with the engine (an `error compile` line for each syntax error, with line and column) and adds the SLua lint, warnings with these ids: `slua-unknown-function` (`ll.Foo` that SLua does not have), `slua-removed` (`TRUE`/`FALSE`, `ll.SetTimerEvent` and the other functions taken out of `ll`, the `state_entry` event), `slua-arguments` (a call with the wrong number of arguments) `slua-unknown-event` (an `LLEvents:on` name that does not exist) and `slua-nil-iterate` (20 Dec 2026: `pairs`, `ipairs` or a `for ... in` loop given a literal `nil`, or a local that is declared without a value or with `nil` and is never assigned in the script, so it is nil at every use; a local that is assigned somewhere is left alone). The two "unknown" warnings add `Did you mean ll.OwnerSay?` (or `"touch_start"`) when a name of Second Life is the same without regard to case or one change away (two for a longer name).
- The type check (`slua-type`, 8 December 2026): Luau's own type checker (from the same pinned engine) reads the script with Linden Lab's type definitions (`secondlife.d.luau`) and warns about what fails when the script runs: a value of the wrong type passed to an `ll` function (`ll.OwnerSay(42)`: "Expected this to be 'string', but got 'number'"), a vector added to a number, a field read from a table that does not have it, a global name that was never given a value. It uses Luau's "nonstrict" mode, so code that works gives no warning: a key written as text, a number written as text (`"2"`, which `ll` takes) and `true` or `false` for an `llcompat` number pass, as they do in Second Life (every type warning on the 81 measured answers is on a call that Second Life answered with an error; the test checks that). A script can ask for Luau's strict mode with a first line `--!strict`, or for no type check with `--!nocheck`. The findings are warnings, as Second Life's compiler does not type check; `check --strict` makes them fail the check. A line the lint already warns about gets no type warning as well.
- `run hud.luau --test hud.json` runs it in the same sandbox as LSL scripts, with the same test files, inputs, objects and expectations. The script's top-level code runs at the start (where LSL has `state_entry`); an event that reaches the script before that code has run (a link message from a script of the same object that started first, `on_rez`) waits and goes to the handler the code registers, as in Second Life, where every script of an object has started before events reach it (`slua_order.json`); `LLEvents` gets the events (touch, collision and sensor handlers get the `evts` list with `getKey()`, `getName()` and so on); `LLTimers` gets the sandbox's timer. An object of a test file can mix LSL and SLua scripts (`"file": "hud.luau"` makes that script SLua, or give `"language": "slua"`), and they talk through link messages, chat and RLV as LSL scripts do.
- The `ll` functions that the engine has itself (lists, strings, maths) are Linden Lab's own code; every other `ll` function runs as the sandbox runs the LSL function, with SLua's rules at the edge: positions count from 1 (0 is an error), "not found" is `nil`, functions that answer TRUE or FALSE give `true` or `false`, keys are `uuid` values, vectors and rotations are `vector` and `quaternion`. `llcompat` keeps LSL's way. The rules and their sources: [SLUA_RULES.md](SLUA_RULES.md), "Running SLua (WP-20)".
- A run-time error stops the script with `runtime-error` and the line (`SLua error in the touch_start event: attempt to index nil with 'x'`); an endless loop and too much memory stop it with `runtime-limit`. An SLua script may have 128 KB, as SLua's own script host gives it, counted by the engine after a garbage collection at the end of each event.
- 81 answers that the rezless project measured in Second Life (the beta grid Aditi) for SLua come out the same in the sandbox (`tests/pinglyscript/slua_measured.luau`, from [docs/rezless/slua-measurements.md](rezless/slua-measurements.md)); the rest of the SLua run is not compared with Second Life.
- A build without the engine (made with `PINGLYMOTION_LUA` off) answers every SLua file with one `error compile` line that says so, and `capabilities` has `"slua": false`.
- `scenario`: an object folder (the folder named after the object, next to the `.rlvtest` file or under `--objects`) takes `.luau` and `.slua` files as SLua scripts of the object too, with its `.lsl` scripts (WP-20 part 2: the folder model of the Script Lab, where the Lua switch in Setup does the same).

The type check knows what Linden Lab's definitions say and only reports what is sure to fail; a value whose type the checker cannot tell (it comes from a table, a list or another function) still shows only when the script runs.

## Output

One finding per line, then one last line that starts with `RESULT` and ends with the level in brackets (see "How sure an answer is" below):

```
bad.lsl:6:21: error compile: Cannot set the integer x to a string.
bad.lsl:7:9: error compile: There is no function named llFoo.
RESULT check: FAIL (2 errors, 0 warnings in 1 file) [syntax-checked]
```

The form is `<file>:<line>:<column>: <error|warning> <code>: <message>`. A finding about the whole file has no line and column (`missing.lsl: error file: ...`). `run` also prints the simulation note first, one `LOG t=<seconds> <type> key=value ...` line per log entry, an `END` line (time, stopped, state, timer, open listens, and `waiting=<n>` when the run stopped at its `seconds` with events still waiting: give more seconds to run them; 8 Dec 2026, `run_end.json`), one `MEMORY` line per script (`peak=` the estimated code plus the most the values used at any time, `limit=`, `percent=`, `code=`, `values=`: the sandbox's memory report, the same numbers Script Lab shows), `MEMORY highest` with the script closest to its limit when the run has several scripts (the `--json` answer has `memory_highest`), one `SCRIPTS` line per object with two or more scripts (29 Dec 2026: `count=` and `reserved=`, the sum of their limits, which Second Life counts for the avatar or the land whether it is used or not; `script_load` in `--json`), `RLV held:` with the restrictions held at the end, and `EXPECT ok expect <n> {...}` for each met expectation.

Codes:

| Code | Meaning |
|---|---|
| `compile` | The script does not compile (as in Second Life). Error. Since 29 Dec 2026 also a variable, function, parameter, state or label with the name of an event (`money`, `timer`, `touch` and 31 more that Linden Lab's compiler reads as words of the language). |
| `not-simulated` | Valid LSL that the sandbox does not run yet (a function or an event). Warning. |
| `rlv-rezzed` | An object of the test file sent RLV lines while rezzed (no `attached`). The lines run, as the viewer runs them for the avatar's own object in the same region; a trap or furniture that someone else owns needs a relay the avatar wears. Warning. |
| a lint id | Valid LSL that is most likely a mistake: `unused-local`, `unused-param`, `unused-global`, `unused-function`, `shadowed`, `unreachable`, `assign-in-condition`, `empty-body`, `self-assign`, `list-compare`, `divide-by-zero`, `deprecated`; common Second Life mistakes (job 2 of the 6 Dec script checker list, judged only from values the script never changes): `dialog-buttons` (more than 12 buttons), `dialog-button-label` (an empty button, one that is not text, or one over 24 bytes), `dialog-message` (an empty message), `listen-channel-zero` (channel 0 without a name or key filter), `listen-leak` (a new listener in an event that runs again and again, never removed), `timer-too-fast` (under 0.05 seconds), `sensor-too-fast` (`llSensorRepeat` under 1 second); from the OpenCollar stress test (6 Dec 2026): `key-not-null` (a `key` declared without a start value and compared with `NULL_KEY`: it starts as the empty key `""`, so `k == NULL_KEY` is FALSE until it is set; quiet when the script also compares it with `""` anywhere, unless it also sets it to `""` (19 Dec 2026): then it can be the empty key later too, and a test against `NULL_KEY` alone is wrong), `attach-logout` (an `attach` handler that tells someone in its detach branch, by instant message, `llRegionSayTo`, e-mail or HTTP, without checking that the wearer is still in the region: a logout or relog can make a locked restraint warn its key holder falsely); from the comparison with lsl-lsp and the script-limit plan (19 Dec 2026): `must-use-result` (a call that only gives back a value, such as `llListInsertList(...)`, used as a statement: the answer is lost), `god-mode` (`llSetObjectPermMask`, `llSetInventoryPermMask`, `llGodLikeRezObject`: they compile but work only for a Linden or a god), `script-economy` (a script that only has `state_entry` and `link_message`: it just waits for another script, merge such helpers; every script takes a script slot of the region), `integer-times-float` (29 Dec 2026: an integer `*=` a float, which the compiler lets through by mistake; Linden Lab's own checker tailslide warns about it, and using its answer stops the script), `empty-if-body` and `empty-else-body` (a `{ }` with no statement and no comment). A helper that is split off on purpose keeps quiet about `script-economy` with the comment `// pinglyscript-ignore: script-economy` anywhere in the file. `deprecated` now reads Linden Lab's own list (`tools/gen_lsl_lintflags.py`) and names the replacement, for example `llSetLinkPrimitiveParams`. Warning. |
| `rlv-syntax`, `rlv-unknown`, `rlv-param` | An RLV line that is badly formed, a behaviour the viewer does not know, a parameter or option the behaviour does not take. Error. |
| `rlv-option` | An option value that does not fit (RLVa mode only), for example a word where a key belongs. Warning. |
| `rlv-no-key` | An exception behaviour that needs a key got none: `@editobj=n`, `@showhovertext=n`, `@touchthis=n`, `@recvchatfrom=n`, `@recvemotefrom=n`, `@recvimfrom=n`, `@sendimto=n`, `@startimto=n` (and their `_sec` forms). Firestorm, Aurora and Kokua accept it as the null key, so it blocks nothing. Also `@sit:=force` without a key or with the null key: a ground sit in RLVa (Firestorm), nothing in Kokua (OpenCollar test round 2, 7 Dec 2026). Warning, also in `rlv` (OpenCollar stress test, 6 Dec 2026). |
| `rlv-refused` | `run`: the viewer refused an RLV line a script sent (an unknown behaviour, a wrong parameter or option, a line it cannot read). Warning, and `no_errors` fails on it, unless a `log` expectation names that line: `{"log": {"type": "rlv_command", "text": "@4=n"}}` (any part of the line). |
| `listen-growing` | `run`: a script's open listeners only grew in the run (at least 10, none closed by `llListenRemove`, a reset or a state change). In Second Life `llListen` fails at 65. Warning (OpenCollar stress test, 6 Dec 2026). |
| `chat-throttled` | `run`: Second Life's chat throttle dropped messages (item 5 of the sandbox gap list, 8 Dec 2026; the Second Life wiki's numbers, not measured in Second Life): more than 200 messages on channel 0 and `DEBUG_CHANNEL` together in 10 seconds from one owner's objects (`llSay`, `llWhisper`, `llShout`, `llRegionSay`; dropped ones count too, so steady spam stays blocked), 200 `llRegionSayTo` on channel 0 to one destination in 10 seconds (then every `llRegionSayTo` of that owner is blocked, on every channel, until the run ends; in Second Life until the region restarts), or more than 2 500 `llInstantMessage` in half an hour. Nobody hears a dropped message; the log has it as `chat_throttled` (with `function`, and `note` on the first drop). Warning. `llOwnerSay` and other channels are not counted. |
| `rlv-line-limit` | `run`: a script sent more than 1 000 RLV lines in one run; the sandbox did not run the rest (a limit of the sandbox, not of Second Life). Warning, and `no_errors` fails on it. |
| `runtime-error`, `runtime-limit` | The script stopped while running: a run-time error, or a limit (memory, list length, time). Error. The step and real-time limits count per event (500 000 steps and 2 seconds of real time in one event, 60 seconds for the whole run), so a script that does a little work every second runs as long as the test asks; their messages say they are limits of the sandbox, not of Second Life. |
| `runtime-unsupported` | The script reached a function the sandbox does not run yet. Warning: a gap of the sandbox, not of the script. |
| `memory-near-limit` | A script's peak memory (estimated code plus the most its values used at any time) reached 80 percent of its limit (64 KB, or what `llSetMemoryLimit` set). Over 100 percent the message says "over the limit"; without `"script_memory": 65536` in the test the sandbox did not stop the script, so the message says that what came after may not happen in Second Life (OpenCollar test round 2, 7 Dec 2026). Warning, because the memory is a rough estimate (within 5 percentage points in the eight scripts measured in Second Life, see [SCRIPT_LAB.md](SCRIPT_LAB.md), "Memory compared with Second Life"): test the script in Second Life too. |
| `expect-failed` | An expectation of the test file or scenario was not met. Error. |
| `runtime-debug` | A script made an error that Second Life shows on the debug channel (the script warning window): `llDialog` with more than 12 buttons, an animation or item that is not there, and the like (a `debug` log entry). Error, with the line of the call, so a test cannot pass while Second Life shows a script error (job 1 of the 6 Dec script checker list). A test that wants the error says so with `{"log": {"type": "debug", "text": "..."}}` (any part of the text); then neither this finding nor `no_errors` counts it. Chat a script says itself on `DEBUG_CHANNEL` is not counted. |
| `input-rejected` | A test input never reached a script: a dialog answer when no dialog is open, a text box answer to an object that showed none, a payment the avatar cannot afford, and so on (the `input` log entry has `error`). Error, so a test that presses a button fails when the press is lost (issue 648). A test that wants the rejection says so with `{"log": {"type": "input", "error": "..."}}` (any part of the message); then neither this finding nor `no_errors` counts it. |
| `no-dialog` | `crawl`: the entry inputs opened no dialog, so there was no menu to press. Error. |
| `dialog-no-close`, `dialog-no-back` | `crawl`: dialogs have no button of their own that closes them (such as Close or Cancel; one finding that counts them, because the viewer's Ignore button closes every dialog in Second Life), or a dialog below the first one has no button back (such as Back). Warning. |
| `button-silent` | `crawl`: nothing is said or shown after the button is pressed (buttons that close the menu are left out). Since 19 Dec 2026 the crawler first runs the same presses again and waits 10 more simulated seconds, so a menu that comes back late (OpenCollar asks its other scripts and shows it after a 2 to 5 second timeout) is no finding; at most 60 such checks per crawl. Warning. |
| `blank-slot` | `crawl`: a blank button (spaces, dashes or dots) closes the menu or shows another dialog instead of showing the same dialog again. Warning. |
| `crawl-incomplete` | `crawl`: a limit stopped the crawl before every button was pressed (`max_runs`, `max_depth`, 20 seconds of real time or 150 ms per allowed run if that is more (at most 15 minutes), 100000 simulated seconds for all runs, or 25 runs that a script limit stopped). Warning. |
| `contract-broken`, `contract-unused` | `run`: a link message or chat line broke a contract of the test file, or a required contract was never used (see "Chaos, repeat inputs, memory curve and contracts"). Error. |
| `memory-growing`, `listens-growing` | `run` with `memory_curve`: a script's memory, or its open listeners, only grew over the run; the message says how fast and when the memory would reach its limit. Warning (the memory is an estimate). |
| `suite-chaos` | `suite --chaos N`: a test file failed with one of the chaos seeds; the message gives the `run --chaos` command that repeats it. Error. |
| `relay-*` | `relay-check`: the relay broke the relay protocol: `relay-no-version`, `relay-silent`, `relay-ok-not-applied`, `relay-ko-but-applied`, `relay-bad-reply`, `relay-ok-to-garbage`, `relay-wrong-target`, `relay-release-kept` (errors), `relay-no-implversion`, `relay-no-release-answer` (warnings). |
| `obeys-stranger`, `obeys-name` | `stranger`: the script did for a stranger what it did for the owner, or obeyed an object that only has the owner's name. Warning (a script meant for everyone may do so). |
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

What was compared with real Second Life (WP-08 task 38): the project owner ran the question scripts (`tools/firestorm/lsl_questions.lsl` and the RLV questions) in Firestorm and Kokua, and the answers are in `reference/` (98 LSL answers in three files, 37 RLV answers in two files, with the known differences in `known*.txt`). `tools/gen_sl_verified.py` counts them into `src/cli/sl_verified.h`, and `capabilities` prints the numbers (`"verified_in_sl"` with `--json`: `lsl_answers`, `rlv_answers`, `known_differences`, `measured_by_others` for the 92 rezless measurements, and `sources`). `tests/test_gen_sl_verified.py` fails when a new recorded file is not counted. Everything else is simulated, and a run of your own script is never checked in Second Life: `"live_verified"` stays `false`. To compare your own script, see "Compare with Second Life as a routine".

A function the sandbox does not run (none today, but a newer Linden Lab list may add some) is reported as `runtime-unsupported` (a warning, the sandbox's gap).

## Test files for `run`

A test file is one JSON object. It takes every option of the control command `lsl_run` ([CONTROL.md](CONTROL.md)) except `source`: `seconds`, `inputs` (chat, touches, dialog answers, text box answers with `textbox`, attach, sit ...), `avatars`, `http`, `permissions`, `relay`, `rlv_folders` (the #RLV folder, [SCRIPT_LAB.md](SCRIPT_LAB.md), "Kokua findings in the sandbox"), `objects` and so on. In `objects` (and in `scripts` inside an object, and in `scripts` of an `object` item in an `inventory`) an entry can give `file`, a script (`.lsl`, `.luau`, `.slua` or `.lua`) next to the test file, instead of `source`. Since 8 Dec 2026 (A9 of the code review) the script must be in the test file's folder, below it, or in the folder above it and below that (so a `tests/` folder can name `../hud.lsl`); any other file, a file that is not a script, or a link to one, is refused with `test-file`, so a test file someone else wrote cannot read other files of the computer (`tests/pinglyscript/shared_path_*.json`). `note` is free text and is ignored. `log_types` (WP-14) is a list of log entry types, for example `["owner_say", "dialog"]`: the `LOG` lines (and the `log` of the `--json` answer) then hold only those entries, with one line `LOG (N entries of other types left out by log_types)`. It only shortens what is printed: the expectations and the `runtime-*` findings still read the whole log, so a short log can never hide an error or break an expectation. `creator` (item 6 of the 6 Dec script checker list) is the key of the avatar who made the object, at the top or in an object of `objects`: `llGetCreator` and `OBJECT_CREATOR` answer it (default the owner; example `tests/pinglyscript/creator_guard.lsl` with `creator_set.json`). `copy`, `modify`, `transfer` and `next_owner` (8 Dec 2026) are the object's permissions, at the top or in an object of `objects`, and a script in `scripts` can give its own; a script without them has its object's, so `"next_owner": {"copy": true, "modify": true, "transfer": true}` tests a full-permission product such as OpenCollar without its start complaint about mod/copy/trans (`perms_full.json`; without them the next owner may only transfer, as Second Life gives a new object: `perms_default.json`). `mode` (7 Dec 2026) is the RLV dialect for the run, `"rlva"` (Firestorm, the default) or `"rlv"` (the RLV specification and Kokua), as `--mode`; `--mode` on the command line wins over it, and it becomes the `lsl_run` option `rlv_mode` (example `tests/pinglyscript/rlv_mode.json`). In `rlva` the answer to `@version` and `@versionnew` names RLVa as Firestorm's does (`RestrainedLove viewer v3.4.3 (RLVa 2.4.2)`), so a radar that looks for "RLVa" picks the RLVa commands. A `touch` input can say where it hit: `face`, `st`, `uv`, `normal`, `binormal` and `touch_pos` (`touch_face.json`; [CONTROL.md](CONTROL.md), "Touch data"). `llRegionSayTo` to an avatar on a channel other than 0 is heard by what that avatar wears (`relay_worn.json`, `worn_feed.json`). `rlv` (issue 650) is the `lsl_run` option of the same name ([CONTROL.md](CONTROL.md), "Smaller answers"): `false` leaves the `rlv` block out of the `--json` answer, `"used"` keeps it only when a script sent an RLV line, a line was refused or a restriction is held, `true` is the default. It too only shortens the answer: the expectations and the `RLV held` line read the whole state. A dialog or text box answer goes to the dialog the object showed to the avatar who answers (the input's `id`, or its `name` when that avatar is in `avatars`), not to the object's newest dialog when that went to someone else; an avatar who was shown none is refused with `input-rejected` (OpenCollar stress test, 6 Dec 2026; `oc_two_menus.json`). A text box answer can be empty (`{"type": "textbox", "text": ""}`, issue 647): the script hears an empty message, as for a box submitted with nothing typed (believed to be what Second Life does, not checked there); only a missing `text` is refused.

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
| `restriction`, `no_restriction` | The RLV restriction (for example `detach` or `sendim:<key>`) is, or is not, held at the end. With `"avatar": "Bob"` (the name or key of an avatar with `"rlv": true`) it is that avatar's own viewer that is looked at; without `avatar` it is the owner's. An avatar that wears no viewer in the run is a `test-file` error. |
| `linkset_data` | The object's linkset data has these keys and values. `object` names the object (default the first). |
| `dialog_buttons` | The buttons of the last `llDialog`, in order. |
| `no_errors` | `true`: no script stopped with a run-time error or a limit, no error was shown on the debug channel, no test input was rejected, and the viewer refused no RLV line (unless a `log` expectation asks for that error, rejection or line; see `runtime-debug`, `input-rejected` and `rlv-refused`). |
| `max_memory` | A whole number of bytes: no script's peak memory (the `MEMORY` line's `peak`, estimated code plus the most its values used at any time) is higher. For example `{"max_memory": 52000}` keeps a growing script under about 51 KB. |
| `no_memory_warning` | `true`: no script came within 20 percent of its memory limit (no `memory-near-limit` warning). |
| `balance` | A whole number of L$: the owner has this many at the end (WP-15). With `"avatar": "Bob"` (name or key) it is that avatar's balance. Needs balances in the run (`balance` at the top of the test file, or an avatar's `balance`); without them it is a `test-file` error. |
| `owner` | WP-09 part 4: the object is owned by this avatar at the end (name or key). `object` names the object (default the first); an object that is not in the run is a `test-file` error. |
| `inventory` | WP-09 parts 2 to 4: an item with this name is in an inventory at the end: the owner's, the avatar's named with `"avatar"` (name or key), or the object's named with `"object"` (not both). |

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

Rez, take and rez again (WP-09 parts 1 and 2, `tests/pinglyscript/rez.json`): a station holds an `object` item with a script file and Linkset Data, rezzes it with a serial number, takes it back with `llDerezObject`, and the owner takes it with a `take` input and rezzes it again with a `rez` input. The serial and the script's count survive every step; the key is new each time. Inputs and the `rezzed` and `take` log entries: [CONTROL.md](CONTROL.md), "Objects that are rezzed, taken and rezzed again". It is a simulation, and nothing here was compared with Second Life.

Copy and give with a new owner (WP-09 parts 3 and 4, `tests/pinglyscript/give.json`): the owner takes a carrot with a serial number, rezzes it again (a copy stays in the inventory), copies it with a `copy` input, takes the copy and gives it to the avatar Buyer with a `give` input. Buyer rezzes it (a `rez` input with Buyer's `id`): the carrot gets `on_rez` and `changed(CHANGED_OWNER)`, has lost copy permission (the next owner's), and hands its serial in to Buyer's station, which accepts it. When the owner's own carrot hands in the same serial, the station refuses it. The expectations `owner` and `inventory` check who owns what at the end. Inputs, permissions and log entries: [CONTROL.md](CONTROL.md), "Objects that are copied and given".

Two objects with the same name at once (`tests/pinglyscript/same_name.json`, 20 Dec 2026): a station rezzes two copies of its item "Worker Bucket". Both copies are named "Worker Bucket" for the scripts: `llKey2Name`, a sensor by name and a `llListen` name filter see both, and each has its own key, so only the key tells them apart. In the log and in inputs the second copy is "Worker Bucket 2", because inputs and expectations name an object. Since 29 Dec 2026 a test file may list two objects with one name too, as an avatar can wear two of the same bucket (`same_name_listed.json`): the second is "Worker Bucket 2" in the log and the inputs, and an input can also give the object's key. Second Life lets any number of objects share a name; that rule comes from the Second Life wiki and was not tested in Second Life for this case. Lines 30 of 32 (93.8 percent), mutants 45 of 56 killed (80.4 percent).

Four wishes from the Worker tool tests (WP-14, `tests/pinglyscript/wp14_*.json`):

- Several avatars with RLV (`wp14_two_viewers.json`): an avatar of `avatars` with `"rlv": true` (or `"rlv"`, `"rlva"` for the dialect) wears its own RLV viewer. The objects it owns (`owner` with its key, `attached` for worn) send their `@` lines to that viewer, so two users with locked HUDs can be tested at the same time. Its chat, touches, sitting and wearing (inputs with its `id`) are checked against its own restrictions; the owner's stay alone. The answer has `rlv_avatars`, and `restriction` / `no_restriction` take `avatar`. An object owned by an avatar without a viewer still sends its lines nowhere, as before.
- Linkset Data from the start (`wp14_linkset_start.json`): an `objects` entry can give `"linkset_data": {"Primary Owner": "...", "approved": "..."}`; the script reads it in `state_entry` without a helper script and no `linkset_data` event is raised.
- A script that sits without running (`wp14_dormant.json`): `"running": false` on a script (of an object, of an object item, or on a one-script object) starts it as a script that is not running, as after `llSetScriptState(name, FALSE)`: no `state_entry`, no events, until another script of the same prim calls `llSetScriptState(name, TRUE)`. This tests an update box that lies still.
- `log_types` in a test file (`wp14_log_types.json`, above).

It is a simulation: nothing here was compared with Second Life, and the owner's relay and `rlv_folders` stay with the owner's viewer only.

Three gaps from the Pingle-Works tests after WP-14 (WP-15, `tests/pinglyscript/wp15_*.json`; the project owner asked for them on 4 Dec 2026):

- **The whole log in long runs** (`wp15_long_log.json`): `pinglyscript run` keeps up to 200 000 log entries (the program's Script Lab keeps 2000 unless a run asks for more). A test file can give `log_limit` (2000 to 200000) for a smaller log (`wp15_short_log.json`). When the log is cut anyway, the text answer says `LOG (cut after N entries, at t=T: the log was too long)` and the `--json` answer has `log_truncated`, `log_limit` and `log_cut_after` (the simulated time of the last entry kept).
- **A script that starts a moment after it is loaded** (`wp15_start_delay.json`): `start_delay` (simulated seconds, 0 to 60) on a script of an object, on a one-script object, or at the top of a test file for the one script. Until then the script is loaded but not running: it gets no events, so a link message sent to it in that time is lost, as in Second Life when one script of an object starts before another. A `script_start` log entry marks the moment it starts and its `state_entry` runs.
- **L$ balances** (`wp15_balance.json`): `balance` at the top of a test file is the owner's L$, and `balance` on an avatar of `avatars` is that avatar's. With balances, `llGiveMoney` and `llTransferLindenDollars` (with `PERMISSION_DEBIT`) take the L$ from the object's owner and give them to the avatar paid; with too little nothing moves (`give_money` result `LINDENDOLLAR_INSUFFICIENTFUNDS`, and for `llTransferLindenDollars` a `transaction_result` with that tag). A `money` input takes the L$ from the avatar who pays and gives them to the object's owner; an avatar with too little cannot pay (the input entry has `error`, no `money` event). Someone without a given balance is not counted (can always pay, as before). The text answer ends with `BALANCE <name> L$<n> (simulated)` lines, and the `--json` answer has `balances`. No real L$ ever moves.

Three reports from the Pingle-Works tests (issues 647, 648 and 650, `tests/pinglyscript/issue64*.json` and `issue650_rlv.json`): an empty text box answer, a lost button press that fails the run (`input-rejected`), and `rlv` in a test file. The same rule for lost presses holds in Script Lab: `no_errors` of `lsl_run` and `lab_watch` fails on them too.


## Compare two versions: compare

`pinglyscript compare <old> <new>` runs two versions of the same thing, two `.lsl` scripts or two test files (`.json`, with `objects`), with the same `--seconds` and `--mode`, and prints one `COMPARE <name>: <old> | <new> (<change>)` line per number (OpenCollar stress test, 6 Dec 2026, for a slimmer collar against the original):

- `startup_seconds`: the simulated time of the last thing the scripts did before the first test input (with no input: before the end of the run). Repeating `timer` and `sensor` events, a timer set again to the time it already had (a heartbeat) and forced sleeps do not count; what those events do (chat, link messages, RLV) does. An answer of the RLV viewer (logged as an input with `from: "viewer"`) is not a test input (OpenCollar test round 2, 7 Dec 2026: OpenCollar's start-up was cut at 12 seconds by the answer to `@versionnew`; it now shows 35 seconds, with "Collar ready" at 33).
- `events`, `chat_lines` (say, shout, whisper, region say, owner say, instant messages), `link_messages`, `rlv_lines`, `dialogs`: how many log entries of each kind.
- `scripts`, `memory_total` (the peaks of all scripts added up, bytes) and `memory_highest` (the script closest to its limit).
- `errors` and `warnings`: the findings of each run.

A `NOTE` line says when a log was cut, because the counts are then too low. Exit code 0 when both versions ran, 1 when one did not (it does not compile), 2 for a wrong command line. `--json` gives `old` and `new`, each with `file` and `numbers`. A simulation, not Second Life: the numbers compare the two versions with each other, not with the grid.

## Press every menu button: crawl

`pinglyscript crawl` tests every menu of a script world in one call (WP-29, Pingle-Works issue 651). It runs the world, gives the entry input (default a touch of the first object), reads the newest dialog, and then presses each of its buttons. Each new dialog it reaches is pressed the same way, until no new dialog appears. Since crawler 2.0 (WP-29 task 2) one run presses many buttons: after a press it gives the entry input again and presses the way back to a menu with buttons left, and on a menu whose buttons mostly show it again (switches, `+` and `-`) it presses the next button at once. A press counts only when the dialog shown before it is the menu it was planned on (the same object, the same first line of text and the button in it); the rest of that run is pressed again in a later run. So a button is often pressed after other buttons changed the world, as a person would; `"chain": 1` presses every button in a fresh run of the whole world, as before. It is the same code as the control command `lsl_crawl` in Script Lab ([CONTROL.md](CONTROL.md)), so both give the same answers.

```
pinglyscript crawl hud.lsl --textbox "name=Pingle"
pinglyscript crawl --test hud_system.json --entry touch:hud
```

- **The world:** a `.lsl` file, or a test file with `objects` (and any other `run` field: `inputs` for a set-up before the entry, `avatars`, ...). A `run` test file can be crawled as it is: `expect`, `log_types` and `rlv` are left out. `seconds` and `log_limit` are set by the crawl.
- **In the test file** (the same fields as `lsl_crawl`): `entry` (1 to 20 inputs that open the first menu, such as `[{"type": "touch", "object": "hud"}]` or a chat command; an `at` in an entry input is its earliest time, so a big object can finish starting first, for example `{"type": "touch", "at": 38}`), `textbox` (`[{"prompt": "name", "text": "Pingle"}]`: a text box whose message contains `prompt` gets `text`; otherwise an empty answer), `same` (`[{"text": "[x]", "as": "[ ]"}]`: texts that count as the same when two dialogs are compared; numbers are always left out, so `hover -1.9 cm` and `-2.0 cm` are one dialog), `close` and `back` (the button words that close a menu or go back; defaults Close, Cancel, Exit, Quit, Done, OK, X, Lukk, Avbryt and Back, Main, Menu, Return, Up, Tilbake, Meny, `<`, `◀`, `←`), `max_runs` (1 to 5000, default 500), `max_depth` (1 to 30, default 10), `step` (simulated seconds between presses, default 2, because `llDialog` makes a script sleep 1 second), `chain` (new presses in one run, 1 to 100, default 20; fewer after a run that went wrong early), `skip` (button words never pressed, such as `["BACK"]`, so a crawl that starts in a submenu stays in it; whole buttons, capital letters do not matter; they are listed as `skipped` and left out of the coverage, and the `COVERAGE` line adds `, <n> left out ("skip")`), `max_seconds` (simulated seconds of all runs together, 100 to 2000000, default 100000; a big object such as OpenCollar needs more) and `no_close` (`summary`, the default: one `dialog-no-close` finding that counts the dialogs; `each`: one per dialog; `off`). `Ignore` counts as a close button.
- **On the command line:** `--entry` (`touch`, `touch:<object>` or an input as JSON) and `--textbox "<part>=<answer>"` (repeatable) add to or replace what the test file says; `--max-runs N`.
- **The world snapshot (WP-08 task 39):** the world starts once, up to just before the first entry input, and every run begins from a copy of it instead of starting all scripts again. The first 2 runs are also made from a fresh start and must give the same answer; if not (a part of the state the copy misses), every run starts fresh and the answer says why. A world where something is rezzed or a script loaded before the entry, or with an SLua script, chaos or a memory curve, always starts fresh. The simulated seconds still count the start, so the limits and the result are the same as without it; only the real time is shorter. `"snapshot": false` turns it off. The answer has a line `SNAPSHOT crawl: the world started once and each run began from a copy at t=<time> (checked against 2 fresh runs)` or `SNAPSHOT crawl: not used, the world started for every run: <reason>`, and `--json` a `snapshot` object (`used`, `until`, `checked_runs` or `reason`). Measured on the OpenCollar copy (9 Dec 2026): 25 runs took 4.8 instead of 16 seconds with the same dialogs, coverage and findings; with the default limits, the 75 seconds of real time allowed 488 runs (360 dialogs found, 1057 buttons pressed) instead of 134 runs (76 dialogs, 293 buttons).
- **The answer:** one `DIALOG <where>: <object>: "<message>" [<buttons>]` line per dialog found, where `<where>` is the presses that reach it, such as `(open) > Settings > Name`; then the findings (`no-dialog`, `dialog-no-close`, `dialog-no-back`, `button-silent`, `blank-slot`, `input-rejected`, `runtime-<kind>`, `crawl-incomplete`), each ending with `At: <where>`; then one `NOT PRESSED <where>: <buttons>` line per dialog with buttons left (at most 20 lines), `COVERAGE crawl: <pressed> of <total> buttons pressed (<percent> %)` and `RESULT crawl: PASS|FAIL (<dialogs>, <runs>, <errors>, <warnings>[, incomplete]) [simulated]`. Warnings do not fail a crawl; errors do. `--json` gives `dialogs` (each with `pressed` and `not_pressed`, or `answered` for a text box), `coverage` (`{"buttons": {"total", "pressed", "not_pressed", "percent"}, "dialogs": {"found", "every_button_pressed"}}`) and `findings` with `path` (the short way to the press from a fresh start: `{"button": ..., "object": ...}`, or `{"text": ...}` for a text box) and, when the run that found it pressed other buttons first, `run_path` (all its inputs after the entry, `{"open": true}` where the entry was given again), `runs` and `complete`. The coverage counts the dialogs found; a dialog behind a limit is not in it, so read `complete` too.

Tests: `tests/pinglyscript/crawl_menu.*` (one HUD; `crawl_menu_each.json` with `chain` 1 and `no_close` each), `crawl_lock.lsl` (a Lock button changes the main menu, as in OpenCollar) and `crawl_two.json` with `crawl_hud.lsl` and `crawl_board.lsl` (a HUD button opens another object's menu). Measured on the public OpenCollar copy (`examples/improve/OpenCollar`, 23 scripts, 8 Dec 2026): within the same 100000 simulated seconds, 3146 presses and 1235 dialogs instead of 2036 and 637, in 212 instead of 269 seconds; the crawl is still incomplete there. Like every run, a crawl is a simulation: test the menus in Second Life too.

## In the download

The Windows zip of every pull request and of every release holds `pinglyscript.exe` next to `PinglyMotion.exe` (it uses the same Qt files, so it runs from that folder; the release's SHA-256 sums and signature cover the whole zip). It is a console program that loads only `Qt6Core.dll` and the three MinGW files `libgcc_s_seh-1.dll`, `libstdc++-6.dll` and `libwinpthread-1.dll`, no window parts of Qt (`tests/test_pinglyscript.py` checks this). To run it from another folder, copy these four files next to it; without them Windows stops it with a message such as "Qt6Core.dll was not found" before the tool itself can say anything. The AppImage has only the program: for Linux use the packed tool (see Linux above). Run `pinglyscript --version` to see which build it is, and `pinglyscript capabilities --json` for what it can do.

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

## One shared world (WP-08 task 29)

Since 8 Dec 2026 every script in a run sees the same world, as in Second Life: two scripts in one object share what the object has
(what it rezzed, its notecard cache), and the region's sky, parcel sale, each avatar's health and game controller state are one for all
objects. Damage follows the Second Life wiki: an avatar's health is one for everything it wears; an object's health is its `PRIM_HEALTH`
and `llDamage` does not change it; one hit is applied once, after every script's `on_damage`, even when a script changes state, resets or
stops before its `on_damage` ran. Two mistakes Second Life shows on `DEBUG_CHANNEL` now fail `no_errors` (before, the test passed):
`llAdjustDamage` outside `on_damage`, and more than 10 `llDamage` calls in 30 seconds on one receiver. Keys written with capital letters
find the same avatar or object. Examples: `tests/pinglyscript/shared_*.json` (`shared_two_scripts.json`, `shared_adjust_outside.json`, `shared_rapid_fire.json`);
all rules and guesses: [LSL_GAP_FUNCTIONS.md](LSL_GAP_FUNCTIONS.md), group 4. Not measured in Second Life.

## Test a whole project: suite (Test Center, WP-08 task 30)

`pinglyscript suite <folder>` tests a whole project in one call, on your own computer, without GitHub Actions, a server or a window. It is the core of the Test Center (plan "pinglyscript as test platform", 8 Dec 2026, task 2). Every case runs through the same commands as above, so the answers are the same.

What it finds below the folder (folders whose name starts with `.`, such as `.git` and `.pinglytest`, are skipped):

| File | Case |
|---|---|
| `*.lsl`, `*.luau`, `*.slua`, `*.lua` | `check`; a `.lsl` file with an RLV line (`"@` in its text) also gets `rlv` |
| `<name>.pinglytest.json` | `run --test`, with `<name>.lsl` (or `.luau`, `.slua`, `.lua`) next to it or in the folder above it as its script when there is one, so a `tests/` folder can sit next to the scripts |
| `<name>.pinglycrawl.json` | `crawl --test`, its script found the same way; the case says how many of the buttons found were pressed |
| `*.rlvtest` | `scenario`, against the folder `objects` of `pinglysuite.json`, else the `scripts/` folder beside the scenario's folder (the layout of `rlv-tools-template/`), else the scenario's own folder |

The answer has one line per case, `PASS|FAIL|ERROR <kind> <file> (<errors>, <warnings>...)`, then the error lines of each case that failed in the usual finding form (warnings too with `--strict`), so the VS Code problem matcher reads them, and the last line `RESULT suite: PASS|FAIL (<n> cases: <passed> passed, <failed> failed; <ran> ran, <cached> from the cache) [<levels>]`. `ERROR` means the command of that case was wrong, for example a broken test file. A folder with nothing to test fails with `suite-empty`. Exit code: 0 all passed, 1 a case failed (or nothing was found), 2 the suite's own command line or `pinglysuite.json` was wrong.

The store: `<folder>/.pinglytest/` (another folder with `--store <folder>`; nothing at all with `--no-store`). It has its own `.gitignore` with `*`, so git never takes it, and nothing in it is sent anywhere.

| File | What it holds |
|---|---|
| `runs/<UTC time>.json` | The whole `--json` answer of each run; the newest 20 are kept |
| `last.json`, `last.junit.xml` | The newest answer, and the same as JUnit XML (one `<testcase>` per case, classname `pinglyscript.<kind>`, `<failure>` with the finding lines) for VS Code test extensions and other tools |
| `cache.json` | The result of each case under a key: the tool's full version, the command line, and the SHA-256 of every file the case reads (the script, the test file, every `"file"` it names, the scenario's object folder) |

`--changed` takes a case's result from the cache when its key is there, and runs only the cases whose files (or the tool) changed; a cached failure stays a failure, marked "unchanged, from the cache". `--junit <file>` also writes the JUnit XML there. `--json` prints the whole answer as one JSON object (`cases` with kind, name, command, result, exit, errors, warnings, summary, findings, seconds, level, and `coverage` for a crawl; `counts`; `store`, `run_file`).

`--repeat N` (1 to 100) runs every `run` test file N more times with the scripts in a shuffled order, seeds `--seed` (default 1), `--seed`+1, and so on. When the answer (exit code, findings and expectations) is not the same in every order, the case fails with `suite-order`, which names the seeds and the command to run one again (`pinglyscript run ... --seed N`). The sandbox is otherwise deterministic, so this is how a test that depends on the order of scripts shows up.

An optional `pinglysuite.json` in the folder: `exclude` (paths or patterns to skip: `*` and `?` stay in one folder, `**` crosses folders, a path ending in `/` is everything below it), `expect_fail` (cases that must fail, such as teaching examples; one that passes fails with `suite-expected-fail`), `objects` (the scenario folder, inside the tested folder), `strict` (true or false), `mode` (`rlva` or `rlv`) and `note`. Another key is a usage error. `rlv-tools-template/pinglysuite.json` skips `template/` and expects `examples/failing/` to fail, so `pinglyscript suite .` in a copy of the template passes.

A pass is a result in the sandbox, not in Second Life. Not done yet (plan, task 2): a stored golden log to compare against (`--baseline`) and an optional git hook.

### Coverage and mutation goals in suite

`"coverage"` in `pinglysuite.json` sets goals in percent: `lines`, `branches`, `states` (as `cover` counts them, over all LSL scripts of the folder together), `mutation` (killed mutants, with `--mutate`), `mutants` (per test file, default 40) and `untested` (`"warn"`, the default, or `"fail"`). With goals, or with `--cover`, the suite counts what every `run`, `crawl` and `scenario` case reaches (those cases then always run again, also with `--changed`, because a result from the cache has no counts) and adds one more case:

```
FAIL coverage LSL scripts (lines 6 of 16 (37.5 %), branches 2 of 4, states 1 of 4 in 2 LSL scripts, 1 untested)
covered/lamp.lsl: warning suite-untested: No test file runs this script (0 of 2 lines). Give it a <name>.pinglytest.json.
(all LSL scripts): error suite-coverage: Lines: 6 of 16 (37.5 %), below the goal of 40 % in pinglysuite.json.
```

A script under the `lines` goal gets a `suite-coverage` warning with the lines not run; a goal missed by all scripts together is an error and fails the case (exit 1). `--mutate` also runs `mutate` on every `run` test file and adds the case `mutation` (`suite-mutation` error below the `mutation` goal; each surviving mutant is a `suite-mutant-survived` warning, printed with `--strict` and always in the JSON answer). Mutation is slow (about a second a mutant for a big collar), so it belongs before a job is done, not at every save. Without goals and options nothing changes. `rlv-tools-template/pinglysuite.json` asks for 70 % of the lines and 80 % killed mutants; its scenarios reach 71.9 % of the lines (8 Dec 2026).

### The test method

The way to test a script project, for the project owner and for every AI (the rules are also in `CLAUDE.md`, "How every script is tested"):

1. **A fault gets a failing test first**, then the fix (the rule of WP-08 and WP-07, "Rule for who is right").
2. **Every script has a test file** (`<name>.pinglytest.json` next to it or in `tests/`, or a scenario or crawl that runs it): `suite` warns `suite-untested`, or fails with `"untested": "fail"`.
3. **The tests reach the code**: `pinglyscript cover` shows the lines, handlers, branches and state changes no test reaches; add the input that gets there. Goal: 70 % of the lines (`"coverage": {"lines": 70}`).
4. **The tests check the answer, not only that it runs**: `pinglyscript mutate` (or `suite --mutate`) before a job is called done; for every surviving mutant add an expectation that checks what the line does, or say why the change makes no difference. Goal: 80 % killed.
5. **The truth is Second Life**: what matters most is compared with answers recorded in Second Life (`tools/firestorm/`, `reference/`); a pass in the sandbox is said to be a pass in the sandbox.
6. **One command**: `pinglyscript suite .` with the goals in `pinglysuite.json` runs everything and fails when a goal is missed, so nobody forgets a step.

## Coverage, mutants and states (WP-08 task 31)

Three commands say how good the tests are (task 4 of the plan "pinglyscript as test platform", 8 Dec 2026). They run the
test files exactly as `run` does, in the same process, and read the scripts' syntax trees
(`src/scriptlab/lsl/coverage.h`, `mutate.h`, `stategraph.h`; commands in `src/cli/cover_cmd.cpp`). LSL scripts only: an
SLua script in a test runs as usual but is not measured. Everything is measured in the sandbox, not in Second Life.
A script is given on the command line (with a test file without `objects`) or named by the test files (`"file"` in
`objects`, their `scripts` and the scripts of their inventory items, with the same rule as `run`: the test file's folder
or the one above). Several `--test` files add up.

**`cover`** prints a `TEST` line per test file (PASS or FAIL with the first error), then per script:

```
COVER cover_door.lsl: lines 6 of 14 (42.9 %), branches 2 of 4, handlers 2 of 5, functions 1 of 1, states 1 of 3, state changes 0 of 2
  NOT RUN lines 22-23, 27, 35, 40-42, 50
  NOT RUN handler state locked, timer (line 38)
  BRANCH line 20: the if was never true
  STATE broken never entered
  STATE CHANGE default --touch_start--> locked (line 23) never taken
RESULT cover: lines 6 of 14 (42.9 %) in 1 script [simulated]
```

- A line counts when a statement that starts on it ran (blocks, labels and empty statements are not counted).
- A branch is one way of a condition: an `if` has two (true and false); a `while`, `do` or `for` condition counts true
  (the loop ran) and false (it stopped). LSL has no short-circuit `&&`/`||`, so they are not branches.
- A handler or a function counts when its body started; a state counts when the script was in it.
- Exit code 1 when a test failed (the coverage is still printed) or with `--min P` when fewer than P % of the lines ran.
- `--json`: `scripts[]` with `lines`, `statements`, `branches`, `handlers`, `functions`, `states` (each `hit`, `total`,
  `percent`), the `missed_*` lists and `state_graph` (as `states --json`, with `taken`).

**`mutate`** first runs the tests on the unchanged scripts (they must pass, else exit 1 and nothing more), with
coverage. Then it makes mutants, one small change each, only on lines the tests ran: a comparison turned around
(`<` to `<=`, `==` to `!=`), `+`/`-`/`*`/`/` and their assignments between numbers, `&&` to `||`, `++` to `--`, a whole
number changed (1 to 0, others one up), `TRUE` to `FALSE`, an `if` that tests the opposite, a `!` left out, and a
statement taken away (a function call, an assignment, a `state x;`). The changes come from the syntax tree, so the
`<` of a vector is never changed. Each mutant runs every test file: a test that fails "kills" it; a mutant that every
test passes is printed as `SURVIVED cover_door.lsl:42:9 removed: state default; (no test failed)`, a fault no test would
notice. The last line counts killed, survived, `did not compile` (left out), mutants on lines no test runs (not tried)
and those over `--max N` (default 40, at most 500, spread evenly over the scripts). `--min-score P` gives exit 1 below
P % killed. A surviving mutant can also be a change that makes no difference (an "equivalent mutant"); read the line
before adding a test. Mutants run one after another: the 23-script OpenCollar copy boot test took about 1 second per
mutant (8 Dec 2026).

**`states`** reads the state graph from the script alone (`source-checked`): a `STATE` line per state (changes in and
out, `UNREACHABLE` when no change leads there from `default`) and a `CHANGE` line per `state x;` with its event handler
and line. A change in `state_exit` is marked `IGNORED` (LSL changes no state there), and `state x;` inside state `x` is
a `NOTE` (it does nothing). With `--test` the tests run and each change says `taken N` or `NEVER TAKEN` (`simulated`).
`--dot` writes Graphviz DOT (`dot -Tsvg`): unreachable states grey, changes never taken dashed red.

The example files are in `tests/pinglyscript/` (`cover_door.lsl`, a weak test `cover_door_once.json` and a fuller one
`cover_door_full.json`).

## Chaos, repeat inputs, memory curve and contracts (WP-08 tasks 36 and 37)

These are fields of a test file (and of the control command `lsl_run`, [CONTROL.md](CONTROL.md)); they are the same code in Script Lab.

- **Repeat inputs:** `{"type": "repeat", "at": 10, "times": 50, "every": 60, "input": {"type": "chat", "channel": 9}, "texts": ["a", "b"]}` gives the input 50 times, a minute apart. `texts` are used in turn; `"random_text": {"min": 5, "max": 30, "seed": 4}` makes a new random text each time instead (the same seed gives the same texts). The text goes into `button` for a dialog input, else into `text`. At most 5000 inputs in all with repeats and chaos.
- **Chaos:** `"chaos": {"seed": 7, "count": 4, "faults": ["reset", "region_restart", "relog", "permissions", "replies"], "from": 0, "until": 120}` adds faults at random times from the seed: a script reset (the new input `{"type": "reset"}`, as the Reset button of the viewer), a region restart (`changed` with `CHANGED_REGION_START` to every object), a relog (worn objects are detached and attached again 1 to 30 seconds later), random permission answers (grant, deny or none, with a delay; only when the test gives none) and random RLV and dataserver answers. The same seed gives the same run on every computer; `--chaos N` on the command line sets the seed and keeps the other fields. The answer's `chaos` lists what was done (`seed`, `faults` with `at`, `fault` and `object` or `back`). `suite --chaos N` runs each test file N more times with seeds 1 to N (from `--seed`); a seed that fails gives `suite-chaos` with the command to run it again (`tests/test_pinglyscript_wave2.py`).
- **Memory curve (soak):** `"memory_curve": 300` samples every script's memory and open listeners every 300 simulated seconds (at most 2000 samples; a long run samples less often). The answer's `memory_curve` has per script `memory` and `listens` as `[time, value]` pairs, and `memory-growing` warns when the memory only grows (at least 1 KB over the run), with the bytes per hour and when it would be full; `listens-growing` when the open listeners only grow by at least 5. Run with a long `seconds` (up to 3600, more with `time_jump`) and repeat inputs.
- **Contracts:** `"contracts": [{"name": "menu", "link_message": {"num": 500, "from": "hud"}, "text": "^menu\\|[a-z]+$", "parts": {"separator": "|", "min": 2, "max": 2}, "id": "^[0-9a-f-]{36}$", "required": true}]` checks every link message with that number (or chat line, with `"chat": {"channel": 5, "from": "hud"}`) against the rules: `text` and `id` are regular expressions, `parts` counts the pieces after splitting. Each message that breaks a contract is a `contract-broken` error (the first 5 are shown, then a count); a `required` contract that no message matched is `contract-unused`. So a protocol between scripts (OpenCollar's link numbers, a HUD and its board) is written down once and tested in every run.

Example: `tests/pinglyscript/w2_grow.lsl` with `w2_grow.json` (repeat, random text, a memory curve and two contracts) and `w2_chaos.json`.

## Time like a real region (15 Dec 2026)

A test file can give `"timing"`, as `lsl_run` does ([SCRIPT_LAB.md](SCRIPT_LAB.md), "Time like a real region"). Two
parts are on by default: an event that does a lot of work moves the script's clock one server frame (1/45 s) per 1500
steps, and `OBJECT_SCRIPT_TIME` is high after a start, an attach or a crossing and falls over minutes. Two more come from
the owner's measurements in Second Life and are turned on in the test: `"timing": {"timer_late": true}` (timer events
come about 6 ms late, now and then 300 ms) and `"timing": {"dips": true}` (the region's frame rate and time dilation
dip to 37 and 0.65 every 10 to 20 minutes). `"timing": "sl"` turns all on, `"timing": "plain"` gives the old exact
times. `"timing": "busy"` (29 Dec 2026) is `"sl"` in an ordinary busy region, where 89 percent of the scripts run in a
frame (measured in Second Life with about 21 600 scripts and 13 avatars, one visit of three minutes). `"timing": "overloaded"` is the
worst case: the one region measured with about 42 000 scripts, an extreme, where only 21 percent run. `llGetRegionFPS` still says
45 there, but the same work takes almost five times as long and every event starts late. `"timing": {"scripts_run": 50}` sets the percent. Examples: `tests/pinglyscript/busy_region.json` and `overloaded_region.json`. Everything random comes from `"seed"` inside `timing` (default 1), so a run is the same on every computer. The
input `{"at": 30, "type": "cross", "region": "East Side", "pause": 1.5}` crosses into another region: the scripts wait,
then get `changed(CHANGED_REGION)`. Example: `tests/pinglyscript/sl_timing.lsl` with `sl_timing.json`. Since 19 Dec 2026
(OpenCollar test round 3) `"teleport": true` makes it a teleport (`changed(CHANGED_REGION | CHANGED_TELEPORT)`), and a
rezzed object with `"stays": true` stays in its region: it gets no `changed` event, keeps its URLs, and hears nothing
from the owner's region and is not heard there (chat, `llRegionSayTo`, the relay, `llGetObjectDetails`) until the owner
crosses back into that region. The log's `cross` entry lists `left_behind` and `back_in_reach`. Example:
`tests/pinglyscript/oc3_stays.json`.

Since 18 Dec 2026 (the owner's third chat log) the input `{"at": 10, "type": "relog", "offline": 20}` logs the owner out
and in again (`"detach_event": true` sends `attach(NULL_KEY)` at the logout first; for `"name_wait"` seconds after the
login, default 2, avatar names are empty), `region` takes `"channel"` (for example `"Luau"`, where SLua runs) and
`"land"` (`"mainland"`, 44 avatars and 22500 land impact, or `"estate"`, 110), and the lint `attach-logout` warns about an `attach` handler that
tells a key holder the object came off without checking that the wearer is still in the region. Examples:
`tests/pinglyscript/relog_cuff.lsl`, `relog_cuff_safe.lsl`, `relog_presence.lsl`, `region_channel.lsl`
([SCRIPT_LAB.md](SCRIPT_LAB.md), "Log out and in again"). The owner's RLV restrictions stay over a relog (the project owner,
19 Dec 2026: Second Life does not remove them when the viewer has RLV on).
Since 19 Dec 2026 (the fourth chat log) `region` also takes `"agent_limit"` (the estate's own limit, 1 up to
`agent_limit_max`) and the channel `"RC BlueSteel"`, and a missing script named in `llSetScriptState`,
`llGetScriptState` or `llResetOtherScript` gives Second Life's text `Could not find script 'name'.`
([SCRIPT_LAB.md](SCRIPT_LAB.md), "Missing scripts, RC BlueSteel").
Since 19 Dec 2026 a sensor gives at most 32, a Full Region holds 20000 (`"product": "full30k"` in `region` gives
30000), `region` takes `"parcels"` (several parcels with their own owner, so a land scanner can be tested) and
`OBJECT_SCRIPT_MEMORY` counts each Mono script's limit ([SCRIPT_LAB.md](SCRIPT_LAB.md), "Sensor of 32"). Example:
`tests/pinglyscript/parcel_survey.lsl`.

## Protocol and stranger tests: relay-check, stranger (WP-08 task 37)

`pinglyscript relay-check relay.lsl` wears the relay (the object `Relay`, attached) and puts a trap owned by a stranger next to it. From `--start` (default 5) the trap says six lines on the relay channel, 6 seconds apart: `!version`, `!implversion`, `@detach=n|@fly=n`, a line that is not a command, a command for another avatar's key and `!release`. Each gets a line `CHECK ok|FAIL <command>: <what happened> (sent ... at t=...; answer: ...)`, and what breaks the protocol is a `relay-*` finding. `--accept <button>` presses that button when the relay asks the wearer (a relay with an Ask mode). Several files are one relay of several scripts.

`pinglyscript stranger door.lsl --test door.json` runs the test's inputs three times: as the owner, as a stranger (touches, chat, dialog and text box answers from another avatar) and as chat said by an object named like the owner but owned by the stranger. It compares what the script did (RLV lines, link messages, state changes, Linkset Data, gives, payments, `llDie`) and warns `obeys-stranger` when the stranger got the same, and `obeys-name` when the object with the owner's name got more than the stranger. Lines: `STRANGER owner=<n> actions, stranger=<n> (<n> the same)` and `STRANGER object with the owner's name=<n> actions`. A script meant for everyone (a public door) can ignore the warnings.

The lint `listen-no-sender-check` finds the same kind of fault without running: a `listen` handler that sends RLV, changes state, gives items or money, sends link messages and so on (also in a function it calls) but never reads the speaker's name or key, while an `llListen` of the script has no key filter.

Examples: `tests/pinglyscript/w2_relay_good.lsl` and `w2_relay_bad.lsl`; `w2_door.lsl` (no check), `w2_doorname.lsl` (checks only the name), `w2_doorsafe.lsl` (checks the owner's key) with `w2_door.json`; `w2_open.lsl` for the lint.

## Compare with Second Life as a routine (WP-08 task 38)

Rule 5 of the test method says that what Second Life does wins. To make that a routine for any object:

1. Put `tools/firestorm/recorder/pingly_recorder.lsl` into the object in Second Life next to its scripts (and `recorder_linker.lsl` if the object's link messages should be recorded too). It says one line per event to the owner: `PINGLYREC|<seconds>|touch|owner|<link>`, `chat|<channel>|owner|other|object|<text>`, `link|<num>|<text>`, `changed|<flags>`, `attach`, `detach`. It writes no names or keys of people; `/4747 stop` and `/4747 start` (owner only) stop and start it.
2. Use the object as normal, then copy the local chat into a text file.
3. `python3 tools/firestorm/chatlog_to_test.py chat.txt --object "My HUD" --script my_hud.lsl --out my_hud.pinglytest.json` makes a test file: the touches, chat, changes and attaches become inputs at the same seconds (a person who is not the owner becomes the avatar `Visitor`), each recorded link message an expectation, and with `--object` each line the object said to the owner a `said` expectation. A line with an e-mail address, a web address or a key is refused, so you look at the chat before it goes into a public repository.
4. `pinglyscript run --test my_hud.pinglytest.json`: where it fails, the sandbox (or your test) differs from Second Life; fix the sandbox, or list the difference as known.

The recorder has its own tests (`tools/firestorm/recorder/`, `pinglyscript suite tools/firestorm/recorder --mutate`: 100 % of the lines, 80 % or more of the mutants); `tests/test_sl_recorder.py` also turns the recorder's chat from a sandbox run back into a test file that passes. The recorder itself has not yet been run in Second Life.

## Limits

- Inputs are checked as `lsl_run` checks them: at most 3600 simulated seconds (more by the seconds that `time_jump` inputs skip, 100 days at most in all), 200 inputs, 256 objects, 512 scripts (256 per object), 262144 characters of source per script and 4194304 in all (the object, script and size limits are the sandbox's own guard for its memory, not Second Life's), 1 MB per test file, 200 expectations. Hard limits stop a script that loops forever or uses too much memory.
- Expectations are checked at the end of the run, not at a given time; for checks between steps use a `.rlvtest` scenario.
- The sandbox never goes on the network. The tool reads only the files and folders named on the command line and in the test file, and writes nothing, except `suite`, which writes its results into `.pinglytest/` (or `--store`, or nowhere with `--no-store`) and the `--junit` file.
- RLV answers follow RLVa's code and the RLV specification, checked against recorded answers where they exist ([SCRIPT_LAB.md](SCRIPT_LAB.md), "Reference answers from Second Life"). LSL answers recorded in real Second Life are in `reference/lsl/` (see "What was compared with real Second Life"); everything else is simulated.

## AI agent kit: MCP without a window (WP-08 task 32)

`tools/agent/` lets an AI agent on your own computer install pinglyscript, find out what it can do, write and run tests and read the results, without the PinglyMotion window (task 5 of the plan "pinglyscript as test platform", 8 Dec 2026). Set-up and every tool: [tools/agent/README.md](../tools/agent/README.md).

- `pinglyscript_mcp.py`: an MCP server over stdio (Python 3.8 or newer, standard library only) with the tools `pinglyscript_version`, `_capabilities`, `_explain`, `_check`, `_rlv`, `_run`, `_crawl`, `_scenario`, `_compare`, `_suite`, `_cover`, `_mutate`, `_states`, `_last_results`, `_validate_test` and `_new_test` (the three coverage tools need a build with `cover`, WP-08 task 31). Each starts pinglyscript with `--json` and a fixed argument list (never a shell), and accepts only paths inside the folders given with `--root`; `--read-only` stops it writing.
- `schemas/pinglytest.schema.json` and `schemas/pinglycrawl.schema.json`: JSON Schemas of the test file and the crawl file, made by `make_schemas.py` from `tools/mcp/commands.json`; the test checks that their top-level and expect keys are exactly the ones pinglyscript accepts and that every test file in this repository fits them.
- `codes.json`: a plain explanation of every finding code and lint id (`pinglyscript_explain`).
- `get_pinglyscript.ps1`: installs `pinglyscript.exe` with its four DLLs on Windows from the Windows zip after a SHA-256 check (`-AddToPath`, `-Kit` for this kit, `-ShowMcpConfig` for the Claude Desktop, Claude Code and Codex settings).
- `AI_TEST_STANDARD.md`: the rules every AI agent follows (version, file names, order check → rlv → run → crawl → suite, `no_errors` in every test, a failing test before a fix, the level and "not Second Life" in every answer, private projects stay private).

Test: `tests/test_pinglyscript_mcp.py` (ctest `pinglyscript_mcp`). A pass is a result in the sandbox, not in Second Life.
