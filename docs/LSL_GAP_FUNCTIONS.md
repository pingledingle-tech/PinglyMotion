# LSL functions added by the WP-08 gap job

The sandbox ran 447 of the 529 functions in Linden Lab's `lsl-definitions` (MIT, see [LSL_DEFINITION_CHECK.md](LSL_DEFINITION_CHECK.md)).
This job adds the 67 that were simply not built yet, in groups, one pull request per group. Pathfinding (12) and
god-mode functions (3) stay out on purpose.

**How sure is each answer?** Nothing here has been run in real Second Life by us. Every answer is *simulated*: it follows
the `lsl-definitions` text and the Second Life wiki. Where the rezless project (MIT, Copyright (c) 2026 Five, see
[CREDITS.md](../CREDITS.md)) measured the same thing on the Second Life beta grid, the table says *rezless measured*; the
sandbox then follows that measurement and a test checks it. A simulated answer that real Second Life gives differently is
a bug: the rule of WP-07 ("Rule for who is right") applies, and the answer is fixed and tested.

The code is `src/scriptlab/lsl/builtins_gap.cpp`; the tests are `tests/tst_lslgap.cpp`. The sandbox records sound, material
and similar effects in the event log and plays nothing.

## Group 1: colour, notecards, protected data, link sound, materials (18)

| Function | What the sandbox does | Basis |
|---|---|---|
| `llLinear2sRGB`, `llsRGB2Linear` | the standard sRGB curve per component; a straight line below the knee, also for negative values | simulated |
| `llGetNotecardLineSync` | the line from the cache; `NAK` when no asynchronous read has cached the card yet; `EOF` past the end; a missing card says "Could not find notecard 'x'." on the debug channel and gives `NAK` | rezless measured (cache needed, message, `NAK`) |
| `llFindNotecardTextSync` | `[line, column, length, ...]`, line and column counted from 1; `start` skips matches; `count` 0 means 64; an invalid pattern gives `[]`; `[NAK]` when not cached | rezless measured (positions, `(`, `NAK`); empty matches are not counted: simulated |
| `llFindNotecardTextCount` | answers through `dataserver` with the number of matches (empty matches not counted) and caches the card | simulated; the invalid-pattern answer (0) is a guess |
| `llLinksetDataWriteProtected`, `ReadProtected`, `DeleteProtected` | a protected pair is read, changed and deleted only with its passphrase; the plain functions give `LINKSETDATA_EPROTECTED` (write, delete) or `""` (read); the pair's name is still listed; the event never carries a protected value | simulated; writing a protected value over a pair that exists unprotected gives `EPROTECTED` (a guess) |
| `llLinksetDataDeleteFound` (changed) | skips protected pairs and counts them as the second number | simulated |
| `llLinksetDataCountFound` | the number of names that match the pattern, protected ones included | simulated |
| `llLinkPlaySound`, `llLinkStopSound`, `llLinkAdjustSoundVolume`, `llLinkSetSoundQueueing`, `llLinkSetSoundRadius` | recorded per link, nothing is played | simulated |
| `llSetRenderMaterial`, `llSetLinkRenderMaterial`, `llGetRenderMaterial`, `llIsLinkGLTFMaterial` | a material is an inventory item (type material) or a key; get gives the item's name when it is in the inventory, else the key, and the null key for no material or a face past the last | rezless measured (null key); a name that is neither item nor key is refused with a debug line: a guess |
