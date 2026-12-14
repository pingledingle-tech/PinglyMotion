# Live link to Aurora

PinglyMotion can show the pose you are working on, on your own avatar in the
Aurora viewer, while you work. Aurora puts it on your avatar with its local
poser: only you see it, nothing is uploaded and it costs nothing.

The link uses Aurora's **LiveMesh**, the same local link the Blender add-on
uses, and Aurora's own LiveMesh key. At the moment the live poses need Aurora
built from
[pingledingle-tech/Aurora-Viewer-Fork](https://github.com/pingledingle-tech/Aurora-Viewer-Fork)
(an experiment in our own fork; it is not an official Aurora feature, and the Aurora team has not approved it).
Since 10 Dec 2026 one branch holds everything the link uses: **`feat/livemesh-shape-read`** has the live poses,
taking a pose back and playing whole animations (WP-13), taking your body shape (WP-26) and showing the pose on
your Animesh (WP-32). The older branches `feat/livemesh-pose-29nov`, `feat/livemesh-pose-read-anim` and
`feat/livemesh-pose-target` hold only a part of it. The newest ready-made Windows test build with all four is
the fork's branch `build/livemesh-pose-target` (built 9 Dec 2026). These branches are still on Aurora's code of
29 Nov 2026: the fork's `main` is newer (11 Dec 2026) but has no LiveMesh poses yet. The separate test build with
the Aurora fixes (`build/aurora-fixes-12dec`, see `docs/testing/next-beta.md`) has no live link.
Since 14 Dec 2026 the fork's branch **`build/aurora-fixes-livemesh-13dec`** holds both: the Aurora fixes of
13 Dec 2026 and everything of `feat/livemesh-shape-read`. Its link code (`transport.rs`, `pose.rs`, `token.rs`)
is the same as in `feat/livemesh-shape-read`, with the same port, token file and hello features, so
PinglyMotion needs no change. Its Windows test build ("Fork Windows test build", artifact `Aurora-Viewer-fork-windows-x64`) was built
green on 14 Dec 2026, including the fork's LiveMesh tests; it has not been tried on a PC yet.

## Use it

1. In Aurora (logged in, or in demo mode): **Build > LiveMesh > Enable preview**.
2. In PinglyMotion: **Options > Live link to Aurora**, or click the dot in the
   status bar. The title bar and the status bar say "Waiting for Aurora", then "Aurora live"
   once connected. Aurora's chat says PinglyMotion is connected.
3. Turn a joint or move the frame slider: your avatar takes the pose.
4. Press **Start**: Aurora plays the whole animation on your avatar at its
   real speed, with its loop, from the frame you start at. **Stop** stops it,
   and the avatar shows the frame you stopped on. (An Aurora without this
   gets the pose of every frame while PinglyMotion plays, as before.)
5. Adjust the pose on your own body in Aurora's Poser (for example a hand
   that went into your outfit), then in PinglyMotion choose
   **Edit > Take the pose from Aurora**: the pose comes back onto the frame
   you are on, as keys, and Undo takes it back. Only joints that differ get
   a key; the Avatar Position follows the hip.

6. Work on one limb while the rest of the body plays (WP-21): play a
   dance or an AO pose on your avatar in Aurora, pick a joint in
   PinglyMotion and look under **On your avatar in Aurora** at the bottom
   of the Selected joint panel (it shows only while the link is on).
   **Show this joint in Aurora** off leaves that joint to the animation in
   Aurora; **Only this limb** keeps only the picked joint and the joints
   below it (pick the collar for the whole arm); **All joints in Aurora**
   sends every joint again. The Joints list writes "(off in Aurora)" after a
   joint that is off. The choice lasts until PinglyMotion closes; it is not
   saved in the file and changes nothing in Save or Export.

7. Give the figure your own body shape (WP-26): **View > Body > Take the
   body shape from Aurora**. The figure gets the height, limb lengths and
   head size of your avatar in Aurora, and the status line says how tall it
   is. Without our Aurora build, save your shape in a viewer with
   **Develop > Avatar > Character Tests > Appearance to XML** and use
   **View > Body > Open a shape file...** instead. **View > Body > Default
   body shape** goes back. Only what you see changes: the animation, Save
   and Export stay the same. The shape is kept on your computer and comes
   back at the next start, and the body measuring commands of the control
   API use it (WP-26 part 2) until **Default body shape**.

8. Show the pose on your Animesh (WP-32): in Aurora, open the Poser on one
   of your own Animesh objects (a pet, a creature, an NPC) so that it is the
   Poser's subject. In PinglyMotion open **Setup** and, under **Live link to
   Aurora**, choose **Show the pose on: Selected Animesh**. The line under
   the choice says what it waits for, and then *The pose shows on your
   Animesh "name".* Aurora takes only an Animesh the Poser itself would let
   you pose: yours (or your group's), in your region, within 50 m. Until it
   has one, PinglyMotion asks again every 3 seconds, so you can open the
   Poser after choosing. While you play, the frames go one by one (Aurora
   plays whole animations on your avatar only). **My avatar** goes back. The
   choice lasts until PinglyMotion closes. Only you see it: nothing reaches
   Second Life. A ready script that plays the animation in Second Life is
   `examples/animesh/animesh.lsl`.

The link is off every time PinglyMotion starts. If Aurora is closed or its
preview is off, PinglyMotion keeps trying every 2 seconds. Aurora serves one LiveMesh program at a time
(the Blender add-on, PinglyMotion or another local tool). A program that connects while another is served
waits until the first one lets go: PinglyMotion then stays on "Waiting for Aurora" and comes in by itself.
Turn the link off in one program to let the other in. A mesh that another program sent stays on your avatar
after that program lets go (Aurora clears it only when its preview stops), so PinglyMotion can pose and
animate the avatar with that mesh on.

### Messages in the status bar

- *Aurora's LiveMesh preview is not on.* There is no token file (see below):
  Aurora is not running, or its preview is off. Turn it on in Aurora.
- *Aurora refused the key.* The token file holds another key than the running
  preview, for example one left by an Aurora that crashed. Turn the preview off
  and on in Aurora.
- *This Aurora version cannot show live poses.* Aurora closed the connection at
  PinglyMotion's greeting, or its answer lists no pose feature: it is an Aurora
  without the pose link. Use the build named above.
- *Aurora's LiveMesh is on, but it cannot show live poses right now (...).*
  The preview runs without the avatar skeleton; Aurora's reason is in the
  brackets.
- *The program on the LiveMesh port did not prove that it is Aurora.* /
  *... cannot prove that it is Aurora.* Some other program answered on the
  port, or it does not know the key. PinglyMotion sends no pose to it.

### Why Take the pose from Aurora is greyed

- *Open an animation first.* / *Stop playing first.* / *The first frame is
  locked...*: the same reasons as Set key.
- *Turn on the live link to Aurora first.*
- *This Aurora build cannot send poses back.* Its hello does not list
  `pose-read`: build the branch named above.

What comes back is what Aurora's Poser would save as BVH: your own changes on
the rest skeleton. A pose PinglyMotion sent and you then adjusted comes back
whole. Someone else's animation that played under the Poser never comes back
(creators' permissions, the same rule as the Poser's Save). The Poser closes
when Aurora starts playing a whole animation, so take the pose back first.

### Why Take the body shape from Aurora is greyed

- *Turn on the live link to Aurora first.*
- *This Aurora build cannot send the body shape.* Its hello does not list
  `shape-read`: build `feat/livemesh-shape-read`.

What comes over is what Aurora's own Appearance to XML saves for your own
avatar, with the same rule: never another avatar, and the sliders of a worn
shape, skin or other wearable you may not modify are left out (the status
line then says how many worn items Aurora left out). Only the skeleton is
used: bone lengths and sizes. No mesh, clothes or textures come over; those
belong to their creators. Sliders that only change a mesh body (for example
belly or muscle) change nothing on PinglyMotion's own bodies.

## How it works

Each time the LiveMesh preview starts, Aurora draws a new random key (64 hex
characters, 32 bytes) and writes it to `blender-live/<port>.token` in its data
folder, readable only by your user; it removes the file when the preview stops:

- Windows: `%LOCALAPPDATA%\Aurora\AuroraViewer\data\blender-live\17655.token`
- Linux: `~/.local/share/auroraviewer/blender-live/17655.token`
  (`$XDG_DATA_HOME` when it is set)
- macOS: `~/Library/Application Support/org.Aurora.AuroraViewer/blender-live/17655.token`

PinglyMotion looks for the token file of port 17655 first. If that one is missing
but another `<port>.token` is there (a port changed in Aurora's LiveMesh
window), it uses the newest of them and connects to that port. No token file
means the preview is off: PinglyMotion does not connect and says so.

PinglyMotion connects to `127.0.0.1` on that port and sends the 8 bytes
`AURPOS1\n`, the greeting of a pose tool (the Blender add-on sends `AURBLD2\n`
and the key itself; PinglyMotion never sends the key). An Aurora without the pose
link closes the connection at once. Aurora answers with one line of JSON
(`hello`); it must list the features `auth`, `auth-mutual` and `pose-bvh` or
`pose`, and carry a random `challenge` (32 bytes, hex).

After that, every message from PinglyMotion is a 4-byte little-endian length
followed by that many bytes of JSON. Aurora answers each one with one line of
JSON, `{"ok":true}` or `{"ok":false,"error":"..."}`.

1. `{"type":"auth","client":"PinglyMotion x.y","response":"<hex>","nonce":"<hex>"}`:
   `response` is HMAC-SHA256 of the challenge bytes with the key; `nonce` is
   16 random bytes. A wrong response gets `"error":"unauthorized"` and Aurora
   closes the connection. A right one gets
   `{"ok":true,"server_proof":"<hex>"}`, the HMAC-SHA256 of the text
   `aurora-hello:` followed by the nonce bytes, with the same key. PinglyMotion
   checks it (constant-time) and sends no pose before it matches: so it knows
   the program on the port could read the token file, as Aurora does.
2. When Aurora lists the feature `pose`:
   `{"type":"pose","rotations":{"lForeArm":[x,y,z,w],...},"positions":{"hip":[x,y,z]}}`
   whenever the pose changes: one quaternion per joint in Second Life's avatar
   axes (X forward, Y left, Z up), relative to the rest pose; the hip offset
   from frame 0 in metres. Aurora accepts PinglyMotion's joint names (it knows the
   old BVH names as aliases).
   Otherwise `{"type":"pose-bvh","bvh":"..."}` whenever the pose changes (checked every
   50 ms; the next pose waits for Aurora's answer to the previous one). The
   BVH has 3 frames: the first is neutral (no rotation), then the pose twice,
   so every joint in the pose counts as a change. Errors are shown in
   PinglyMotion's status bar.
3. A length of 0 is a heartbeat, sent after 3 seconds without a message
   (Aurora closes a link that is quiet for 10 seconds).
4. When Aurora lists `pose-read` (WP-13): `{"type":"pose-get"}` from
   Edit > Take the pose from Aurora. Aurora answers
   `{"ok":true,"bvh":"..."}`: its Poser's BVH export of your avatar (a
   neutral frame, then the pose twice; Z X Y channels; `hip` and Second Life
   joint names such as `mTorso`), or `{"ok":false,"error":"..."}` (for
   example when the Poser is not open). PinglyMotion reads frame 1 against
   frame 0 (`src/aurorapose.*`).
5. When Aurora lists `anim` (WP-13): at Start,
   `{"type":"anim","bvh":"...","loop":true,"loop_in":s,"loop_out":s}` with the
   whole animation as File > Export writes it (frame 0 is the reference, as
   in Second Life; seconds count from frame 1), then
   `{"type":"anim-play","time":s,"playing":true}`. No single poses go while
   it plays. At Stop, `{"type":"anim-stop"}`, and the pose of the frame goes
   again. Aurora plays it as a local preview, visible to you only, like the
   upload window's preview; a whole animation may be up to 16 MiB, and only
   after `auth`. When PinglyMotion goes away, Aurora stops it.

6. Joints that are off (WP-21, `src/aurorajoints.*`): the `pose` message
   leaves out their rotations, and the hip offset (`positions`) when the
   Avatar Position is off. The `pose-bvh` pose and the whole animation of
   `anim` must name every joint, so a joint that is off keeps the values of
   the first frame in every frame: it never changes and counts as not
   animated, as in Second Life. What Aurora then does with such a joint (let
   the playing animation move it) is Aurora's part and is not tested here.

7. When Aurora lists `shape-read` (WP-26): `{"type":"shape-get"}` from
   View > Body > Take the body shape from Aurora. Aurora answers
   `{"ok":true,"xml":"<linden_genepool ...>","left_out":n}`, the same text as
   its Appearance to XML, or `{"ok":false,"error":"..."}` (for example
   before your avatar has loaded). PinglyMotion reads it with the shape
   reader of the body measuring tools (`src/avatarprofile.*`) and compares
   each bone with the default shape (`src/bodyshape.*`): a scale per axis,
   and a shift of the bone's offset scaled by its parent's new size, so the
   view draws default offset times the parent's scale plus the shift, as
   Second Life does. While a shape is set it takes the place of the male
   skeleton, for both figures and both bodies.

**Animesh as target (WP-32), when Aurora lists `pose-target`:**
PinglyMotion sends `{"type":"target","target":"animesh"}` (or `"avatar"`)
when the choice in Setup changes, first thing after every new connection
when the Animesh is chosen, and again every 3 seconds until Aurora takes it
(`AuroraLink::TARGET_RETRY_MS`). Aurora answers `{"ok":true,"name":"..."}`:
the next poses go to the Animesh its Poser has open; or
`{"ok":false,"error":"..."}` and they stay on the avatar (the same refusal
is shown once). With the Animesh chosen, Start does not send `anim`: the
timeline's poses go one by one. An Aurora without `pose-target` gets no
target message, and the line in Setup says so.

Aurora's side: `crates/aurora-viewer/src/blender_live/transport.rs`,
`pose.rs` and `token.rs` in the fork, and its `docs/BLENDER_LIVE.md`
("Wire protocol", "Live poses").

Code: `src/auroralink.*`, `BVH::bvhPoseText` in `src/bvh.cpp`, joints on and off in `src/aurorajoints.*`, the body shape in `src/bodyshape.*` and `AvatarSkin::setBodyShape`.
Tests: `tests/tst_auroralink.cpp`, with a stand-in for Aurora's LiveMesh and
its token file (also the Animesh target); the Setup choice in `tests/setupdialog`; joints on and off in `tests/aurorajoints`, `tests/selectedjoint` and `tests/mainwindow`; the body shape in `tests/bodyshape`, `tests/menutexts` and `tests/mainwindow`. The environment variable `PINGLYMOTION_AURORA_TOKEN_DIR` sets the
token folder instead of Aurora's data folder; the tests use it, and it can
point PinglyMotion at a test server by hand.

## Your own animations from Aurora into your own library

Aurora can already write your own animations as `.bvh`: its animation
editor's **Export .bvh** (open your own `.anim` file first) and the Poser's
**Also .bvh** when you save a pose. Use it only for animations you made or
may use.

1. Save the `.bvh` files in one folder for your own clips (subfolders are
   fine).
2. Make the text cards for that folder with the program's own card code:

   ```
   cd bin
   pinglymotion_library_cards --own "<your clips folder>"
   ```

   This writes `index.json` and `cards.json` next to your files. Run it
   again after adding clips; `--check` only says whether they are up to date.
3. Start PinglyMotion with `PINGLYMOTION_LIBRARY_FOLDER` set to that folder.
   `find_reference` and `load_reference` (`docs/CONTROL.md`) then list and
   open your own clips, each with its card (steps, key poses, use, limits).

The folder stays on your computer. Keep private clips out of the repository.

## Planned

- Play and pause in Aurora coming back to PinglyMotion (now PinglyMotion
  leads).
- The body shape taken in the window used by the measuring commands of the
  control API, and remembered at the next start (WP-26 part 2, not started).
