Branch: claude/project-thread-jr7pkj
Status: active
Pull request: pending
Files:
- src/scriptlab/rlvgate.*
- src/scriptlab/rlvstate.*
- src/scriptlab/lsl/sandbox.*
- src/scriptlab/lsl/rlvworld.*
- src/scriptlab/lsl/control.cpp
- tests/tst_lslrlvgate.cpp
- tests/tst_rlvstate.cpp
- tests/test_pinglyscript.py
- tests/pinglyscript/**
- docs/SCRIPT_LAB.md
- docs/SCRIPT_CLI.md
- docs/CONTROL.md
- docs/DECISIONS.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md
- CREDITS.md

## What

RLV in the sandbox follows Firestorm's RLVa 2.4.2 source where the sandbox had guessed: rezzed objects may
send RLV (with a warning), @sendchat turns chat into "...", emotes are cut, @chatnormal also lowers shouts,
@sendchannel_except, the touch rules of @touchme, @touchfar, @touchattach and @touchall, sitting under
@unsit, @standtp, @fartouch and @interact, and folder names (part of a name, deepest @findfolder match).
