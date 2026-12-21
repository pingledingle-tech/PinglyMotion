# SL measure: measure and log in Second Life while you travel

A small kit of LSL scripts and one Python tool. The scripts sit in objects you wear (a HUD, any attachment) or in
a cart, measure by themselves what a script can see, and keep a log in the object's Linkset Data. Later you print
the log in your chat, save it, and the tool keeps it in a private folder of yours, compares the memory tests with
the script checker's estimate and writes a report over time.

Nothing leaves Second Life (no HTTP, no e-mail). Logs name regions and times: keep them private, never in this
repository. The format is in [FORMAT.md](FORMAT.md).

## One avatar with Aurora MCP (experimental)

With one HUD, use the updated `slm_logger.lsl` on a HUD attachment point.
Keep the HUD menu and pong scripts. No land, second avatar or bridge required.
Enable Aurora MCP, log in, and double-click **Solo.cmd** on Windows (Python 3.9+).
Choose 1 for five minutes, 2 for fifteen or 3 for an hour. Keep the viewer and
the console open. A session temporarily samples even a paused logger. It restores
the normal schedule afterwards. Wear only one updated logger HUD during capture.

The client sends one wearer command on channel 9, then polls owner chat on
loopback every two seconds. Expect a start line, a row every 10 seconds (30 for
an hour), extra rows on region changes, and an end line. Movement, sitting,
teleporting and region crossings are optional manual actions. Try standing still
for a minute before moving. Detaching the HUD interrupts the session.
Closing the console stops import, while the HUD finishes on its own.
A missing end, mixed sources or a row gap prevents import. Restart with a new
session after an interruption. No login, reset, payment or upload is automated.

Reports appear under **SL-measure** in your home folder, one directory per run.
Only matching measurements are saved. Treat both the reports and the viewer's
chat logs as private. The data includes locations and times. The CLI is part of
PinglyMotion's measurement kit, separate from the editor window.

Optional memory comparisons use the existing test records in this HUD's
Linkset Data, which can predate the session. For new measurements use the
memory kit below in the same HUD. Make pinglyscript available on PATH or
use `--pinglyscript` with its full executable path. Keep its DLLs together.
The comparison only covers memory probes. Other metrics are reported as observed.

For custom settings run `python aurora.py --help`. The default port is 33777.
Use `--token-file` for a nonstandard settings folder. Keep the key on this PC.
For offline testing run `python tests/test_aurora.py` here with pinglyscript
on PATH. It replays simulated HUD data through a local mock MCP endpoint.

## What it measures

| Area | What | How |
|---|---|---|
| Memory | Used and free memory of the logger, the profiler's peak during a fixed job, at start, every measurement and after every region crossing | `llGetUsedMemory`, `llGetFreeMemory`, `llGetSPMaxMemory` with `llScriptProfiler` |
| Memory tests | What globals of each type, functions, `ll` calls with numbers or strings, code lines, local variables (1, 12, 13, 24, 25), long strings, lists and lists or strings built while running cost, each against an empty script, 20 times each and once more after every crossing | The scripts in `memtests/`, made by `gen_memtests.py` |
| Lag | Region frame rate, time dilation, avatars in the region, script time of the whole object, how long a fixed job really took, how late the timer came | `llGetRegionFPS`, `llGetRegionTimeDilation`, `llGetRegionAgentCount`, `OBJECT_SCRIPT_TIME`, `llGetTime` |
| Region crossings | Time, from which region, the speed before, how long since the last event, the speed afterwards every second for 15 seconds, how long until the speed was back, how far the object jumped, lost link messages, a reset or lost state, someone sitting or standing up | `changed` (`CHANGED_REGION`, `CHANGED_TELEPORT`, `CHANGED_LINK`), the pong script, Linkset Data |
| Carts | Speed, physics on or off, riders, stops | `llGetVel`, `llGetStatus`, prim count, `moving_end`; worn while sitting: what you sit on (`OBJECT_VELOCITY`, `OBJECT_PHYSICS`, `OBJECT_SIT_COUNT`) |
| The region | Server version and channel, region type, start time, avatar limit, simulator name, idle | `llGetEnv` (no forced delay; `llGetSimulatorHostname` sleeps 10 seconds and is not used) |

## The parts

| File | Put it where |
|---|---|
| [`slm_logger.lsl`](slm_logger.lsl) | Every object that shall measure: a HUD, an attachment, a cart. |
| [`slm_pong.lsl`](slm_pong.lsl) | Next to the logger, best in another prim of the same object, to count lost link messages. |
| [`slm_hud.lsl`](slm_hud.lsl) | A HUD you wear: a menu for all your loggers (in the HUD, worn, and carts in the region), and their answers as floating text. |
| [`memtests/slm_mem_*.lsl`](memtests/) | One test object (a box) with a logger. 23 scripts; each measures itself and stops. |
| [`gen_memtests.py`](gen_memtests.py) | Makes the memory test scripts again (`--check` says if they are current). |
| [`slm.py`](slm.py) | Reads a saved chat log, a pasted dump or a CSV file into your private folder; `compare`, `report`, `scan` (the Sim Analyzer's exports). |
| [`slmscan.py`](slmscan.py) | The arithmetic and the coverage map behind `slm.py scan`. |
| [`slmformat.py`](slmformat.py) | The format for other tools (`import slmformat`). |

## Commands in Second Life

Say them on channel 9, or use the HUD. Only you, and objects you own, are obeyed.

| Command | What |
|---|---|
| `/9 dump` | The whole log as `SLM|...` lines in your chat (only you see them). `/9 dump 50`: the newest 50 rows. |
| `/9 status` | Rows, rate, crossings, pause, free Linkset Data, memory. |
| `/9 rate 30` | Measure every 30 seconds (5 to 3600; the default is 60). |
| `/9 mark text` | A row with a note of your own, for example "start of the trip". No names. |
| `/9 tag cart1` | The name this logger has in the log (otherwise the object's name). |
| `/9 pause`, `/9 resume` | Stop and start measuring; the log stays. |
| `/9 clear yes` | Delete the log (`/9 clear` alone only asks). |
| `/9 memclear` | Delete the memory test results; then reset the memory test scripts to measure again. |

The log holds the newest 500 rows of every logger (Linkset Data has 128 KB per object; 8 KB are always kept
free for other scripts). With one row a minute that is about 8 hours; with `/9 rate 300` about 41 hours. Dump
before it is full if you want everything.

## Read the log on your computer

Needs Python 3 (from python.org). In a terminal, in your PinglyMotion folder:

```
python tools\slmeasure\slm.py read "C:\path\to\chat.txt" --store "C:\Dev\pingle-sl-maalinger"
python tools\slmeasure\slm.py report --store "C:\Dev\pingle-sl-maalinger"
```

The file can be the viewer's saved chat log (Firestorm: Preferences, Chat, Logs) or a text file you pasted the
dump into, or a CSV file. Only the `SLM|` lines are kept, never the rest of your chat. Reading the same log twice
adds nothing. If the folder is a private git repository, `--commit` makes a commit and `--push` also pushes it.
The tool refuses a folder inside this repository. Before `--push` reads anything, it checks where the push goes: a
folder on this PC, or a GitHub repository that GitHub does not show to everyone (it asks `api.github.com` for the
repository's name, without logging in). A public repository, another host, or no answer from GitHub stops it.

To compare the memory tests with the script checker (`pinglyscript` on your PATH or given with `--pinglyscript`):

```
python tools\slmeasure\slm.py compare --store "C:\Dev\pingle-sl-maalinger" --pinglyscript "C:\path\to\pinglyscript.exe"
```

It writes `fasit/memfasit-<date>.json`: per test the median of what Second Life measured and the checker's
estimate, both also as the difference to the empty test.

## Read the Sim Analyzer's export

The Pingle Sim Analyzer HUD ([`examples/simscan/`](../../examples/simscan/README.md)) prints `SLM|SH` to `SLM|SE`
lines (Report, then Export). Save the chat, then:

```
python tools\slmeasure\slm.py read "C:\path\to\chat.txt" --store "C:\Dev\pingle-sl-maalinger"
python tools\slmeasure\slm.py scan --store "C:\Dev\pingle-sl-maalinger" --target 40000 --cut 5000
```

`scan` joins every export in the folder (or the chat logs you name instead of `--store`; a part saved twice counts
once, an object is one row by its key), and writes a report (`reports/scan-<date>.md`) and a map
(`reports/scan-<date>.html`, one page, no script, no names). The report says:

- what was **seen**: objects, scripts (running and stopped), land impact, scripts per land impact;
- an **estimate** of all scripts in objects with a low and a high, from the same ratio with whole 32 m squares drawn
  again (bootstrap, fixed seed so it repeats): an estimate built on the assumption that the unseen land impact holds
  as many scripts as the seen, never a count. A second row fills the parcels the HUD did not find like the found ones;
- the land impact in use that nobody saw, per parcel, and the **room not found** (the region's `region_max_prims`
  times the object bonus, against the room of the parcels found);
- with `--target N`: how many scripts per land impact the rest must hold to reach N, and how many times what was seen;
- the models with the most scripts per copy (the **gain per removal**), and with `--cut N` how many of the heaviest
  objects take away N scripts;
- the **coverage**: squares scanned, scanned but full, never scanned; the highest 64 m band that was inside the sensor.

The map shows the 8 x 8 squares of 32 m (hatched: never scanned, dashed: scanned but full, darker: more scripts), the
objects as dots and the scanned heights. Parcel borders are not in the export, so the map has squares, not parcels.
Scripts worn on avatars are not in the export of this version. The report holds object names: keep it private; the
tool refuses to write it inside this repository.

## Honest limits

- The sandbox of the script checker cannot measure Second Life's memory, lag or crossings: it runs these scripts
  with a simulated clock and estimated memory. The tests here show that the scripts work and print the right lines,
  not what Second Life will measure. The numbers that count come from Second Life.
- A script sees only its own memory, the script time of objects, and what the region reports; it cannot see the
  region's spare time, physics time or network.
- `job_ms` and `gap_ms` depend on how much script time the region gives all scripts, so they show lag, not the
  speed of one script.
- The memory tests measure Mono scripts (the default when you save a script in a Mono-capable region).

## Tests

`tests/test_slmscan.py` (ctest `slmscan`) checks `slm.py scan` on made-up exports; `tests/test_slmeasure.py` (ctest `slmeasure`) checks the scripts with pinglyscript, runs the suites, checks that
the memory tests are current, and runs `slm.py` on chat the sandbox wrote. By hand:

```
pinglyscript suite tools/slmeasure --mutate
pinglyscript suite tools/slmeasure/memtests
```

The memory test scripts have their own suite with only the line goal: their extra code is there for its size, so a
mutation of it cannot change what the script does.
