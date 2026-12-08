ID: WP-26
Title: Body Shape from Aurora (the figure gets the proportions of your own avatar)
Status: done
Owner-approved: yes
Priority: 26
Reason: The parked idea "Bring the avatar's body shape and outfit from Aurora into PinglyMotion" ([PARKED.md](PARKED.md), [WISHES.md](WISHES.md), the owner's wish of 3 Dec 2026). The project owner started it on 5 Dec 2026 07:36 Oslo («5 og 1»; item 5 of the parked list, "body from Aurora"). Gain: the figure in PinglyMotion has the height, limb lengths and head size of your own avatar, so a hand that should touch the hip or a knee that should not go through the floor is right for your body, not only for the default Second Life shape. It needs our own Aurora build (Aurora-Viewer-Fork); it is not an Aurora feature and the Aurora team has not approved it.

## Tasks

Part 1 (done):

- [x] 1. The Aurora fork (`pingledingle-tech/Aurora-Viewer-Fork`, own branch and pull request in the fork only, nothing sent to Aurora) lists a new feature on the live-pose connection: `shape-read` (`{"type":"shape-get"}` is answered with `{"ok":true,"xml":"..."}`, the user's own avatar as Aurora's Appearance to XML writes it). The rule of that export is kept: only the user's own avatar, and the sliders of a worn shape, skin or other wearable the user may not modify are left out, exactly as in the file Aurora saves.
- [x] 2. In the program: **View > Body > Take the body shape from Aurora** asks for it over the live link; **View > Body > Open a shape file...** reads a shape XML saved in a viewer (Develop > Avatar > Character Tests > Appearance to XML) for people without our Aurora build; **View > Body > Default body shape** goes back. The bones of the figure get the lengths and sizes of that shape (`src/bodyshape.*` on top of the shape reader `src/avatarprofile.*`), the feet stay on the floor, and the status line says how tall the shape is. The items are greyed with a reason when they cannot be used. Automatic tests for the numbers (`tests/bodyshape`), the menu texts, reasons and the mockup (`tests/menutexts`), and the link message against a stand-in Aurora (`tests/tst_auroralink.cpp`); how it looks goes to `docs/testing/next-beta.md` as an optional owner test.

Part 2 (started by the project owner on 5 Dec 2026, «Start 1, 2, 3, 4, 5», item 3):

- [x] 3. The measuring commands of the control API (`avatar_profile`, `measure_clearance`, `check_balance`, `suggest_hover`) use the shape taken in the window when no file is given, and the choice is remembered at the next start. Done: a shape loaded with `avatar_profile` still wins and `reset` goes back to the window's shape; every answer names the body in `body_from`; the window keeps the shape in `body_shape.json` next to the settings file on the user's computer until Default body shape. Tests: `tests/bodymeasure` (`windowShapeIsMeasuredWhenNoneIsLoaded`), `tests/bodyshape` (remember, recall, damaged file), `tests/mainwindow` (a new start brings the shape back).

Part 3 (started by the project owner on 8 Dec 2026, «Så start liste»):

- [x] 4. A named body list for people with more than one avatar or mesh body: each body has a name the user chooses, its own shape and its own hover table (one row per pose: hover in cm, and whether the pose is on the ground; Copy as notecard gives the AO notecard text). **View > Body** lists the bodies by name and one click puts one on the figure; **Keep this shape as a body...** adds the shape on the figure, **Bodies and hover...** renames and removes bodies and edits the hover tables. The list and the chosen body come back at the next start (`bodies.json` next to the settings file, on the user's computer only). Code `src/bodylist.*`, `src/bodylistdialog.*`, `src/pinglymotionwindowbodies.cpp`; tests `tests/bodylist`, `tests/mainwindow` (`bodyListSwitchesAndComesBack`), `tests/menutexts`, `tests/tooltips`, `tests/keyboardfocus`; `fuzz_bodyshape` also reads `bodies.json`.

## Limits

- Only the skeleton's proportions come over: bone lengths and sizes. The outfit (mesh body, clothes, hair) does not: those meshes are other creators' assets and Aurora never sends them. The sliders that change only the mesh (for example belly or muscle) change nothing on PinglyMotion's own Ruth2 and Max bodies.
- The body shape changes only what you see and what the measuring commands measure. It is not saved in the animation file and changes nothing in Save or Export; it is kept on the user's own computer for the next start (part 2) until Default body shape.
- Needs the fork's branch `feat/livemesh-shape-read` (fork pull request 10; test build branch `build/livemesh-shape-read`) built on the owner's PC for the Aurora item; the shape file works without Aurora.
- Nothing here is tested in Second Life or in Aurora on a real avatar yet.
