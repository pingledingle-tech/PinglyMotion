# PinglyMotion

> Issue and pull request numbers in older texts belong to the old repository of the project; see [docs/MIGRATION.md](docs/MIGRATION.md) and [docs/DECISIONS.md](docs/DECISIONS.md).

**Create, pose and refine animations for Second Life.**

PinglyMotion is a free, open-source animation editor based on QAvimator. The goal is to make it easier to create and adapt stands, sits, dances and other movement without requiring professional tools or paid add-ons.

## What you can do

- **Pose a Bento skeleton:** select and rotate joints including fingers, face, wings and tail, with joint limits and mirroring.
- **Create and edit animations:** work with keyframes and the timeline; open `.dingle`, BVH and AVM files, save as `.dingle`, and import or export Second Life `.anim` files. You can also import a BVH from another skeleton and glTF animations.
- **Preview on your avatar:** use the optional [Aurora live link](docs/AURORA_LINK.md) to see poses locally without uploading. The link goes both ways: take a pose you made in Aurora's Poser back as keys, and play the whole animation in Aurora. It currently requires the specified Aurora fork (it is not an Aurora feature).
- **Layer a small motion on a dance:** preview your animation on top of any dance (File > Preview on top of a dance) and export only the joints you moved, as a layer with a higher priority, so the dance keeps playing underneath in Second Life.
- **Dance on the beat:** **Edit > Beat grid...** takes the music's tempo (beats per minute, or tap the beat) and shows the beats on the timeline; with **Keys snap to the beat** on, a dragged key lands on a beat, and **Edit > Put keys on the beat** moves every key to its nearest beat.
- **Use your own body shape:** **View > Body** gives the figure the proportions of your avatar, from Aurora over the live link or from a shape file saved in your viewer (Appearance to XML).
- **Hold two figures together:** with two figures (Expert mode), **Edit > Hold a hand on the other figure...** keeps one figure's hand on a joint of the other while both move.
- **Keep the feet on the floor:** a choice in the import window and Edit > Keep the feet still hold a foot that stands on the floor, one Undo step.
- **Get optional AI assistance:** use the [local control interface and MCP server](docs/CONTROL.md) to pose joints, inspect screenshots and save animations. Manual editing works without AI.
- **Browse 631 ready-made motions:** the library has 398 clips from the CMU motion capture database and 233 from Mesh2Motion, each with its licence and credit line, a preview and **Use this**.
- **Test Second Life scripts without Second Life:** the **Script Lab** is a sandbox inside the program for RLV and LSL scripts (see [Script Lab](docs/SCRIPT_LAB.md)), and the **Pingly LSL/RLV Script Checker** (command `pinglyscript`) checks and runs LSL scripts and RLV lines the same way, for you or for an AI (see [Pingly LSL/RLV Script Checker](docs/SCRIPT_CLI.md)); `pinglyscript crawl` presses every button of every menu a script opens, in one go. It is a simulation, not Second Life.
- **Try it in a browser:** the real program runs on the website ([open it](https://pingledingle-tech.github.io/PinglyMotion/app/)); open, save, import and export work through the browser's upload and download. The Aurora link and the AI folders need the desktop program. The Script Lab also has its own [web page](https://pingledingle-tech.github.io/PinglyMotion/scriptlab/), with SLua and AI help.
- **Use props, also from Blender:** add simple shapes or a mesh file (`.glb`, `.gltf`, `.obj`) as a prop, in the animation and in the Script Lab; a rigged mesh (sleeve, top, skirt) bends with the skeleton.
- **Update safely:** the program can install a new version itself, but only when the update is signed with the project's own key. Release `v0.3.0-beta.3` is the first signed one (see [signed updates](docs/RELEASE_SIGNING.md)).
- **Use Windows or Linux:** builds use Qt 6.

PinglyMotion is under active development. Automated checks validate exported BVH against rules based on the Second Life loader; export, upload and playback of a test animation were tried in Second Life. Current builds require OpenGL 3.3.

## Download and get started

Download the early preview from the [Releases](https://github.com/pingledingle-tech/PinglyMotion/releases) page: the Windows zip or the Linux AppImage. It is a beta, so expect rough edges. Windows may warn because the program is not code-signed. To check your download, see the website’s [download page](https://pingledingle-tech.github.io/PinglyMotion/download.html). People who build the program themselves can also use the development builds under [Actions](https://github.com/pingledingle-tech/PinglyMotion/actions); those builds are not checked like a release.

The website has a [download page](https://pingledingle-tech.github.io/PinglyMotion/download.html) (an early preview, with how to uninstall) and a [privacy policy](https://pingledingle-tech.github.io/PinglyMotion/privacy.html) (PinglyMotion collects no personal data and sends no telemetry). To report a bug or send a suggestion, use [Issues](https://github.com/pingledingle-tech/PinglyMotion/issues/new/choose).

New to animating? Read [Your first animation](docs/FIRST_ANIMATION.md).

All documents in one overview: [docs/README.md](docs/README.md).

## Where PinglyMotion is going

The vision is an approachable path from an idea or existing movement to an animation for Second Life: create or import, adjust, preview, export and reuse.

The roadmap explores better posing and timeline tools, native SL animation export, AI-assisted workflows, import and retargeting from other tools, and eventually ideas such as video-based motion and reusable animation libraries. These are proposals, not promises of finished features.

- [Product vision, user value and use cases](docs/PRODUCT.md)
- [Working with Blender: export BVH and glTF, axes, SL skeleton, Mixamo warning](docs/BLENDER.md)
- [From video to Second Life with XR Animator: record yourself, import the BVH, limits, privacy](docs/VIDEO_GUIDE.md)
- [Make a motion from a sentence with NVIDIA Kimodo on your own graphics card (optional helper)](docs/TEXT_TO_MOTION_GUIDE.md)
- [Ideas for the future](docs/IDEAS.md)
- [Open issues and development work](https://github.com/pingledingle-tech/PinglyMotion/issues)

## Tips

- Click a body part or a small ball to select it, then turn it with the coloured rings or the sliders. Hold **Shift** while dragging a ring for finer control
- Camera: drag empty space (or the body) to turn around, **right-drag** to move sideways, **mouse wheel** to zoom. **Double-click** a joint or press **F** to look at the selected joint; the camera then turns around it. **Shift+F** shows the whole figure, **0** or **Esc** gives the home view, **1 / 3 / 7** (or the number pad) front / side / top, **Alt** + arrow keys turn around in steps
- Used to Maya, Blender or Second Life? Pick those mouse habits in **Setup** or **Help > Camera and keys...**: Maya (**Alt** + left / middle / right drag), Blender (middle-drag turns, **Shift** + middle-drag moves, **Ctrl** + middle-drag zooms, number pad **.** to focus) or Second Life (**Alt** + drag turns and zooms, **Ctrl + Alt** + drag turns, **Ctrl + Alt + Shift** + drag moves, **Alt** + click a joint to turn around it). The table in that dialog shows every gesture
- **Ctrl** + double-click a hand or foot switches IK on or off; **Shift** + double-click selects the mirrored joint too
- The balls for the face only show while the head or a face bone is selected
- Dark theme is on by default; switch to the light theme under **View > Light theme** (or press **T** in the 3D view)
- **Joints** (left), **Selected joint** (right) and **Timeline** (bottom) are panels: drag the line between a panel and the 3D view to resize, drag a panel's title bar to move it to another side or onto another panel as a tab, or double-click the title bar to tear it off into its own window (e.g. on a second screen). The **View** menu shows or hides each panel. The layout is remembered. **View > Reset layout** puts everything back

## Tests

The Linux build runs these checks (see GitHub Actions for current results):

- The skeleton files in `bin/data/` match what `tools/make_bento_skeleton.py` makes
- Automatic tests (`tests/tst_bento.cpp`): the skeleton has all 133 bones, old animations keep every key frame, every joint has limits, left and right bones mirror each other, and posed bones and saving then opening again gives the same animation
- Exported BVH files follow Second Life's upload rules (`tools/check_sl_bvh.py`, which copies the checks in the viewer's BVH loader): the root is hip, every joint name is known, the numbers line up, the animation is not longer than 60 seconds, and posed fingers, jaw and tail really end up in the animation
- Every BVH/AVM file that ships with PinglyMotion opens, saves and opens again unchanged, and broken files are refused with a reason (`tests/tst_roundtrip.cpp`)
- Inverse kinematics (IK) for hands and feet brings them back towards their goal, solves for the value just set, and moves smoothly and inside the joint limits when a goal is out of reach (`tests/tst_ik.cpp`)
- The new file reader gives the same result as the old one on every shipped file, refuses broken files with the line number, and the joint data from Firestorm loads (`tests/animfile/`, `tests/tst_jointinfo.cpp`)
- The status bar indicators and the tips setting work (`tests/statusbar/`)
- The mouse buttons and keys move the camera as described in `docs/POSING_UX.md`, and the camera turns around the point in the middle of the view (`tests/tst_camera.cpp`)
- The live link talks correctly to a stand-in for Aurora's LiveMesh (`tests/tst_auroralink.cpp`)
- The program starts and opens the example files without crashing (`tests/smoke_gui.sh`)

Automated security checks (every pull request to `main`, every night on `main`, and before every release):

- **CodeQL** (`.github/workflows/codeql.yml`) analyses the C++ code, the Python tools and the GitHub Actions workflows with the `security-extended` queries; pull requests analyse the program, the nightly run and releases also the test code
- **Sanitizers** (the `asan-ubsan` job in `.github/workflows/build.yml`) build with AddressSanitizer and UndefinedBehaviorSanitizer and run the tests, the start-up check and the remote-control check; any memory error or undefined behaviour fails the job
- **Fuzzing** (`.github/workflows/fuzz.yml`) runs every night and before every release, not on pull requests; see `fuzz/README.md`
- A release (`.github/workflows/release.yml`) runs all of these first and is only published when they pass
- **Dependency review** (`.github/workflows/dependency-review.yml`) checks actions that a pull request adds or updates against GitHub's advisory database
- **Dependabot** (`.github/dependabot.yml`) proposes updates for the GitHub Actions every week

See `docs/SECURITY_AUDIT.md` for the audit these checks come from.

To run them yourself on Linux (needs Qt 6):

```
cmake -S . -B build -DPINGLYMOTION_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

## Control with AI or other programs

PinglyMotion has an open local interface (HTTP with JSON, and an MCP server) so an AI tool or script can
pose the figure, look at it and save the animation. See [docs/CONTROL.md](docs/CONTROL.md).

To connect an AI, click **AI Assistant off** in the status bar at the bottom of the window. The first time it
asks "Which AI do you use?" (Claude, ChatGPT or Other) and shows only the steps for that AI; after that it opens a
small menu: Turn on / Turn off, who is connected and when each was last active, and "Connect another AI...". The
button is grey when off, yellow while it waits, green with the AI's name (or "2 AI connected") and red after a
request with a wrong key.

The Windows download has a folder `mcp` with `PinglyMotion.mcpb` (the extension for the Claude app),
`pinglymotion_mcp.js` (the Node helper for ChatGPT and other AI tools) and a `README.txt` with all three guides in
plain text, so they work offline (see [docs/CONTROL.md](docs/CONTROL.md#set-up-an-ai-assistant)). Claude is
tested; ChatGPT is not yet tested and other AI tools are not tested by us. If you connected another AI, tell us
what worked in [issue 414, "Connect another AI: tell us what worked"](https://github.com/pingledingle-tech/PinglyMotion/issues/414).

### How it's kept safe

- It only works on your own PC: it listens on `127.0.0.1`, so nothing on the network or the internet can reach it.
- It is off each time PinglyMotion starts.
- There is a new secret key each time you turn it on.
- Web pages cannot give it commands: every command needs the secret key.
- Turn off locks every AI out and deletes the key.

A security review was made; see the [security report](docs/SECURITY_AUDIT_21NOV.md). Automatic tests and checks run on most changes. Some checks are skipped for changes that only touch documents.

Every assistant that connects can read [docs/ASSISTANT_GUIDE.md](docs/ASSISTANT_GUIDE.md) with the `read_guide` tool: Second Life's rules for animations, joint names, which way each turn goes, typical poses and a work rhythm.

## Live preview in the Aurora viewer

In the Aurora viewer, open **Build > LiveMesh** and click **Enable preview**; then turn on **Live link to Aurora**
(the Aurora button in the status bar, or Setup) in PinglyMotion. The pose you make shows on your own avatar at once, visible only to you, with no
upload. Playing the animation plays it on your avatar too. The link uses Aurora's LiveMesh (the same local link
as its Blender add-on) with a session key. For now it needs Aurora from the
[fork](https://github.com/pingledingle-tech/Aurora-Viewer-Fork) (branch `feat/livemesh-shape-read` has everything: live poses, pose back, whole animations, body shape and Animesh; it is an experiment, not an Aurora feature). See
[docs/AURORA_LINK.md](docs/AURORA_LINK.md).

## Credits and licence

Thank you to everyone whose work PinglyMotion uses or learned from. The full list, with what we use each for and its licence, is in [CREDITS.md](CREDITS.md).

Based on QAvimator by Zi Ree and the QAvimator team (Bitbucket: QAvimator_Team/qavimator), itself a Qt port of Avimator.
Licensed under the GNU General Public License version 2 or later – see `LICENSE` / `COPYING`.

PinglyMotion is free software. You may use, study, share and change it under the GNU General Public License, version 2 or later. It carries other people’s work under their own licences, for example the Qt toolkit, avatar bodies, motion clips and example scripts. The full list with each licence is in CREDITS.md.

PinglyMotion is an independent project. It is not made, endorsed or supported by Linden Research, Inc. (Linden Lab). Second Life and Linden Lab are trademarks of Linden Research, Inc. Firestorm, Aurora, OpenCollar and other names belong to their owners.

The Bento skeleton comes from `avatar_skeleton.xml` in the [Firestorm viewer](https://github.com/FirestormViewer/phoenix-firestorm) (Linden Research, Inc. and the Firestorm project), licensed under LGPL 2.1. A copy is in `tools/firestorm/`. `tools/make_bento_skeleton.py` turns it into the skeleton files in `bin/data/`.

The default avatar body is **Ruth2 v4**, an open source Bento body from the [Ruth2 project](https://github.com/RuthAndRoth/Ruth2) (RuthAndRoth), copyright 2018 Shin Ingen and 2020 Ada Radius, with many contributors; the full list is in `bin/data/character/ruth2/LICENSE.md`. The mesh is licensed under the GNU Affero General Public License version 3 or later; the UV map is CC BY Linden Lab and the rig parts are CC BY 3.0 Machinimatrix.org. PinglyMotion's file `ruth2.pmm` is a converted, modified copy of the mesh (made by `tools/make_ruth2_mesh.py`), published under the same AGPL licence. It is a separate data file that the program reads at run time; the program's own code stays under the GPL. Source, licence texts and the list of changes are in `bin/data/character/ruth2/`. The Second Life system avatar is no longer part of PinglyMotion.

The male figure shows **Roth2 v2**, the male body from the [Roth2 project](https://github.com/RuthAndRoth/Roth2) (RuthAndRoth), copyright 2018 Shin Ingen, with many contributors; the full list is in `bin/data/character/roth2/LICENSE.md`. The mesh body parts are licensed under the GNU Affero General Public License version 3 or later; the head and the UV map are CC BY Linden Lab and the rig parts are CC BY 3.0 Machinimatrix.org. PinglyMotion's file `roth2.pmm` is a converted, modified copy of the mesh (made by `tools/make_roth2_mesh.py`), published under the same AGPL licence, as a separate data file that the program reads at run time. The nails of Roth2 (non-commercial licence) are not used. Source, licence texts and the list of changes are in `bin/data/character/roth2/`.

The optional second body (View > Body > Max) is "Maxine" from the [Max Avatar Project](https://github.com/RuthAndRoth/Max) by Ada Radius and the RuthAndRoth community, licensed under the Creative Commons Attribution 4.0 License. It is converted to PinglyMotion's own format by `tools/make_max_mesh.py`; notice and details are in `bin/data/character/max/`.

The test motions in `tests/motions/cmu/` (in the Windows zip: `examples/cmu/`) and the walk clip in `tests/motions/` come from the CMU Graphics Lab Motion Capture Database, converted to BVH by cgspeed.com. The data used in this project was obtained from mocap.cs.cmu.edu. The database was created with funding from NSF EIA-0196217. Source and licence notes: `tests/motions/cmu/README.md`.

The reference library in `library/` (in the Windows zip: `library/` next to the program; format in `docs/REFERENCE_LIBRARY_SCHEMA.md`) holds 631 clips: 398 from the CMU Graphics Lab Motion Capture Database (converted to BVH by cgspeed.com; the data used in this project was obtained from mocap.cs.cmu.edu; the database was created with funding from NSF EIA-0196217) and 233 from [Mesh2Motion](https://github.com/Mesh2Motion/mesh2motion-app), CC0 1.0. Each clip carries its licence and credit line in `library/index.json`.

**rezless.** A big thank-you to the [rezless](https://github.com/i-doll/rezless) project (MIT licence, Copyright (c) 2026 Five). Its authors measured how Second Life really answers (LSL calls, SLua, RLV viewers) on the Second Life beta grid (Aditi) and wrote the results down openly. PinglyMotion uses those measurements, with thanks, to check its sandbox and as a checklist: `reference/lsl/rezless.cases`, `docs/rezless/`. The measurements are theirs, not measured by us; no rezless code is used. Licence text: `licenses/rezless-MIT.txt`.

The test motions in `tests/motions/mesh2motion/` (in the Windows zip: `examples/mesh2motion/`) are eight clips from the [Mesh2Motion](https://github.com/Mesh2Motion/mesh2motion-app) project, released under CC0 1.0 (public domain). CC0 does not require a credit; PinglyMotion gives one anyway: thank you to the Mesh2Motion project. The source files and the commit they come from are in `tests/data/mesh2motion/`.
