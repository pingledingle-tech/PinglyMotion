# PinglyMotion: product vision and roadmap

This document brings together the product vision, user value, use cases and proposed direction. It complements [IDEAS.md](IDEAS.md), the work board in [work/README.md](work/README.md) and the linked issues. The order of the work and a status word per step are in [ROADMAP.md](ROADMAP.md); what was built is in the report comment on each merged pull request, running work is the open pull requests, and the approved work and what comes next are the work packages in [packages/](packages/) with the overview in [STATUS.md](STATUS.md). This document does not repeat it. The project restarted in this repository on 18 November 2026: a number written "old #N" is an item in the old repository, see [MIGRATION.md](MIGRATION.md) for the moved items and [DECISIONS.md](DECISIONS.md) for the decisions. The sequence below is a proposal, not a commitment, schedule or replacement for existing technical decisions.

## Vision

Make it possible for newcomers to create, adapt and improve Second Life animations for free, without professional tools or paid add-ons. PinglyMotion should connect approachable posing and animation editing with open motion sources, optional AI assistance and preview on the user's avatar.

People should be able to work manually, with AI, or with both. PinglyMotion remains useful without AI or a viewer connection.

## People and the value they get

| Person and need | Value |
| --- | --- |
| A newcomer making a sit, stand or AO | An approachable way to create or adjust motion without mastering a professional 3D package. |
| A dancer or animator | Edit and reuse poses and motion sequences, with clearer timing and looping. |
| A creator with animation from another tool | A potential free route to adapt motion to the SL Bento skeleton and export it for SL. |
| Someone using AI | Describe and refine motion while retaining manual control, with visual and joint-data feedback where available. |
| A furniture or object creator | Reuse animations and, eventually, simple LSL controller templates. |

These are intended outcomes, not claims that each workflow is already implemented.

## The intended journey

**Create or import → adapt and edit → preview → export and use → reuse.**

Start with a manual pose or animation; in the future also investigate AI-generated sequences, other tools, open animation libraries and ordinary video. Adjust on the Bento skeleton, preview where possible, export to SL, and reuse the work in AOs, furniture or other objects.

## Use cases

### 1. Adjust a sitting pose for an avatar

- **User and need:** An SL user wants a sit to fit their avatar and furniture.
- **Journey:** Open or create the pose, select body parts, adjust joints, inspect the result, then save and export.
- **Value:** Less guesswork and easier correction. Aurora live preview could reduce repeated uploads.
- **Status:** Core manual editing exists. Live preview in Aurora works (old #78, old #95; tested on Windows with the Aurora fork). End-to-end export and SL upload were validated in Firestorm on 21 November 2026 (export, upload, playback, loop, slow start and finish, hands, easing, BVH route, re-import).
- **Pass when:** a sit is adjusted, previewed on the avatar in Aurora, saved as `.dingle`, exported as `.anim`, uploaded and plays in SL as it looked in PinglyMotion. Fail if the upload is refused or the pose in SL differs.
- **Issues:** [#14](https://github.com/pingledingle-tech/PinglyMotion/issues/14), [#159](https://github.com/pingledingle-tech/PinglyMotion/issues/159)

### 2. Create an AO stand or sit

- **Journey:** Create a pose, add and adjust keys, refine the loop, export and use it in an AO.
- **Value:** Create personalised everyday movement without a paid authoring tool.
- **Needs:** Reliable editing, loop points, SL export and clear instructions. An AO of original work is an idea in [IDEAS.md](IDEAS.md); ownership of imported source material must be checked separately.
- **Pass when:** a looping stand made in PinglyMotion uploads, loops between its loop points without a jump, and overrides the lower-priority default stand when used in an AO.
- **Issues:** [#159](https://github.com/pingledingle-tech/PinglyMotion/issues/159), [#11](https://github.com/pingledingle-tech/PinglyMotion/issues/11), [#53](https://github.com/pingledingle-tech/PinglyMotion/issues/53)

### 3. Make and refine a dance

- **Journey:** Create or import movement, adjust keyframes and transitions, preview and export.
- **Value:** Reuse movement and make timing changes without starting again.
- **Explore:** Reusable sequences, seamless looping, curves and possible BPM guides ([#11](https://github.com/pingledingle-tech/PinglyMotion/issues/11)). Video-to-motion and complete AI-generated dances are research ideas, not established capabilities.
- **Pass when:** a dance of up to 60 seconds with eased keys exports, uploads and plays in SL with the same timing and easing as in PinglyMotion.
- **Issues:** [#11](https://github.com/pingledingle-tech/PinglyMotion/issues/11), [#53](https://github.com/pingledingle-tech/PinglyMotion/issues/53), [#159](https://github.com/pingledingle-tech/PinglyMotion/issues/159)

### 4. Preview on the user's avatar

- **Journey:** Connect PinglyMotion to Aurora, adjust a pose or frame and see the avatar locally in the viewer.
- **Value:** Judge fit on the actual avatar before uploading.
- **Status and limit:** Works today, see [AURORA_LINK.md](AURORA_LINK.md). The pose is sent as quaternions per joint when Aurora supports it (old #95), otherwise as BVH (old #78). The preview is local only: nothing is uploaded and others do not see it. It needs Aurora built from the fork until the change is proposed upstream. Since 3 Dec 2026 a pose can also be taken back from Aurora (Edit > Take the pose from Aurora) and the whole animation plays in Aurora (WP-13); the body shape (WP-26) and the Animesh (WP-32) came later. All of it is in the fork's branch `feat/livemesh-shape-read`.
- **Pass when:** changing a joint in PinglyMotion shows the same pose on the avatar in Aurora, without an upload. Done (old #78, old #95, [#23](https://github.com/pingledingle-tech/PinglyMotion/issues/23), [#64](https://github.com/pingledingle-tech/PinglyMotion/issues/64)); synchronised playback has no issue yet.

### 5. Ask an AI to help with a pose

- **Journey:** Enable local control, describe a pose, let the assistant use joint and frame commands, inspect a screenshot, and adjust.
- **Value:** A lower barrier for starting and iterating, while the user keeps control.
- **Status:** Local HTTP and MCP commands exist; setup and available commands are in [CONTROL.md](CONTROL.md). Every assistant can read the [assistant guide](ASSISTANT_GUIDE.md) with the `read_guide` tool (Second Life rules, joint names, which way each turn goes, typical poses, a work rhythm). The assistant reads the pose, the motion and the body as text (`describe_pose`, `describe_motion`, `describe_body`), checks the animation against Second Life's rules (`check_animation`), and reads or writes a whole animation as a small table (`motion_script`, `load_motion_script`), also on top of the open animation with `mode` `merge` (one Undo step). More advanced motion generation, visual assessment and collision analysis need investigation. The **AI Assistant** button in the status bar (off at every start) shows whether an AI is connected and which one, and is where it is turned on and off (old #43; #7). Its first click opens **Connect an AI**: "Which AI do you use?" Claude, ChatGPT or Other, each with only its own steps ([UX_DECISIONS.md, 6j](UX_DECISIONS.md#6j-the-ai-assistant-button-and-connect-an-ai-built-issue-7-23-november-2026)). The Windows download has a folder `mcp`: `PinglyMotion.mcpb` installs the MCP server in the Claude app (Settings > Desktop app > Manage next to Extensions > Advanced settings > Install Extension...); `pinglymotion_mcp.js` serves ChatGPT (Connect ChatGPT writes the desktop app's `config.toml`; not yet tested) and other AI tools (not tested by us); `README.txt` has all three guides. It is the only MCP server, on Node, so no Python.
- **Pass when:** an assistant connected over MCP sets a pose from a plain description, the user can see and correct it by hand, and the program still works with the assistant disconnected.
- **Issues:** [#7](https://github.com/pingledingle-tech/PinglyMotion/issues/7), [#129](https://github.com/pingledingle-tech/PinglyMotion/issues/129)

### 6. Bring an external animation to SL

- **Journey:** Import or convert an animation, map and retarget its skeleton to Bento, review the result and export.
- **Value:** A possible free bridge from Blender and other sources to SL.
- **Status:** BVH import from another skeleton and glTF import exist ([#16](https://github.com/pingledingle-tech/PinglyMotion/issues/16), [#12](https://github.com/pingledingle-tech/PinglyMotion/issues/12)); the import window has clean-up choices (30 frames a second, start pose at frame 1, in place, smooth loop end, light smoothing, keep the feet on the floor) that are remembered between imports ([#17](https://github.com/pingledingle-tech/PinglyMotion/issues/17)); the same foot lock works on an open animation (Edit > Keep the feet still, WP-12); with two figures in Expert mode, one figure's hand can be held on a joint of the other (Edit > Hold a hand on the other figure..., WP-19); Blender interoperability is later work ([#13](https://github.com/pingledingle-tech/PinglyMotion/issues/13)). FBX/Maya conversion paths and retargeting need investigation; direct support is not promised.
- **Pass when:** a BVH from another skeleton or a glTF clip imports with a clear list of matched and left-out joints, plays on the SL skeleton, and exports and uploads like a native animation.
- **Issues:** [#16](https://github.com/pingledingle-tech/PinglyMotion/issues/16), [#12](https://github.com/pingledingle-tech/PinglyMotion/issues/12), [#13](https://github.com/pingledingle-tech/PinglyMotion/issues/13), [#159](https://github.com/pingledingle-tech/PinglyMotion/issues/159)

### 7. Turn ordinary video into movement

- **Journey:** Use an open tool to estimate motion from video, adapt it to Bento and edit the result.
- **Value:** Explore making dances and other motion without a mocap suit.
- **Status:** Idea only. Accuracy, missing depth, cleanup, rights and the integration workflow remain to be evaluated.
- **Pass when (research):** a short clip from a free tool becomes an editable animation on the Bento skeleton, with its licence and rights checked.
- **Issues:** [#17](https://github.com/pingledingle-tech/PinglyMotion/issues/17)

### 8. Make an animation usable in an object

- **Journey:** Export an animation and use it in an AO, poseball or furniture object, potentially with a generated LSL template.
- **Value:** Help users take finished animation into an SL object.
- **Status:** LSL templates and reusable libraries are ideas. LSL controls animations; it is not the animation authoring format. A full LSL IDE is outside the stated scope. The bounded exception is Script Lab, a sandbox for testing RLV and LSL scripts, with a small editor and an LSL-to-Lua converter, but no debugger and no project building ([SCRIPT_LAB_PLAN.md](SCRIPT_LAB_PLAN.md)). The small editor is built (lane 1 job F1, [SCRIPT_LAB.md](SCRIPT_LAB.md), "The editor"), with suggestions and help text from Linden Lab's definitions (job F2) and a language choice behind a Lua switch that is off at start (job F3; since WP-20 part 2, 5 December 2026, a saved `.luau` or `.slua` file is checked and run as SLua while the switch is on). Since jobs R3 and R4 it also suggests RLV commands inside `llOwnerSay("@...")`, with help, examples and plain warnings from the RLV table. Since jobs D and E the Live page runs a watched folder as one object, shown as a tree with states and memory per script, and a prop named like a prim shows the colour and transparency its scripts give it. Since job U3 a beginner starts with one click on Make example project (an example copied to their own folder, its props in the scene, a steps card), and a piece picked in the tree lights up its prop in the 3D view; the LSL-to-SLua converter is a library, and since 25 November 2026 a Convert to SLua button in the editor (behind the Lua switch) shows its result and warnings without changing the script or running anything. Since 25 November 2026 a real, large setup runs too: the public OpenCollar collar (23 scripts, GPL 2, copied unchanged into the examples with its licence) loads as one object, starts and shows its menu on a click (part (a) of «improve a finished setup»), and the tab Improve a setup shows how heavy a watched object is (memory kept and messages per script, before and after a replay of the recording), what can be better in plain words, and per script whether it can run here (parts (b) and (c)). Since 30 November 2026 the same core also runs as a command-line tool without a window, `pinglyscript`, that checks a script, runs it in the sandbox with a test file, and checks RLV lines, with plain answers an AI can read ([SCRIPT_CLI.md](SCRIPT_CLI.md)).
- **Pass when:** an uploaded animation plays from an object with `llStartAnimation`. LSL templates and libraries have no issue yet ([IDEAS.md](IDEAS.md), [#19](https://github.com/pingledingle-tech/PinglyMotion/issues/19)).
- **Issues:** [#159](https://github.com/pingledingle-tech/PinglyMotion/issues/159), [#19](https://github.com/pingledingle-tech/PinglyMotion/issues/19)

## Product areas and current direction

| Area | Direction | Tracking |
| --- | --- | --- |
| Posing | Grouped body/face/hand joints, hand presets, finer adjustment, visibility, mirroring and whole-pose controls. | [#14](https://github.com/pingledingle-tech/PinglyMotion/issues/14), old #59 joint limits |
| Timeline and motion | Keyframes, transport, zoom, interpolation, easing, looping and reusable sequences. | [#11](https://github.com/pingledingle-tech/PinglyMotion/issues/11) |
| Aurora | Live preview with quaternion poses; pose back from Aurora and whole-animation playback in Aurora (WP-13), joints on and off while the rest plays (WP-21) and the body shape of your own avatar (WP-26), all with our own Aurora build only; an upstream proposal to Aurora later. | [AURORA_LINK.md](AURORA_LINK.md), old #78, old #95 |
| AI and openness | Improve the existing local API and MCP. Avoid tying the editor to a single assistant. Easy setup and client status are built: the AI Assistant button and Connect an AI (Claude, ChatGPT, Other). | [CONTROL.md](CONTROL.md), [#7](https://github.com/pingledingle-tech/PinglyMotion/issues/7) |
| Files and SL export | Preserve existing BVH/AVM work, replace the parser and data model with regression and fuzz tests, a new working format `.dingle` ([#26](https://github.com/pingledingle-tech/PinglyMotion/issues/26)), then native .anim export. | [#9](https://github.com/pingledingle-tech/PinglyMotion/issues/9), [#10](https://github.com/pingledingle-tech/PinglyMotion/issues/10), [#26](https://github.com/pingledingle-tech/PinglyMotion/issues/26) |
| Import and retargeting | Explore glTF, Blender, an own rigged avatar and an SL Bento bridge. | [#12](https://github.com/pingledingle-tech/PinglyMotion/issues/12), [#13](https://github.com/pingledingle-tech/PinglyMotion/issues/13) |
| New motion sources | Ordinary video and more sources, subject to technical and licence checks. The library already holds 631 clips (398 CMU, 233 Mesh2Motion CC0), credited in Help > About, the README and `CREDITS.md`. | [IDEAS.md](IDEAS.md), [REFERENCE_LIBRARY_PLAN.md](REFERENCE_LIBRARY_PLAN.md) |
| Script testing | Script Lab, a sandbox in the program for RLV and LSL scripts, and the Pingly LSL/RLV Script Checker (command `pinglyscript`), the same checks and runs from the command line for people and AI tools. It is a simulation, not Second Life; which LSL functions run is listed in [LSL_GAP_FUNCTIONS.md](LSL_GAP_FUNCTIONS.md). | [SCRIPT_LAB.md](SCRIPT_LAB.md), [SCRIPT_CLI.md](SCRIPT_CLI.md), [packages/WP-08-script-test-cli.md](packages/WP-08-script-test-cli.md) |
| Props and meshes | Simple shapes and simple meshes from Blender (`.glb`, `.gltf`, `.obj`) as props in the animation and in Script Lab. Meshes that bend with the skeleton are not approved. | [packages/WP-10-mesh-props.md](packages/WP-10-mesh-props.md) |
| Safe updates | The program installs a new version itself only when it is signed with the project's own key; release `v0.3.0-beta.3` is the first signed one. | [RELEASE_SIGNING.md](RELEASE_SIGNING.md) |
| Web version | Decided by the project owner on 24 November 2026 and done (WP-05): the real program runs on the website at app/, opened from the front page (5 Dec 2026); open, save, import and export work through the browser's upload and download. The Script Lab has its own web page with SLua and AI help (WP-15, WP-20, WP-22). New code, above all the 3D view, stays web-ready ([DEV.md](DEV.md), "Web-ready code"). Remote control, the Aurora link and AI folders need the desktop program. | [ROADMAP.md](ROADMAP.md), [DECISIONS.md](DECISIONS.md), [packages/WP-05-web-and-slua.md](packages/WP-05-web-and-slua.md) |
| Use and reuse | Pose and motion libraries, editable recipes, LSL templates and an own AO. | [IDEAS.md](IDEAS.md), [README roadmap](../README.md#where-pinglymotion-is-going) |

## Roadmap

The order of the work and one status word per step are in [ROADMAP.md](ROADMAP.md); the approved work and what comes next are the work packages in [packages/](packages/), summed up in [STATUS.md](STATUS.md); running work is the open pull requests. What the program does today is in the [user manual](MANUAL.md); the numbered interface steps and how each part looks and behaves are in [UX_DECISIONS.md](UX_DECISIONS.md), under the [design charter](DESIGN_CHARTER.md). The early plan of 18 November 2026 (two tracks, posing and file formats) is done and is kept in the history of this file.

## Product principles and decisions

- Keep the focus on Second Life and Bento, with manual use available without AI or Aurora.
- Continue modernising the existing C++/Qt project in small steps, rather than starting a rewrite ([#8](https://github.com/pingledingle-tech/PinglyMotion/issues/8)).
- Blender remains a modelling and rigging tool; PinglyMotion focuses on animation authoring and SL workflows.
- Validate real SL export and uploads, actual avatar behaviour, compatibility, and rights when using external models or motion.
- Distinguish working features, prototypes, planned tasks and ideas. Do not assume that a successful local preview is an SL upload.

## Maintaining this overview

Use the job files in [work/](work/README.md) for active jobs and coordination, issues for detailed requirements, pull requests for code under review, and [ROADMAP.md](ROADMAP.md) for the order of the work. This document describes the product and user outcomes; update it when a decision or capability changes. Avoid inventing dates or treating exploratory ideas as shipped features.
