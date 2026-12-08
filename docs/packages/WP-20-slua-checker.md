ID: WP-20
Title: SLua in the Script Checker (check and run newer Second Life scripts)
Status: done
Owner-approved: yes
Priority: 20
Reason: The project owner approved it on 5 Dec 2026 02:05 Oslo («Kjør slua også»): SLua level 2 in the Pingly LSL/RLV Script Checker, so newer Second Life scripts written in SLua (Second Life's Lua) are checked and run too. Gain: a script maker who writes SLua gets the same compile check, warnings and sandbox run as for LSL, from the command line and in Script Lab.

## Tasks

- [x] 1. `pinglyscript check` and `pinglyscript run` for `.luau` and `.slua` files: Linden Lab's own SLua engine (the pinned commit of `cmake/slua.cmake`) compiles the script, a lint finds `ll` functions and event names that do not exist and calls with a wrong number of arguments, and the script runs in the same sandbox as LSL scripts (the same world, test files and expectations). `ll` functions run as the sandbox runs them, with SLua's rules from Linden Lab's definition files (positions from 1, booleans, nil for "not found"); `LLEvents` and `LLTimers` are the engine's own.
- [x] 2. Script Lab: with the Lua switch on and SLua chosen, Check and Run use the same code. Built as: with the switch on, `.luau` and `.slua` files in the watched folder (also a folder watched as one object) are checked and run on Save by the code of `pinglyscript check` and `run` (`lsl_check` and `lsl_run` with `"language": "slua"`), and the editor's choice follows the file's name (docs/SCRIPT_LAB.md, "The language choice").
- [x] 3. Release builds and the Script Lab web page carry SLua too. Release builds: built with the engine since part 3a (release.yml, latest.yml, the cli-linux check; licence in `licenses/SLua-MIT.txt`). The web page: built with the engine in part 3b; a name ending in `.luau` or `.slua` is checked and run as SLua (the project owner approved the page text on 5 December 2026, 10:12 Oslo: «Ja, publiser den»).

## Limits

- SLua is in beta in Second Life and its rules may change. Nothing here is tested in Second Life: a pass is a result in the sandbox.
- The memory limit used is the one of a Mono script (64 KB); Linden Lab has not published a different one for SLua.
- Start order in one object: a link message from an LSL script that starts before an SLua script of the same object (the LSL script in the root, the SLua script in a child prim) was not heard by the SLua script (seen in a CI run, 5 December 2026): the event came before the SLua script's top-level code had registered its handler and was dropped. Fixed on 8 December 2026 (the owner's «Start alle»): the event waits until the top-level code has run (`tests/pinglyscript/slua_order.json`).
- Type check: added on 8 December 2026 (warning `slua-type`, Luau's own type checker with Linden Lab's definitions; docs/SLUA_RULES.md, "Running SLua (WP-20)").
