Branch: claude/project-thread-ou7jkj
Status: done
Pull request: #804
Files:
- src/scriptlab/rlvstate.*
- src/scriptlab/rlvbehaviours.*
- src/scriptlab/lsl/lint.cpp
- src/scriptlab/lsl/interp.*
- src/scriptlab/lsl/sandbox_objects.cpp
- src/scriptlab/lsl/sandbox_scripts.cpp
- src/cli/pinglyscript.cpp
- fuzz/fuzz_rlv.cpp
- fuzz/fuzz_lsl.cpp
- fuzz/fuzz_slua.cpp
- tests/tst_rlvstate.cpp
- tests/tst_rlvtable.cpp
- tests/tst_lsllint.cpp
- tests/tst_lsllink.cpp
- tests/test_pinglyscript.py
- tests/pinglyscript/**
- tests/data/scriptlab/scenarios.json
- src/scriptlab/lsl/sandbox.h
- docs/SCRIPT_CLI.md
- docs/CONTROL.md
- docs/SCRIPT_LAB.md
- docs/packages/WP-08-script-test-cli.md
- docs/packages/WISHES.md
- docs/STATUS.md

## What

The six new script checker gaps from the OpenCollar stress test, round 2 (7 Dec 2026, the project owner: «fiks vår
sjekker»): llRegionSayTo to an avatar reaches what the avatar wears; the sandbox's own cap of 128 RLV restrictions per
object goes (no such cap in Firestorm or Kokua; Aurora guards memory at 65536, so the sandbox keeps 65536 in all as a
memory guard and says it is not a viewer limit); memory-near-limit says "over the limit" past 100 percent; compare's
start-up time ignores viewer answers and timer heartbeats; key-not-null stays quiet when the key is also compared with
""; @sit:=force without a key warns (ground sit in RLVa). Builds on the merged prim-key change (pull request 799).
