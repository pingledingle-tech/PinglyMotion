# SLua rules for the converter

Status: level 1 "LSL style" is built (lane 1, job G, 23 November 2026): `src/scriptlab/lsl/lsl2slua.*`. It is a library with tests; the Script Lab editor has a Convert to SLua button for it (job lua-converter-button, 25 November 2026). Since WP-20 (5 December 2026) the script checker also checks and runs SLua scripts with Linden Lab's own engine: see "Running SLua (WP-20)" at the end. **The SLua output is not tested in Second Life** (not in a Lua beta region). SLua is Second Life's Lua (Luau), in beta; the rules may change while it is in beta.

## How the converter is built

```
LSL text -> the Script Lab's LSL parser and checker (src/scriptlab/lsl/parser.*)
         -> a layer that knows SLua: level 1 "LSL style" (slualevel1.*)
         -> a small Lua tree (luair.*)
         -> the Lua printer (luaprinter.*) -> SLua text
```

The layer holds every rule on this page. The Lua tree and the printer know only Lua's shapes, so a later level 2 ("real Lua style") is a new layer and the rest stays. `Lsl2Slua::convert()` gives the text, the LSL errors (nothing is converted when the script does not compile) and the warnings. A warning is data for the panel: line and column in the LSL text, a plain message and a suggested fix.

Level 1 keeps the script's own shape: the script still counts positions from 0 and keeps integer TRUE and FALSE inside; the converter changes things only where SLua differs (at the `ll` functions, the events and the operators). Anything it cannot write faithfully gives a warning; it never writes something else in silence.

## The source

The first source is Linden Lab's definition files from https://github.com/secondlife/lsl-definitions (MIT, Linden Research, Inc.):

- `lsl_definitions.yaml`
- `slua_definitions.yaml`
- `generated/secondlife.d.luau`

A copy of them with the licence file is kept in the repository, in `tests/data/lsl-definitions/` (the commit is in the `README.md` there). `tools/gen_slua_data.py` reads from them, for every function and event, what changes in SLua and writes `src/scriptlab/lsl/slua_data.inc`; the test `gen_slua_data` fails when the table is older than the copy. What the converter takes from the definition files (so it is not repeated here as a rule of our own):

- which arguments are positions ("index-semantics" on an argument) and which functions return a position or a list with positions in it;
- which functions return TRUE or FALSE ("bool-semantics": a boolean in SLua) and which may return nil ("number?" in `secondlife.d.luau`: "not found" is nil, not -1);
- what is removed in SLua ("slua-removed"): `TRUE`, `FALSE`, the events `state_entry` and `state_exit`, and `llSetTimerEvent`, `llResetTime`, `llGetAndResetTime` and `llSetMemoryLimit`; whether the `ll` and `llcompat` tables have a function;
- the detected functions and the multi-events ("detected-semantics"), and the `DetectedEvent` methods (`getKey`, `getName`, ...) in `secondlife.d.luau`;
- the event names `LLEvents` knows, the constants that are a `uuid` in SLua (`NULL_KEY` is a string in LSL), and that `link_message` gives its last value as a string.

## What the definition files do not say

Only these points are written here, each with its source.

- **Positions count from 1 in SLua's `ll` functions; negative positions still count from the end.** Source: the Linden Lab wiki and the SLua announcements up to 9 January 2026; for negative positions the community SLua guide by Suzanna Linn, "ll Functions" (https://suzanna-linn.github.io/slua/moving-llfunctions).
- **Multi-events get an `evts` table** instead of `num_detected` (for example `touch_start`, `collision_start`, `sensor`). Source: the Linden Lab wiki; the handler type `LLMultiEventHandler` in `secondlife.d.luau`.
- **States are simulated.** There is one table per state and a `state()` function. The pattern is from the Linden Lab wiki: the function calls `state_exit`, removes the `LLEvents` handlers, adds the new state's handlers and calls `state_entry`.
- **`jump` has no official translation.** Source: the Linden Lab wiki (Luau has no `goto`). The converter marks it and warns: "this jump cannot be converted automatically, rewrite it by hand".
- **Lua's own rules** the converter follows (Luau's language reference, https://luau.org): only `false` and `nil` are false, so 0 and "" are true; `return` must end its block; `..` joins text; vectors cannot be changed in place; `if ... then ... else` works as an expression; `+=`, `-=`, `..=` and the other compound assignments exist.

## Level 1: what it writes

| LSL | SLua (level 1) | Why |
|---|---|---|
| `llFoo(...)` | `ll.Foo(...)` | The `ll` table |
| a position argument, `llGetSubString(s, 0, -1)` | `ll.GetSubString(s, 1, -1)`; for a computed value `lsl_index(i)` | 1-based; negative stays |
| `llListFindList(...)`, `llSubStringIndex(...)` | `lsl_found(ll.ListFindList(...))` | nil becomes -1 and the position counts from 0 again, so the rest of the script works as before |
| a function that returns TRUE or FALSE | the boolean as it is in a test; `if ... then 1 else 0` where the script uses it as a number | `bool-semantics` |
| `llSetTimerEvent(...)` and the other removed functions | `llcompat.SetTimerEvent(...)`, with a warning | Removed from `ll`; `llcompat` keeps the LSL way |
| `TRUE`, `FALSE` | `1` and `0` in a value, `true` and `false` in a test | Removed in SLua |
| `if (x)`, `while (x)`, `!x`, `&&`, `\|\|` | `x ~= 0`, `s ~= ""`, `k.istruthy`, `#l > 0`, `v ~= ZERO_VECTOR`; `not`, `and`, `or` | Lua treats 0 and "" as true |
| `a == b` stored in a variable | `if a == b then 1 else 0` | A comparison is an integer in LSL |
| `integer`, `float`, ... declarations | `local name = value`, with LSL's start values (`0`, `0.0`, `""`, `NULL_KEY`, `ZERO_VECTOR`, `ZERO_ROTATION`, `{}`) | The type `integer` is removed |
| `string + string` | `a .. b` | Lua's join |
| `list + x` | `lsl_list_join(list, {x})` | Lua tables do not add |
| `list == list` | `#a == #b` | LSL compares only the lengths |
| integer `/` and `%` | `lsl_div(a, b)`, `math.fmod(a, b)` | LSL cuts toward zero |
| `(integer)f` | `lsl_int(f)` | Cuts toward zero |
| `(string)f` for a float | `string.format("%.6f", f)` | LSL writes six decimals |
| `(string)list` | `ll.DumpList2String(l, "")` | LSL joins the items |
| `(key)"text"` and text into a key | `uuid("...")` for a valid literal key, else `touuid(...)` with a warning | SLua keys must be valid |
| `&`, `\|`, `^`, `<<`, `>>`, `~` | `bit32.band`, `bit32.bor`, `bit32.bxor`, `bit32.lshift`, `bit32.arshift`, `-1 - x` | Luau's bit library |
| `<1, 2, 3>`, `<x, y, z, s>` | `vector(1, 2, 3)`, `quaternion(x, y, z, s)` | |
| `vector * vector` | `vector.dot(a, b)` | In SLua `*` scales |
| `v.x = 1` | `v = vector(1, v.y, v.z)` | Vectors cannot be changed in place |
| `i++` on its own line | `i += 1` | |
| an assignment or `++` inside an expression | a small function that does it and gives the value, with a warning | Lua has no such thing |
| `for (init; test; step)` | `init`, then `while test do ... step end` | Exact for LSL (it has no `continue`) |
| `do ... while (x)` | `repeat ... until not x` (the body in its own `do` block when a local of the body has the name used in the test) | |
| one state | event handlers with `LLEvents:on(...)`, `state_entry` as a function called at the end | |
| several states or a `state` change | the `states` tables and `state()`; `state x;` becomes `state("x")` and `return` | Simulated states |
| `touch_start(integer n)` | `function(evts)` with `local n = #evts`; `llDetectedKey(i)` becomes `evts[i + 1]:getKey()` | Multi-events |
| `jump`, `@label` | a comment and a warning | No translation |
| a name that Lua or SLua uses (`end`, `local`, `table`, `ll`, ...) | the name with `_lsl` added, with a warning | |

## Known differences (warnings or not handled)

- **Warnings:** jump; removed functions; a detected function used outside its event (written as the old `ll.DetectedKey`); `&&` and `||` whose right side changes something (LSL works out both sides, Lua may skip the right side); `!=` between lists (LSL gives the length difference); a text used as a key; a vector or rotation written as text (SLua may use other decimals); a text read as a number (`tonumber` needs the whole text to be a number); functions that return lists with positions; listens and state changes (LSL closes listens when the state changes, `state()` does not); `link_message`'s last value is a string in SLua; a name renamed; more than about 200 global names.
- **Not handled, no warning:** integer overflow (LSL wraps at 32 bits, Lua numbers do not); bit results with negative numbers (`bit32` gives 0 to 2^32-1, LSL a signed number); LSL works out the right side of an operator before the left side; an `llDetected*` position outside the list gives an error in SLua, not a null value; booleans inside lists that `ll` functions return; the order of events around a state change (`state()` runs `state_exit` and `state_entry` at once, inside the handler).
- **Not converted:** SLua's own ways (LLTimers, table functions, `evts` passed to functions): that is level 2.

## Running SLua (WP-20)

Code: `src/scriptlab/lua/sluascript.*` (compile and lint) and `src/scriptlab/lua/sluahost.*` (the run); the Interpreter (`src/scriptlab/lsl/interp.*`) calls the host instead of its LSL tree when `Script::slua` is set. Built only with `PINGLYMOTION_LUA` (the engine of `cmake/slua.cmake`). Tests: `tests/test_pinglyscript_slua.py` with the files `tests/pinglyscript/slua_*`.

What comes from Linden Lab's engine itself (so it is not a rule of ours): the parser and compiler, the `ll` functions it has itself (lists, strings, maths), `uuid`, `vector`, `quaternion`, `LLEvents` (its own dispatch, the `evts` list and `DetectedEvent`), `LLTimers`, `lljson`, `llbase64`, the constants and the sandboxing of the libraries. The engine is set up as its own script host does it (the Executor of the SLua tree): `LLEvents` and `LLTimers` are made for the script's own thread, events go through the engine's `_handleEvent`, the timer through its timer callback and the clock through its clock callback.

What the host adds, with its source:

- **Every other `ll` function runs as the sandbox runs the LSL function.** Positions given to it count from 1 and 0 is an error ("passed 0 when a 1-based index was expected"), negative positions still count from the end; a returned position counts from 1 and "not found" is `nil`; TRUE or FALSE comes back as `true` or `false`; keys come back as `uuid` (a text that is not a valid key stays text inside a list). Source: Linden Lab's definition files (the table of `sluadata.h`), as for the converter. `llcompat` gives the LSL answers (positions from 0, integers).
- **Arguments.** A number argument takes a number or a text that is a number, never a boolean; a text argument takes a text or a `uuid`, never a number; whole-number arguments are cut toward zero and kept inside 32 bits; `llcompat` also takes `true` and `false` as 1 and 0. A wrong argument gives Second Life's wording, "invalid argument #1 to 'OwnerSay' (string expected, got number)". Source: the answers the rezless project measured on Aditi ([rezless/slua-measurements.md](rezless/slua-measurements.md)); 81 of them are asked again in `tests/pinglyscript/slua_measured.luau` and come out the same.
- **Numbers in lists.** A whole number inside a list becomes an integer where the function needs one (Linden Lab on the SLua feedback board, 17 March 2025: "Any number where floor(val) == val and val is within int32 range will be acceptable, as will bools"); the functions whose lists are data (`ll.List2CSV`, `ll.DumpList2String`, `ll.List2Json`, the sort, find and insert functions) keep a Lua number a float, so `ll.List2CSV({1})` is `1.000000`, as rezless measured for `DumpList2String`.
- **Events.** The arguments are the sandbox's LSL event arguments with the types SLua gives (keys as `uuid`); `link_message` gives its last value as a text (Linden Lab's definition files). The main chunk runs once where an LSL script runs `state_entry`, also for an object rezzed from an inventory item (the sandbox does not keep the state an object had when it was taken). The sandbox starts the scripts of an object one after another; an event that reaches an SLua script before its main chunk has run (a link message from a script that started first, `on_rez`) waits in the script's queue and goes to the handler the main chunk registers, or is dropped then if it registered none (`SluaHost::waitsForStart`). In Second Life every script of an object has started before events reach it; before 8 December 2026 such an event was lost in the sandbox.
- **The type check** (`src/scriptlab/lua/sluatypes.*`, 8 December 2026). Luau's type checker (`Luau.Analysis` of the same engine, the old solver: the new one stopped with an internal error on ordinary scripts) with Linden Lab's `secondlife.d.luau` (built into the program from `tests/data/lsl-definitions/generated/` by CMake), in Luau's nonstrict mode unless the script's first line asks for another. Three changes to the definitions as they are loaded, each from a measured answer: every `ll` and `llcompat` function is marked `@checked`, so nonstrict mode reports an argument of a type the function never takes (rezless: `ll.OwnerSay(5)` is an error); a `uuid` argument also takes a `string` (the sandbox and LSL turn text into a key); an `llcompat` number also takes a boolean (rezless: `llcompat.GetSubString("abcdef", true, 3)` is "bcd"). A text written in the script that is a number gives no warning where a number is wanted (rezless: `ll.GetSubString("abcdef", "2", "3")` is "bc"). The warnings are `slua-type`; a line the lint already reported is left out. A check longer than 5 seconds stops with a warning. It is an object library (`pinglymotion_sluatypes`) that registers itself with `Slua::check`: the program, `pinglyscript`, the web page and `fuzz_slua` link it; the test programs that only link the Script Lab core do not (Luau.Analysis is large).
- **Memory.** 128 KB for a script (`kDefaultMemoryLimit` of SLua's Executor) when the run uses Second Life's memory limit, counted by the engine (the script's own allocations, its loaded code too) after a garbage collection at the end of each event; while running, a hard cap of eight times the limit stops a runaway script at once. Steps and real time count as for LSL, at the engine's safepoints (loop ends and calls).

Not checked: nothing beyond the 81 measured answers was compared with Second Life, and the type check only knows what the definitions say (a value whose type it cannot tell shows only when the script runs).
