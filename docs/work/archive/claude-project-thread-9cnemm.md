Branch: claude/project-thread-9cnemm
Status: done
Pull request: #847
Files:
- src/scriptlab/lsl/control*
- src/scriptlab/lsl/generate.*
- src/scriptlab/lsl/soak.*
- src/scriptlab/lsl/contract.*
- src/scriptlab/lsl/relaycheck.*
- src/scriptlab/lsl/lint.*
- src/scriptlab/lsl/expect.*
- src/scriptlab/lsl/sandbox*
- src/scriptlab/lsl/interp*
- src/scriptlab/lsl/world.*
- src/scriptlab/lsl/rlvworld.*
- src/scriptlab/lsl/relay.*
- src/scriptlab/lsl/crawl.*
- src/scriptlab/lsl/builtins*
- src/scriptlab/rlvstate.h
- src/cli/pinglyscript.cpp
- src/cli/pinglyscript_commands.cpp
- src/cli/pinglyscript_internal.h
- src/cli/protocol_cmd.*
- src/cli/suite.*
- src/cli/sl_verified.*
- src/CMakeLists.txt
- tests/CMakeLists.txt
- fuzz/CMakeLists.txt
- tests/test_pinglyscript.py
- tests/test_pinglyscript_wave2.py
- tests/test_sl_recorder.py
- tests/test_pinglyscript_suite.py
- tests/tst_lsllint.cpp
- tests/tst_lslworld.cpp
- tests/tst_lslsteps19.cpp
- tests/tst_lslmoney.cpp
- tests/tst_labwatcher.cpp
- tests/data/scriptlab/scenarios.json
- tests/test_gen_sl_verified.py
- tests/test_snapshot_members.py
- tests/pinglyscript/CMakeLists.txt
- tests/pinglyscript/w2_*
- tools/firestorm/**
- tools/gen_sl_verified.py
- tools/agent/**
- docs/SCRIPT_CLI.md
- docs/CONTROL.md
- docs/DEV.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md

## What

Wave 2 of the plan "pinglyscript as test platform" (8 Dec 2026), approved by the project owner on 9 Dec 2026 («1 start alene»): chaos with a seed, an input generator and a memory curve (soak); protocol tests for RLV relays, contract tests for link messages and chat, and security checks (forged sender, listeners without an owner check); the Second Life comparison as a routine (what was measured in Second Life, a recorder script and a chat log to a test file); a world snapshot so a crawl starts the world once.

## Wishes
