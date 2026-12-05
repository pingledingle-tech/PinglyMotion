ID: WP-20
Title: SLua in the Script Checker (check and run newer Second Life scripts)
Status: running
Owner-approved: yes
Priority: 20
Reason: The project owner approved it on 5 Dec 2026 02:05 Oslo («Kjør slua også»): SLua level 2 in the Pingly LSL/RLV Script Checker, so newer Second Life scripts written in SLua (Second Life's Lua) are checked and run too. Gain: a script maker who writes SLua gets the same compile check, warnings and sandbox run as for LSL, from the command line and in Script Lab.

## Tasks

- [x] 1. `pinglyscript check` and `pinglyscript run` for `.luau` and `.slua` files: Linden Lab's own SLua engine (the pinned commit of `cmake/slua.cmake`) compiles the script, a lint finds `ll` functions and event names that do not exist and calls with a wrong number of arguments, and the script runs in the same sandbox as LSL scripts (the same world, test files and expectations). `ll` functions run as the sandbox runs them, with SLua's rules from Linden Lab's definition files (positions from 1, booleans, nil for "not found"); `LLEvents` and `LLTimers` are the engine's own.
- [ ] 2. Script Lab: with the Lua switch on and SLua chosen, Check and Run use the same code.
- [ ] 3. Release builds and the Script Lab web page carry SLua too.

## Limits

- SLua is in beta in Second Life and its rules may change. Nothing here is tested in Second Life: a pass is a result in the sandbox.
- The memory limit used is the one of a Mono script (64 KB); Linden Lab has not published a different one for SLua.
