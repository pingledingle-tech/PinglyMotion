# What a second SLua checker taught us (slua-lsp, 20 December 2026)

On 20 December 2026 the script checker (`pinglyscript`, build `0.9.0-beta.1-32-49b6e28`) was compared with `slua-lsp`
(MIT, v0.1.2, a language server for SLua) on the 18 SLua files of this repository (11 in `tests/pinglyscript`, 7 in
`tests/data/slua`). slua-lsp was built outside the repository. No code of it is used or copied; it is only the source of ideas
(see `CREDITS.md`). Marking: **seen** = run and observed; **assumed** = our reading, not checked in Second Life.

The `pinglyscript` run was a build without the Lua engine ("syntax-checked"): only syntax and our own lint rules, not the `slua-type` check
that an engine build has.

## Result

- Seen: both say PASS on 10 of the 18 files and both find the syntax error in `slua_bad.luau`.
- Seen: `pinglyscript check x.lua` read the file as LSL, because only `.luau` and `.slua` counted as SLua. It gave a false error
  (`Unexpected character ':'`, a type annotation) on all 7 `.lua` files of `tests/data/slua`; with `--language slua` all passed.
  **Fixed 20 December 2026**: a `.lua` file is SLua when `--language` is not given (`docs/SCRIPT_CLI.md`, "Options").
- Seen: a call with too many arguments (`ll.OwnerSay("a", "b")`) is found only by `pinglyscript` (`slua-arguments`); too few (`ll.Say(0)`),
  a wrong annotated type (`local x: number = "s"`) and `ll.SetTimerEvent` are found by both (slua-lsp calls the last an error, we a warning).
- Seen: on `slua_lint.luau` pinglyscript has 6 warnings and slua-lsp 5 findings (it misses the argument count).

## What slua-lsp finds that we do not

1. **Misspelled names.** An unknown `ll.` function and an unknown `LLEvents:on` event name. We have this already for functions
   (`slua-unknown-function`) and events (`slua-unknown-event`); the lesson is a "did you mean" suggestion, which slua-lsp's names give the reader.
2. **`nil` passed to `pairs` or `ipairs`** (`states.lua`, line 20). We have no such warning. Assumed: a real finding in the converted script,
   not checked in Second Life.
3. **Better type flow**: a value that may be `nil` after a branch, unknown members of a table.

## What slua-lsp finds that is wrong (do not copy)

- "Call to `show()` gives 2 arguments, at least 3 are needed" (61 of its 103 findings on `slua_measured.luau`). Assumed false: Luau lets a call
  leave out the last arguments of a parameter that has no type. A check "at least N arguments" must only fire on a parameter
  that is typed as not optional.
- Reporting every type mismatch as an error. In Second Life only the runtime error counts, so our type findings stay warnings.

## What we do better

The argument count of `ll.*`, the SLua-specific lint, running the script in the sandbox with tests, the RLV check, coverage and mutation.
slua-lsp is a good "second opinion" on names and types, not a replacement.

## Built after this note (20 December 2026, owner: "Bygg alt")

- `slua-nil-iterate`: only the sure case (a literal `nil`, or a local that is never assigned), so it gives no false warning.
- "Did you mean" on `slua-unknown-function` and `slua-unknown-event` (case, or one or two letters off).
- The false "at least N arguments" is kept out by a test (`slua_count.luau`): the type check gives nothing for an untyped parameter a call leaves out, and still warns for a typed one.
No code of slua-lsp is used.
