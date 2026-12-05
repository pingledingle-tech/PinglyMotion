# Fuzz tests

Fuzzing feeds random and broken input to a piece of code, millions of times, and stops when the program crashes or breaks a rule. It finds the kind of bugs the security audit found in the old BVH parser.

The targets, all built with libFuzzer, AddressSanitizer and UndefinedBehaviorSanitizer:

| Target | What it tests | Why |
|---|---|---|
| `fuzz_prop` | `PropFile::parse()` – prop files (`.prp`) | People send each other prop files |
| `fuzz_control` | `ControlApi::execute()` – the remote control commands; an input starting with `<` is a shape XML instead (WP-02 part B): `AvatarProfile::applyShape()`, then `avatar_profile`, `measure_clearance`, `check_balance` and `suggest_hover` on that shape; `set_hand` (WP-02 part C) | An AI client sends them, and it can be steered by text it read somewhere else |
| `fuzz_animfile` | `AnimFile::parse()` – the new BVH/AVM parser (`src/animfile.*`, issue #62), each input as a BVH and as an AVM file | BVH files are traded freely in Second Life communities, and they reach the parser through File > Open, "Open with" and the remote control |
| `fuzz_dingle` | `Dingle::parse()` and `Dingle::write()` – the `.dingle` working format (`src/dingle.*`, issue #26, [DINGLE_FORMAT.md](../docs/DINGLE_FORMAT.md)); an accepted file must keep every rule, and `write(parse(x))` must read back equal and stay byte-stable | `.dingle` files will be opened from outside, like BVH files |
| `fuzz_anim` | `AnimImport::parse()` – Second Life `.anim` files (`src/animimport.*`, issue #22, [ANIM_FORMAT.md](../docs/ANIM_FORMAT.md)); an accepted file must keep every limit of the data model | `.anim` files will be opened from outside |
| `fuzz_gltf` | The glTF import (`src/gltfimport.*`, issue #12): `GltfImport::read()`, sampling to frames with both rest poses, and retargeting onto a small Second Life skeleton; every accepted result must keep the rules of a parsed animation. Also the mesh reader of WP-10 A1 (`GltfImport::readMesh`, `src/meshfile.*` with its `.obj` reader): an accepted shape must be whole triangles of finite numbers inside its box. And the reader of meshes that bend with the skeleton of WP-10 A2 (`GltfImport::readRiggedMesh`, `WornMesh::fromRigged` in `src/wornmesh.*`): four joints and weights per corner, every joint and index inside its list, weights that add up to 1 | `.glb`, `.gltf` and `.obj` files come from the internet (Blender, Mixamo and other tools export them) |
| `fuzz_retargetmapping` | The hand-made joint mapping files for retargeting (`src/retargetmapping.*`, issue #16 step 4, [RETARGET_MAPPING.md](../docs/RETARGET_MAPPING.md)): `RetargetMapping::parse()`, the writer round trip, the entries on top of the automatic mapping of a small skeleton, and the retarget with it | A mapping file can come from another person or be written by an AI client |
| `fuzz_openfile` | Opening a file end to end (issue 250): each input written as a `.bvh`, `.avm` and `.dingle` file, then `BVH::checkFile()` and a whole `Animation` (`BVH::animRead`, the joint tree, the limits, the Bento reference skeleton), as File > Open and the remote control do | The parsers have their own targets; this one tests what happens after them with a real file |
| `fuzz_retargetbvh` | Importing a BVH from another skeleton (issue 250): `Retarget::mapSkeletons()` on foreign joint names and trees, then `Retarget::retarget()` with both rest poses onto `bin/data/SLFemale.bvh`; mapping indices stay inside both skeletons and every result passes `Retarget::validate()`; then `MotionImport::convert()` (the control command `import_motion`, WP-02 task F1) with every clean-up step on, and `MotionCombine::combine()` (the control command `combine_motion`, WP-16 task 1) of the file with that result both ways round | BVH files from other programs (Mixamo, CMU, XR Animator, MoMask, Kimodo) are imported this way, also by an AI client through `import_motion` |
| `fuzz_controlserver` | The control server's HTTP framing (issue 250): any bytes over a real local connection, in two pieces, to `ControlServer` (request line, headers, limits, Host, Origin, key, Content-Length, body); `@KEY@` and `@PORT@` in an input become the real key and port | Any program on the computer can connect to the server |
| `fuzz_rlv` | The Script Lab's RLV core (`src/scriptlab/`, issue 287): each line `<object>|<text>` goes to `Rlv::parseLine()` and `RlvState::apply()`; after every line the limits hold, the counters match the held restrictions, replies stay within 1023 characters and blocked actions follow the plain restrictions; the input is also read as a reference answer file and as a list of known differences (package B, `src/scriptlab/rlvreference.*`): a file that is read is written and read back the same, run against the sandbox, and every difference names a line | LSL scripts and AI clients send RLV lines through the control command `rlv_command` |
| `fuzz_lsl` | The Script Lab LSL interpreter (`src/scriptlab/lsl/`, issue 289): any bytes as an LSL script through the lexer, parser and checker (what `lsl_check` does) and the static checker (what `lsl_lint` does); every error and warning has a line, a column and a message, and every lint warning a known id; a script that compiles is then run with small limits, one chat and one touch (what `lsl_run` does; `llOwnerSay("@...")` goes to the RLV core) and must stay inside the limits; the LSL-to-SLua converter (`src/scriptlab/lsl/lsl2slua.*`, lane 1 job G) converts every input: only a script that compiles gives SLua text, the text and the warnings stay inside their limits, and every error and warning has a place and a message | An AI client writes the scripts and sends them over the control commands |
| `fuzz_recipe` | The Script Lab recipe (`src/scriptlab/labrecipe.*`, job A3, record and replay): any bytes as a `recipe.rlvtest` file through `LabRecipe::parse`; a recipe that is read is written and read back to the same steps, then replayed (at most 12 steps) on a small object held in memory, a HUD with a menu and a cuff that locks, and must stay inside its limits; its facts survive the result file (`writeResult`, `parseResult`) and compare equal to themselves; the input is also read as a `recipe.rlvresult` file | The user or an AI client writes the recipe in the object folder; `lab_replay` and every save replay it |
| `fuzz_updatemanifest` | The update manifest of signed updates (`src/updateverify.*`, WP-03, [RELEASE_SIGNING.md](../docs/RELEASE_SIGNING.md)): any bytes through `UpdateVerify::parseManifest` (an accepted manifest keeps every limit: version, platforms named once, plain file names, sizes, 32-byte checksums), and as a signature file plus manifest through `UpdateVerify::verifyManifest` with a public key whose signatures the fuzzer cannot make, which must never pass; the same bytes as GitHub's answer to the update check through `ReleaseInfo::newestRelease` (`src/releaseinfo.*`): only this project's download addresses come out | The manifest and its signature are downloaded from the internet; the signature is checked first, but the reader must still be safe. |
| `fuzz_slua` | SLua scripts in the Script Lab (`src/scriptlab/lua/`, WP-20, [SLUA_RULES.md](../docs/SLUA_RULES.md)): any bytes as an SLua script through `Slua::check` (Linden Lab's SLua engine compiles it, then our lint; what `pinglyscript check` does with a `.luau` file) and `Slua::parse`, which must agree; every finding has a place, a code and a message, and every warning a known lint id; a script that compiles is run with small limits, a chat and a touch (what `lsl_run` does), then as two objects in one sandbox with chat, touch, dialog, detach, attach and changed; it must stay inside the limits. Needs a build with `-DPINGLYMOTION_LUA=ON` (the Fuzz workflow uses it; the engine's parser, compiler and VM then get coverage and AddressSanitizer too) | People share SLua scripts, and an AI client writes them and sends them over the control commands |
| `fuzz_bodyshape` | The body shape on the figure (`src/bodyshape.*`, WP-26): any bytes as a shape XML file and as Aurora's shape (`BodyShape::read`), as `body_shape.json`, the shape kept for the next start (`BodyShape::recallFrom`, what `recall()` does at start), and as the XML inside an otherwise right `body_shape.json`, which must give the same answer as reading the XML; an accepted shape names only bones of the default skeleton, keeps every scale and shift inside its limits and has only finite numbers, also in the summary the measuring commands show; a refused `body_shape.json` always says why. `fuzz_control` reads shape XML too, but only up to 2 KB and slowly; this one takes 32 KB at about 800 inputs a second | Shape files are traded and opened with View > Body; Aurora sends the shape over the live link; `body_shape.json` lies on the computer and can be damaged |
| `fuzz_scripttest` | pinglyscript's test files (`src/cli/pinglyscript.cpp`, WP-08 and WP-29, [SCRIPT_CLI.md](../docs/SCRIPT_CLI.md)): any bytes written as a test file next to the scripts of `tests/pinglyscript/`, then `pinglyscript run --json --test <file>` and `pinglyscript crawl --json --max-runs 4 --test <file>` through the tool's own function (`pinglyscriptRun`, the same code as the program and the Script Lab web page), with one of those scripts on the command line when the file has no `"objects"`; the exit code is 0, 1 or 2, and unless the command line was refused the answer is one JSON object whose `"passed"` matches the exit code and whose findings all have a severity, a code and a message. An input whose `"file"` names more than a plain file name is left out, so the fuzzer never reads the machine's own files | People share test files, and an AI client writes them |

Not fuzzed here: `SL.lim` and the `.pmm` body meshes (read only from PinglyMotion's own data folder). The old BVH/AVM token parser is gone: the program reads files through the new parser (`AnimFile::parse`, issue #62 finished, old parser removed in pull request 43 on 18 Nov 2026), which `fuzz_animfile` fuzzes, and `fuzz_openfile` fuzzes opening a file end to end.

`fuzz/corpus/retargetmapping/` holds the start files for `fuzz_retargetmapping` (`good_*` must be read, `bad_*` must be refused, `mesh_*` are meshes for the mesh reader; `tests/retargetmapping` checks that).

`fuzz/corpus/gltf/` holds the start files for `fuzz_gltf` (`good_*` must be read, `bad_*` must be refused; `tests/gltfimport` checks that and writes them again when `PINGLYMOTION_WRITE_GLTF_CORPUS` is set to a folder).

`fuzz/corpus/anim/` holds the start files for `fuzz_anim` (`good_*` must be read, `bad_*` must be refused; `tests/animimport` checks that).

`fuzz/corpus/dingle/` holds the start files for `fuzz_dingle` (`good_stable_*` are exactly what the writer produces; a test checks that).

`fuzz/corpus/bvh/` and `fuzz/corpus/avm/` hold the start files for `fuzz_animfile`. Files named `bad_*` are broken on purpose (most of them are the files from the security audit); the others are valid. The `roundtrip` test (`tests/tst_roundtrip.cpp`) checks every one of them today: good files must open, bad files must be refused with a reason. It also opens, saves and opens again every animation file that ships with PinglyMotion, as a safety net for the new parser.

## Run

Needs clang and its sanitizer runtime (Ubuntu: `sudo apt-get install clang libclang-rt-18-dev`).

```
CC=clang CXX=clang++ cmake -S . -B build-fuzz -DCMAKE_BUILD_TYPE=Debug -DPINGLYMOTION_FUZZ=ON
cmake --build build-fuzz --target fuzz_prop fuzz_control fuzz_animfile fuzz_dingle fuzz_anim fuzz_gltf fuzz_retargetmapping \
  fuzz_openfile fuzz_retargetbvh fuzz_controlserver fuzz_rlv fuzz_lsl fuzz_recipe fuzz_slua fuzz_bodyshape fuzz_scripttest -j 2

export ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 QT_QPA_PLATFORM=offscreen
mkdir -p /tmp/prop /tmp/control
build-fuzz/fuzz/fuzz_prop -max_total_time=300 -max_len=4096 /tmp/prop fuzz/corpus/prop
build-fuzz/fuzz/fuzz_control -max_total_time=300 -max_len=2048 -dict=fuzz/control.dict /tmp/control fuzz/corpus/control
mkdir -p /tmp/animfile
build-fuzz/fuzz/fuzz_animfile -max_total_time=300 -max_len=65536 -dict=fuzz/animfile.dict /tmp/animfile fuzz/corpus/bvh fuzz/corpus/avm
mkdir -p /tmp/dingle
build-fuzz/fuzz/fuzz_dingle -max_total_time=300 -max_len=65536 -dict=fuzz/dingle.dict /tmp/dingle fuzz/corpus/dingle
mkdir -p /tmp/gltf
build-fuzz/fuzz/fuzz_gltf -max_total_time=300 -max_len=65536 -dict=fuzz/gltf.dict /tmp/gltf fuzz/corpus/gltf
mkdir -p /tmp/retargetmapping
build-fuzz/fuzz/fuzz_retargetmapping -max_total_time=300 -max_len=16384 -dict=fuzz/retargetmapping.dict /tmp/retargetmapping fuzz/corpus/retargetmapping
mkdir -p /tmp/openfile /tmp/retargetbvh /tmp/controlserver
build-fuzz/fuzz/fuzz_openfile -max_total_time=300 -max_len=65536 -dict=fuzz/animfile.dict /tmp/openfile fuzz/corpus/bvh fuzz/corpus/avm fuzz/corpus/dingle
build-fuzz/fuzz/fuzz_retargetbvh -max_total_time=300 -max_len=65536 -dict=fuzz/animfile.dict /tmp/retargetbvh fuzz/corpus/bvh tests/data/xr_animator tests/retargetsmpl tests/motions/cmu
build-fuzz/fuzz/fuzz_controlserver -max_total_time=300 -max_len=2048 -dict=fuzz/controlserver.dict /tmp/controlserver fuzz/corpus/controlserver
mkdir -p /tmp/rlv
build-fuzz/fuzz/fuzz_rlv -max_total_time=300 -max_len=4096 -dict=fuzz/rlv.dict /tmp/rlv fuzz/corpus/rlv
mkdir -p /tmp/lsl
build-fuzz/fuzz/fuzz_lsl -max_total_time=300 -max_len=8192 -dict=fuzz/lsl.dict /tmp/lsl fuzz/corpus/lsl
mkdir -p /tmp/slua /tmp/bodyshape /tmp/scripttest
build-fuzz/fuzz/fuzz_slua -max_total_time=300 -max_len=8192 -dict=fuzz/slua.dict /tmp/slua tests/pinglyscript
build-fuzz/fuzz/fuzz_bodyshape -max_total_time=300 -max_len=32768 -dict=fuzz/bodyshape.dict /tmp/bodyshape fuzz/corpus/bodyshape tests/data/shapes
build-fuzz/fuzz/fuzz_scripttest -max_total_time=300 -max_len=8192 -dict=fuzz/scripttest.dict /tmp/scripttest tests/pinglyscript
```

`fuzz_slua` needs the SLua engine: add `-DPINGLYMOTION_LUA=ON` to the first `cmake` line (it downloads the engine from GitHub; in a sandbox that cannot, clone `secondlife/slua` at the commit of `cmake/slua.cmake` and add `-DFETCHCONTENT_SOURCE_DIR_SLUA=<folder>`). Without it the target only checks that every script is refused. `fuzz_slua` and `fuzz_scripttest` read the start files straight from `tests/pinglyscript/` (the `.luau` scripts and the `.json` test files there), and `fuzz_bodyshape` also the shapes in `tests/data/shapes/`.

The first folder collects new interesting inputs; `fuzz/corpus/` holds the starting inputs and is only read.

`fuzz_control` makes a fresh animation for every input, so a crash can always be repeated with that one input. That makes it slow (about 30 inputs per second); `fuzz_prop` runs thousands per second. `fuzz_openfile` opens three files per input and is slow too (about 20 per second). `fuzz_controlserver` keeps one animation between inputs (about 100 per second); the server code it tests keeps nothing between connections.

## In CI

The `Fuzz` workflow builds the targets once and then runs every target as its own job, all at the same time (`fuzz <target>`). The job `fuzz` sums them up: it fails when any target failed, so the check name stays `fuzz`.

Time per target:

- every night on `main` and before every release: 10 minutes (600 seconds)
- a manual run on a branch: 2 minutes (120 seconds) by default. Give the optional `seconds` input for a longer run: Actions > Fuzz > Run workflow, or `gh api -X POST repos/pingledingle-tech/PinglyMotion/actions/workflows/fuzz.yml/dispatches -f ref=<branch> -f inputs[seconds]=600`

Every input has a limit of 30 seconds and 2 GB of memory (`-timeout=30 -rss_limit_mb=2048`): a hang or a memory blow-up fails the run and the input is attached like a crash file.

Collected inputs: after each target the inputs it found are minimized (`-merge=1`) and saved in the Actions cache (`fuzz-corpus-<target>-<run id>`); the next run of the same target starts from the newest saved set plus the start files in `fuzz/corpus/`. So the nightly runs add up instead of starting from nothing every time. The cache is not part of the repository. An input that found a crash still goes into `fuzz/corpus/` by hand (see below).

`fuzz_anim` also converts every accepted `.anim` file onto the program's skeleton (`AnimImportConvert::convert`, what File > Import does) and checks the result (rules of a parsed animation, loop points inside the frames). Near-limit start files are in the corpora already (the generated edge files of `tests/data/generated/`): frame time at and beyond both ends of the allowed range, more frames than allowed, 216 and 217 joints in `.anim`, and loop points at the ends.

It does not run on pull requests; after changing a parser or the control commands, start it on the branch. It is not a required check. A crash makes the run red, and the crash file is attached to the run as `fuzz-crashes-<target>`.

A new target needs a line in the matrix of `.github/workflows/fuzz.yml` (and in the build and pack steps there).

## When a crash is found

1. Download the crash file and repeat it: `build-fuzz/fuzz/fuzz_prop crash-file`.
2. Fix the bug.
3. Add the crash file to `fuzz/corpus/prop/`, `fuzz/corpus/control/`, `fuzz/corpus/bvh/` or `fuzz/corpus/avm/`, so every later run tries it first.
