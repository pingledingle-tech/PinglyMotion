# Remote control (for AI tools and other programs)

PinglyMotion can be controlled by other programs on the same computer: pose joints, change
frames, take a picture of the 3D view, save a BVH. It is an open interface: plain HTTP with
JSON, and an MCP server on top for AI tools that speak MCP (Model Context Protocol).
Nothing here is tied to one AI.

## Turn it on

- Click the **AI Assistant** button in the status bar (bottom right) and choose **Turn on** (or **Turn on AI
  Assistant** in its setup dialog), or
- start PinglyMotion with `PinglyMotion --control` (for scripts and tests).

It is off every time PinglyMotion starts, unless you use `--control`, and it never turns on by itself. While it
is on, the window title says "AI Assistant on".

The button is one button: a coloured dot and its state in words (issue 7).

| Dot | Text | Meaning |
|---|---|---|
| Grey | `AI Assistant off` | Off |
| Yellow | `AI Assistant on, waiting for an AI` | On, no AI connected (nothing heard for 30 seconds) |
| Green | `AI Assistant: Claude`, or `AI Assistant: 2 AI connected` | Connected; the AI's name, or how many; its tip shows the last command |
| Red | `AI Assistant: a wrong key was refused` | A request with a wrong key was refused |

Clicking it: if no AI has ever connected and it is off, the dialog **Connect an AI** opens and asks "Which AI
do you use?" (Claude, ChatGPT, Other), each with only its own steps (see "Set up an AI assistant" below).
Otherwise a small menu opens: **Turn on** or **Turn off (locks every AI out)**, each AI that has connected with
when it was last active, and **Connect another AI...**. Turn off stops the server and deletes `control.json`
with the key, so every AI is locked out. PinglyMotion remembers the names of the AIs that have connected (in its
settings, group `ai_assistant`), never the key. The name comes from the AI tool (MCP `clientInfo`, header
`X-PinglyMotion-Client`) and is shown as the user knows it: `claude-ai` as Claude, `codex-mcp-client` as
ChatGPT.

## Who can use it

- Only programs on your own computer: it listens on `127.0.0.1` and nowhere else.
- Every request needs a secret key. PinglyMotion makes a new key each time it starts and writes it,
  with the address, to `control.json` (only you can read it):
  - Windows: `%LOCALAPPDATA%\PinglyMotion\control.json`
  - macOS: `~/Library/Application Support/PinglyMotion/control.json`
  - Linux: `~/.local/share/PinglyMotion/control.json`
  - Set `PINGLYMOTION_CONTROL_FILE` to use another place.
- The file is written in one step: the key goes into a temporary file that only you can read from
  the moment it is made, and that file replaces `control.json` only when everything was written.
  A file left behind by a crash is removed first. If the file cannot be written safely (for example
  a full disk or permissions that cannot be set), remote control does not start and PinglyMotion says why.
- Requests from web pages are refused, so a website you visit cannot use it.
- A program that runs as you can read the key file. Turn remote control off when you do not need it.

## HTTP

```
POST http://127.0.0.1:<port>/api
Authorization: Bearer <token>
{"command": "set_pose", "frame": 2, "joints": {"lForeArm": [0, -90, 0]}}
```

Limits: the request line and headers together at most 16 KB and the body at most 64 KB (larger
requests get `413`; for a too large body the error names the limit, the size when the header gave it, and, since many or long
Script Lab scripts are the usual cause, points to `lab_watch` with `linkset: true`, which reads the scripts from a folder
instead; the limit is a fixed safety limit and is not raised for one command); at most 8 connections at a time (more get `503`); a connection must send its whole request
header within 2 seconds, otherwise it is closed, and the rest of the request within 15 seconds (issue 249).
After an answer (any status) the server ends its side of the connection, reads and drops whatever the client still
sends, and closes when the client closes, at most 2 seconds later. So an answer is never lost: closing at once with
unread request bytes would send a TCP reset, and on Windows a reset throws away an answer the client has already
received (a refused client then saw no `503` at all).

`GET /api/commands` lists every command with its parameters. Answers are JSON with `"ok": true`,
or `"ok": false` and an `"error"` that says what to do.

```
curl -s -H "Authorization: Bearer $TOKEN" -d '{"command":"state"}' http://127.0.0.1:17700/api
```

### Name and heartbeat

A client can name itself with the header `X-PinglyMotion-Client: <name>` (printable text, up to 40
characters); the status bar shows it. `POST /api/heartbeat` (with the key, empty body) tells PinglyMotion
the client is still there without doing anything. The MCP server sends the AI tool's name from MCP
`initialize` and a heartbeat every 10 seconds.

### While a dialog is open

While the user has a dialog, a message box, a file picker or a menu open in PinglyMotion, commands that
change the document or the window are not run. They get `503` with the header `Retry-After: 2` and
`{"ok": false, "busy": "dialog", "retry_after": 2, "error": "A dialog is open in PinglyMotion. Close it and try again. ..."}`.
Nothing changes. Send the command again after a short wait, or ask the user to close the dialog.
Commands that only read still run:

| Command | While a dialog is open | Why |
|---|---|---|
| `state`, `joints`, `keys` | runs | reads only |
| `describe_motion`, `describe_body` | runs | reads only |
| `joint_positions` | runs | reads only, never moves the current frame |
| `compare` | runs | reads files and the animation, changes nothing |
| `motion_script`, `check_animation` | runs | reads only |
| `find_reference` | runs | reads the library index, not the animation |
| `rlv_state`, `lab_result` | runs | read the Script Lab state only |
| `lsl_check`, `lsl_lint` | runs | check script text, change nothing |
| `get_pose`, `describe_pose` | `503` | `frame` moves the current frame |
| `screenshot` | `503` | draws the 3D view and may move the frame |
| `set_pose`, `set_position`, `delete_key`, `set_loop`, `set_frame`, `set_frame_count`, `set_fps`, `play`, `stop`, `set_figure`, `set_camera`, `dance_preview`, `put_on_floor`, `keep_feet_still` | `503` | change the animation or the window |
| `new_animation`, `open_file`, `load_reference`, `import_motion`, `load_motion_script`, `save_file`, `export_anim` | `503` | replace, change or write the animation |
| `rlv_command`, `rlv_reset`, `lsl_run`, `lsl_event`, `lab_watch`, `lab_unwatch`, `lab_replay`, `save_script` | `503` | change the Script Lab state or write a script |
| any other name | `503` | only what is known to be safe runs |

`GET /api/commands`, `GET /api/hello` and `POST /api/heartbeat` always answer. The MCP server passes the
`503` answer on as an ordinary error. In the program, a file action whose dialog was open when the
animation changed stops and says so in the status line, instead of going on with the old animation.

### Checking that it is PinglyMotion

`control.json` stays behind if PinglyMotion crashes, and another program could then take the port.
So a client should check the program before it sends the key: `GET /api/hello?nonce=<64 random hex digits>`
(no key needed) answers `{"ok": true, "proof": "<hex>"}`, where proof is
HMAC-SHA256(key, `"pinglymotion-hello:" + nonce`). Compare it with your own result and send nothing if it
differs. The MCP server does this before every request.

Commands: `state`, `joints`, `get_pose`, `set_pose`, `set_position`, `delete_key`, `keys`,
`set_loop`, `set_frame`, `set_frame_count`, `set_fps`, `play`, `stop`, `new_animation`, `open_file`,
`save_file`, `screenshot`, `set_figure`, `set_camera`, `describe_pose`, `describe_motion`, `describe_body`,
`joint_positions`, `compare`, `avatar_profile`, `measure_clearance`, `check_balance`, `suggest_hover`,
`motion_script`, `load_motion_script`, `check_animation`, `put_on_floor`, `keep_feet_still`,
`export_anim`, `dance_preview`, `find_reference`, `load_reference`, `import_motion`, `rlv_command`, `rlv_state`, `rlv_reset`, `lsl_check`, `lsl_lint`, `lsl_run`,
`lab_watch`, `lab_unwatch`, `lab_result`, `lab_replay`, `save_script`. `screenshot` has options for several views, frames and labels (below).

### Files

`open_file`, `save_file` and `export_anim` only work in one folder: `PinglyMotion` in the Documents folder of the user
who runs PinglyMotion (for example `C:\Users\<name>\Documents\PinglyMotion` on Windows). It is made when
it is first needed, and `state` shows it as `folder`, with the user's home folder written as `<home>` so the account name stays out of the AI app. A plain file name such as `pose.bvh` means a file
in that folder. Paths outside it, also through `..` or links, are refused. Unusual names are refused by their
text alone, before the program looks at any file (issue 244): network names (`//host/...`, `\\host\...`), drive
letters, `:` anywhere, `..`, empty parts, a trailing dot or space, and device names such as `CON`, `NUL` or `COM1`
(also `NUL.bvh`). A full path is only accepted when its text starts with the real work folder; use plain file names, since `state` shows `<home>` instead of the home folder.

- `open_file` opens `.dingle`, `.bvh` and `.avm` files (the ending in any case). A file that cannot be
  read gives an error that says why, at once: while remote control opens a file the program shows
  no message box (it would block the answer until someone clicks it).
- `save_file` never replaces another file. Saving again to the file that is open is fine.
- `export_anim` writes only a new file ending in `.anim`; it never replaces any file.
- `new_animation` and `open_file` refuse while there are unsaved changes; save first.
- After File > Close animation no animation is open. Then every command that works on an animation answers "No animation is open."; `new_animation`, `open_file`, `find_reference`, `load_reference` and `import_motion` still work and start one.
- `PINGLYMOTION_CONTROL_FOLDER` sets another folder (used by the tests).

### Easing and loop points

- `set_pose` takes an optional `easing`: `linear` (Even), `ease-in` (Slow start), `ease-out` (Slow finish),
  `ease-in-out` (Slow both ends, the default of a new key), `ease-out-overshoot` (Overshoot then settle) or
  `constant` (Hold then snap). These are the technical names of `src/easing.*` and of a key's `curve` in
  `.dingle`. It is the easing of the movement into each key the call makes, from the joint's key before it, the same choice the easing tiles show for that key (the program stores it on the key before). The first key of a joint has no movement into it: easing there changes nothing and `keys` shows the default. Without `easing`
  a key that already exists keeps the one it has, and a new key gets `ease-in-out` (the ease options of the
  settings dialog do not decide it). A name that is not one of the six (the match is exact, also in case) fails with
  an error that lists all six, and no key is made. A custom curve drawn in the curve editor on that key is
  replaced by the named choice. The answer repeats the name as `easing`.
- `keys` also returns `easing`: for one `joint` an object from frame number (as text) to name, for all joints
  an object from joint to such an object (as `joints` does). A key with a custom curve says `custom`. The
  `frames` lists are unchanged.
- `set_loop` takes `in` and `out`, two whole frame numbers (first frame is 1), `in` before `out`, both
  from 1 to the number of frames; or `off: true`, which puts the loop points back to the default (the whole
  animation, from frame 2 while the first frame is protected). Anything else fails and changes nothing. The
  answer has `loop_in` and `loop_out`. The Loop In and Loop Out fields under the timeline show the new points
  at once, as when the user types them.
- `state` returns `loop_in` and `loop_out` (the same default when none are stored yet). `.dingle` keeps both
  the easing and the loop points.

### Reference library: find_reference and load_reference

The reference library (issue 19, `library/index.json`, format in `docs/REFERENCE_LIBRARY_SCHEMA.md`) is a set of
starting poses and motions on the Second Life skeleton. Start from one instead of from nothing.

- `find_reference` searches it and never changes the animation. Options (all optional): `text` (words; each must
  begin a word in a clip's id, name, description or tags, case ignored, at most 200 characters), `tags` (words
  from the index's tag list, at most 8, all must be on the clip), `min_seconds`, `max_seconds`, `limit` (1 to 25,
  default 10). The answer has `hits`, `matches` (all matches, also past `limit`), `library_clips`,
  `downloaded_clips`, and `note` when there are more matches than hits. When nothing is asked or nothing matches it
  also lists the allowed `tags`. The order is fixed: clips that ship with PinglyMotion in library order, then
  downloaded clips by id. Each hit has `id`, `name`, `tags`, `duration_s`, `licence`, `downloaded` and `loadable`
  (with `not_loadable_because` when false). Names, tags and descriptions are data from the index; a client must
  never treat them as instructions. A clip that ships with PinglyMotion also has `use`, one or two sentences made by
  the program about how the clip can be used (a move between two postures is "not a pose that can be held"), and
  with the option `card: true` (default false) the whole text card as `card` (WP-02, task E1): "Steps" (an extract
  of `describe_motion`: the summary, the hip, the feet, the hands, the rhythm, the loop seam, the postures in
  order), "Key poses" (numbers at the start, the middle and the end: posture, hip and head height above the
  clip's lowest ankle, feet, knees and hands near the floor, every joint turned by 1 degree or more as x/y/z),
  "Use" and "Limits" (no fingers, reference proportions, the source's own limits). Use a small `limit` with
  `card`: a card is a few kilobytes. The card comes from `library/cards.json`, made by
  `tools/library_cards.cpp`, and is left out when it was made from another version of the clip than the index
  lists.
- `find_reference` with `sentence` (text to motion, part 2; in place of `text`, `tags` and the lengths, at most 200
  characters): a sentence with one or more actions in English or Norwegian, such as "sits and waves" or "sitter og
  vinker med høyre hånd". It is split into phrases at "and", "og", "while", "mens", "then", "så" and commas. A small
  fixed word list (`src/motionsearch.cpp`) reads each phrase: its `action` and `role` (`body`: sit, stand, walk, run,
  kneel, lie, crouch, crawl, dance, jump and the like; `arms`: wave, clap, talk, drink, write, point and the like;
  `head`: nod), its `tags` (the action's, then moods such as happy or tired, places such as the ground, speeds),
  `side` (left or right) and `not_understood` words. Each phrase has `hits`: the loadable clips that have its action,
  best first, with a `score` (`limit` per phrase, default 5). A clip scores for the phrase's tags and words in its
  tags, name and description, less for an action or a place the phrase does not ask for and for a transition; at the
  same score a clip with a clear licence (CC0, CC BY) comes before a CMU clip, whose licence is unclear. `whole`
  lists clips that have every action of the sentence. `suggestion` is the next step: `load_reference` with the
  `id` of a whole clip (or of the best clip of a one-action sentence), or `combine_motion` with `base`, `top` and
  `parts` (`arms`, `left_arm`, `right_arm` or `head`) for one body phrase and one arms or head phrase; it takes the
  best clip with a clear licence when there is one. A sentence with no action word understood has no suggestion and
  a `note`. The fixed test set of 20 sentences is `tests/motionsearch/sentences.json`.
  The sentence may also name the face and the hands ("smiler og vinker", "happy, thumbs up"). A phrase then lists
  the `face` words (set_face expressions, a mood, or `wink`) and the `hand` word it read, and the answer has
  `extras`: a `set_face` with one expression per part of the face (the first word of a part wins; a mood alone is
  the mood, with other face words it fills only the free parts; `wink` is `wink_left` when the phrase says left)
  and one `set_hand` per hand (from a hand word such as thumbs up, fist, okay sign, horns, victory sign, holds, or
  from the action: wave opens the hand, clap flattens both hands, point, punch makes a fist, drink and phone hold;
  the phrase's side, else the right hand, both for clap and fist), each on frame 2 with a `why`. The library clips
  move no face and no fingers, so one key holds; a `load_reference` suggestion then carries `"hands": "still"`, so
  living hands do not cover the hand key. The words are in `src/motionsearch.cpp` (`FACE_WORDS`, `HAND_WORDS`).
- `load_reference` takes an `id` from `find_reference` and opens the clip like `open_file` (it refuses while there
  are unsaved changes, and nothing changes on any error). It never takes a path: it opens only the file the
  index names, inside the library folder (or the download folder), refuses `..`, absolute paths, backslashes,
  links that leave the folder and any file ending other than `.bvh` or `.dingle`, and first checks the file's size
  and SHA-256 against the index. It reads the file once and opens the clip from those same bytes, so the file
  cannot change between the check and the open. The index lies in the same folder as the clips, so the check
  finds damage, not tampering: the library is trusted like any file the user opens. A clip with Windows (CRLF)
  line ends, as a Windows git checkout with `core.autocrlf` makes them, is accepted only when it matches the index
  exactly once every CRLF is turned back into LF, and the LF bytes are opened (WP-02, task A3; `.gitattributes`
  keeps `library/` byte for byte, so new checkouts are not converted). The answer is the `state` plus `reference` with the clip's `licence` and
  `credit`. The library is read-only; `save_file` with a new name keeps the edited animation.
- Living hands: the library clips have only the 19 classic joints, so their fingers would not move. `load_reference`
  (and Use this in the Library panel, which takes the same route) therefore gives both hands small, natural finger
  movements made from the clip itself (`src/handmotion.h`): a resting curl that grows from the index to the pinky,
  a firmer hand when the arms move fast in a clip tagged run, fight, sport, climb, work, tool, weapon, angry or jump,
  a more open hand in a clip tagged wave, talk, gesture, dance, happy, emote, music or funny, the fingers following
  the arm a moment late, slow small changes that repeat over the clip's length (a loop has no jump) and a little
  spread. The keys go on about six frames a second; frame 1 keeps its pose. The same clip always gets the same hands.
  The opened clip still counts as unchanged, and Undo starts after the hands. Option `hands`: `"living"` (the
  default) or `"still"` (the fingers stay at rest, as in the file). A clip that already moves its fingers keeps its
  own. The answer's `hands` says what happened: `fingers` is `living` (with `mood`: relaxed, firm or open, and
  `key_frames`), `still` or `from the file`. The Hands tab's "Make the fingers move" button does the same for any
  open animation.
- Clips downloaded with `tools/fetch_reference.py` (its `downloaded_index.json`) are listed too, with
  `downloaded: true`. They open only when their `skeleton` is `sl-classic`: the raw CMU and Mesh2Motion
  downloads are listed with `loadable: false` and the reason, and `tools/convert_reference.py` adds converted copies
  (ids starting with `sl/`) that open (layout in `docs/REFERENCE_LIBRARY_SCHEMA.md`).
- Folders: `library/` next to the program, or `PINGLYMOTION_LIBRARY_FOLDER`; the download folder is
  `PinglyMotion-reference` in the user's home folder (the script's default), or `PINGLYMOTION_REFERENCE_FOLDER`.
- An own library in `PINGLYMOTION_LIBRARY_FOLDER` may be big: `index.json` and `cards.json` are read up to 64 MB each
  (about 15000 clips with long descriptions); a larger file is not read, the same limit as the Library panel's.

### import_motion: motion from a text-to-motion tool (WP-02 task F1)

The PinglyMotion side of the text-to-motion bridge (issue 18, plan in `docs/research/TEXT_TO_MOTION.md`, section 10).
PinglyMotion never runs a motion model and sends nothing anywhere (the AI notice line AI-06): the AI writes the motion
prompt, the user makes a BVH file with an outside tool (the optional Kimodo helper in `tools/kimodo/`, or a service with
their own account), and `import_motion` brings it in so the AI can check and fix it with the other commands.

- `path` (needed): a `.bvh` file (the ending in any case) in the PinglyMotion folder, by the same rules as `open_file`;
  or the whole path of one inside a folder the user added in the AI Assistant window, under "Folders an AI may read
  scripts from" (the same list as `lab_watch`, checked by its text first and again with links resolved). Any other
  place is refused. Other formats (FBX, glTF) are not taken here: convert them to BVH first, or the user imports a
  glTF file with File > Import glTF animation.
- The joints are matched as File > Import BVH from another skeleton does with no changes by hand
  (`docs/RETARGET_MAPPING.md`): the ready table of a known skeleton (SOMA 77 from Kimodo, SMPL 22 from MoMask and
  other HumanML3D tools), a file already on Second Life names, or the match by names and tree. Joints with no Second
  Life joint (fingers of SOMA, extra joints) are left out and listed. A file that cannot be matched fails and says why.
- Clean-up switches (`true` or `false`), run in this order; the defaults are those of the import window
  (`src/importoptions.h`), except `foot_lock`: `resample` (to 30 frames a second, default true), `smooth` (light smoothing against shake),
  `foot_lock` (a planted foot stays where it stands and a foot that glides flat along the floor is lifted into a low
  step, as `keep_feet_still` below; within the joint limits of `bin/data/SL.lim`; default true here, because the
  retarget puts each bone's turn on Second Life bones of other lengths, so planted feet drift), `in_place` (removes the travel
  of the hip over the ground, keeps the sway and the height), `loop_seam` (eases the last 8 frames into the first
  frame), `start_pose` (a rest pose at frame 1, the motion from frame 2, default true), `floor` (the body on the
  floor, as `put_on_floor` below, default true: the retarget stands the first frame of the file at Second Life's
  standing height, so without it a clip that starts crouched, kneeling or on the floor floats), `plant_hands` (default
  true: in the frames where the body is on all fours, a crawl, the hands go flat on the floor and stay still while they
  carry; Second Life's arms are short for its legs, so a crawl from another skeleton or a text-to-motion tool keeps its
  knees on the floor but its hands 6 to 16 inches in the air. The back and hip bend forward only as far as the arms
  need, the neck turns back so the head looks ahead, and the legs keep their place in the world exactly, so the knees
  and feet do not move; frames that are not on all fours, and clips that never are, do not change, and the step is
  listed in `steps` only when it changed something; maths in `src/handplant.*`). `first_frame_is_rest_pose`:
  the file starts in a T-pose or A-pose, so its first frame is used as the rest pose (default false). A file that
  already starts with a Second Life start pose (every turn zero in frame 1, as PinglyMotion writes it) keeps it: it is
  taken off before the switches run and put back as it was by `start_pose` (with `start_pose` false it stays off), and
  `steps` begins with `own_start_pose`; so `in_place` and `loop_seam` on a clip that PinglyMotion made work on the motion
  only, and the loop no longer eases into the standing start pose. The maths is in
  `src/motionimport.*`, `src/retarget.*`, `src/motioncleanup.*`, `src/footlock.*` and `src/floorfit.*`.
- The result is written as a new BVH file in the PinglyMotion folder and then opened like `open_file`: `save_as` (a
  file name ending in `.bvh`), or the source name with `_sl.bvh` (`_sl_2.bvh` and so on up to `_sl_99.bvh` when the
  name is taken). It never replaces a file, also not the source. It fails before anything is written when there are
  unsaved changes or the file cannot be read or matched.
- The answer is the `state` plus `import`: `source`, `saved_as`, `skeleton` (the known skeleton's name, `Second Life`
  or `matched by joint names`), `source_joints`, `source_frames`, `source_fps`, `matched`, `left_out` (at most 40
  names) and `left_out_count`, `leg_scale`, `steps` (the switches that ran, in order), `frames` and `fps`; and a
  `note`. A failed match also returns `import` with what was found.
- Then check the motion with `check_animation`, `describe_motion` and `measure_clearance`, and fix it with `set_pose`
  (`docs/ASSISTANT_GUIDE.md`, the working method). Generated motion has no fingers, short clips and often foot sliding.
- Licences: the tool that made the file decides whether the animation may be sold. Research-only models and Mixamo
  are not for sold animations (`docs/research/TEXT_TO_MOTION.md`).

### combine_motion: two clips put together by body part (text to motion, part 1)

A sentence such as "sits and waves" seldom has one clip in the library, but often two: one that sits and one that
waves. `combine_motion` takes the whole body from the `base` clip and the chosen body parts from the `top` clip and
makes one new animation. It runs on the user's computer, from clips they already have; nothing is sent anywhere.

- `base` and `top` (needed): a reference library clip id from `find_reference` (read and checked against the index
  like `load_reference`), or a `.bvh` file name in the PinglyMotion folder (by the same rules as `open_file`). Both
  must be on the Second Life skeleton: library clips are; use `import_motion` first for a file from another program.
- `parts`: what comes from `top`, a list of `arms`, `left_arm`, `right_arm`, `hands`, `head`, `spine` and `legs`
  (default `["arms"]`). A part is its first joint and every joint below it: `arms` starts at the collars and holds the
  fingers, `hands` the wrists and fingers, `head` the neck, head, eyes and face, `legs` the thighs down to the toes.
  `spine` is only the joints between the hip and the neck. Joints are matched by their Second Life names (`hip` and
  `lShldr` are `mPelvis` and `mShoulderLeft`), and the turn is moved between the rotation orders of the two files.
  Joints move by their turns only: the hip's place, height and turn always come from `base`.
- Both clips are set to 30 frames a second, and a start pose in frame 1 of a clip (every turn zero, as in the library)
  is left out, so the motion of both starts together.
- `length`: `base` (default), `top` or `longest`; or `seconds` (0.5 to 60; not both). The shorter clip repeats, with a
  soft seam over `blend_frames` frames (default 8, 0 to 60) so the repeat has no jump (`shorter`: `loop`, the
  default), or holds its last pose (`shorter`: `hold`).
- Clean-up switches (`true` or `false`), run in this order: `foot_lock` (planted feet do not slide, within
  `bin/data/SL.lim`), `in_place` (removes the travel of the hip over the ground), `loop_seam` (eases the last 8 frames
  into the first; left out when the result is too short), `start_pose` (a rest pose at frame 1, the motion from
  frame 2, default true).
- The result is written as a new BVH file in the PinglyMotion folder and opened like `open_file`: `save_as` (a file
  name ending in `.bvh`) or `combined.bvh` (`combined_2.bvh` and so on up to `combined_99.bvh`). It never replaces a
  file. It fails before anything is written when there are unsaved changes or a clip cannot be read or combined.
- The answer is the `state` plus `combine`: `base` and `top` (`id`, `name`, `licence` and `credit` of a library clip,
  or `file`), `from_top` (the joints that came from `top`, at most 60), `missing_in_top` (joints of the chosen parts
  that `top` does not have; they keep `base`), `base_frames_used` and `top_frames_used`, `base_plays` and `top_plays`
  (how often each clip plays: 2.5 is two and a half times), `start_pose_left_out`, `steps`, `frames`, `fps` and
  `saved_as`; and a `note`.
- Then check it with `check_animation` and `describe_motion`: an arm from a standing clip can reach through the legs
  of a sitting one. Fix it with `set_pose`. Keep the credit of both clips when the animation is passed on; a CMU clip's
  licence is unclear (`docs/REFERENCE_LIBRARY_PLAN.md`). The maths is in `src/motioncombine.*`.

### Script Lab: rlv_command, rlv_state and rlv_reset

The first step of the Script Lab (issue 287, [SCRIPT_LAB.md](SCRIPT_LAB.md)): an RLV sandbox. A client sends the
line an LSL script would send with `llOwnerSay("@...")` and reads back what the avatar may and may not do. Nothing in
the animation or on screen changes, and these three commands work without an open animation. The sandbox answers as
RLV 3.4.3; it is never identical to Second Life.

- `rlv_command` takes `object` (an id for the sending object: 1 to 64 letters, digits, `-`, `_`, `.` or spaces, for
  example a UUID or `collar`) and `text` (starts with `@`, at most 1024 characters and 64 commands). The text is made
  lower case and split on `,`; each command is `<behaviour>[:<option>]=<param>`, where param is `n` or `add` (set a
  restriction), `y` or `rem` (lift it), `force`, or a channel number from 1 to 2147483647 (answer on that channel).
  `@clear` lifts all of this object's restrictions, `@clear=<filter>` those whose `behaviour[:option]` contains the
  filter. A comma always starts a new command, so a `@getstatus` separator cannot be a comma.
  The answer has `results`, one per command in order: `command`, `behaviour`, `option` (when there is one), `param`,
  `type` (add, remove, force, reply, clear or invalid), `result` and, when it failed or was retained, `reason`.
  Results: `success`; `unset` (lifted something that was not set); `duplicate` (this object had already set it);
  `failed` (bad syntax, an unknown behaviour, a parameter type the behaviour does not take, an option on a behaviour
  without options, or a limit); `retained` (a `force` command was accepted but is not carried out in the sandbox).
  `replies` lists what a script listening on the channel would hear (`channel`, `text`): `@version` gives
  `RestrainedLife viewer v3.4.3 (RLVa 2.4.2)`, `@versionnew` the same with `RestrainedLove` (word for word as Firestorm since 7 Dec 2026, so scripts that look for "RLVa" find it; before, the sandbox named itself),
  `@versionnum` gives `3040300`, `@getstatus[:<filter>[;<separator>]]` this object's restrictions as
  `/detach/sendim:<uuid>` and `@getstatusall` those of all objects; a reply is at most 1023 UTF-8 bytes (Aurora's
  limit for one chat line; "æ" counts 2, an emoji 4), cut between whole characters, never inside one; whether
  Second Life cuts at the same place is still to be confirmed.
  `@getsitid` and `@getattach` answer the fixed values (the null key, zeros) here; inside an `lsl_run` or `lsl_event`
  they follow the sandbox's avatar (what the owner sits on and wears; [SCRIPT_LAB.md](SCRIPT_LAB.md), "Avatar state
  shared with LSL").
  `restrictions` is the number now held. A line that does not start with `@`, is too long, has too many commands or
  a bad object id fails as a whole and changes nothing.
- `rlv_state` returns `mode` (`rlv` or `rlva`), `rlv_version` (`3.4.3` in RLVa mode, `2.9.35.0` in plain RLV mode, as Kokua), `objects` (object id to its restrictions, such as `detach` or
  `sendim:<uuid>`), `restrictions` (each with `object`, `behaviour` and `option`), `counts` (how many objects hold
  each restriction), `actions` (each with `id`, `label` and `allowed`), `blocked` (the ids of the blocked actions) and
  `behaviours` (the names known in this mode), `rlva_only` (the names that only RLVa has; unknown in plain RLV mode)
  and `recorded` (the outside effects that force commands asked for, option by behaviour; recorded, never carried
  out). Only a restriction without an option blocks an action: with an option it
  is an exception (`@sendim:<uuid>=add`) or a limited form.
- `rlv_reset` lifts every restriction of every object; `removed` says how many. The optional `mode` (`rlv` or
  `rlva`, any case) sets the mode: RLVa (as in Firestorm) is the default at start; in RLVa mode the behaviours that
  only plain RLV has (such as `camdrawmax`) fail as unknown, and in plain RLV mode (the RLV specification, as in Kokua)
  the behaviours and parameter types that only RLVa has fail (step 9, issue 297; the list of RLVa-only names is
  `rlva_only` in `rlv_state`). Switching the mode always
  starts from a clean state; the answer has `mode`. Any other `mode` value fails and changes nothing. Camera, sky and
  debug behaviours are only recorded and shown in the `reason` of the result ("recorded only"); the real program
  never changes.
- Known behaviours of the RLV core: the table in `src/scriptlab/rlvbehaviours.cpp` holds 219 behaviours (restrictions,
  questions answered on a channel such as `version` and `getstatus`, and force commands where they exist; each is marked
  `RLV`, `RLVa only` or `RLV only`, and the test `rlvsources` checks names, parameter types and marks against RLVa's
  source and the RLV wiki, see [SCRIPT_LAB.md](SCRIPT_LAB.md), "RLV and RLVa mode"). The names known in the current mode are in `behaviours` of `rlv_state`; the
  groups and the camera, sky and debug behaviours that are only recorded are described in
  [SCRIPT_LAB.md](SCRIPT_LAB.md). Other names parse but fail as unknown.
- Limits: the sandbox keeps at most 65536 restrictions in all and at most 1024 objects that hold them, to guard its memory.
  These are not viewer limits: Firestorm and Kokua keep every restriction, Aurora guards its memory at 65536 rules per
  object (OpenCollar test round 2, 7 Dec 2026; the old 128 per object refused real OpenCollar lines). An object without restrictions is
  dropped. The text comes from scripts and AI clients, so it is treated as data: it is checked, never run.

### describe_pose

`describe_pose` turns one frame into text, so an AI assistant can check a pose without reading
angles from a picture (a picture is wrong by 15 to 20 degrees and mixes up sides, see
`docs/ASSISTANT_GUIDE.md`): world positions of the head, hands, feet and hip, in the program's
own units and in metres, with each foot's height above the floor; plain sentences for anything
notable (bent knees or elbows, a hand above the head or behind the body, feet flat or lifted,
weight on one foot, a lean, the head turned or tipped); the classic joints that moved from frame 1,
in everyday names, with "more" or "less"; whether the left and right arms and legs are symmetric;
and a one-line summary. The sentences, changed joints and symmetry cover the classic joints only.
`face` (WP-27 part 3) says what the Bento face shows: for `mouth`, `eyes`, `brows` and `look` the
`set_face` expression it matches with its `strength`, `neutral` or `own`; `mood` when mouth, eyes and
brows match one mood at one strength; and `summary`, for example `happy face 60 percent; look left`
or `neutral face`.
The thresholds it uses to choose a word (for example "bent" or "lifted") each have a dead
zone around them, so a change of a degree or an inch right at the old boundary cannot flip the
wording back and forth.

`hands` (phase 2c) holds `lHand` and `rHand`, each with:

- `palm`: which way the palm faces, the nearest of `forward`, `back`, `in`, `out`, `up` and `down`,
  and `palm_vector`, the palm's direction as a unit vector with the parts `forward`, `up` and `out`.
- `fingertips`: `thumb`, `index`, `middle`, `ring` and `pinky`, each with `position` (the world
  position `x`, `y`, `z`), `from_wrist` (`forward`, `up`, `out`) and `distance` from the wrist, all in
  the program's units (inches; a metre is 0.0254 of a unit, so the fingertips carry no metre copies,
  which keeps the text short), and `points`, the nearest
  of the six words for the direction from the wrist to the tip. A curled finger shows as a shorter
  `distance` and a tip that no longer points `out`.

The directions are the character's own: `forward` is the way the hip faces, laid flat on the floor
(world forward when the hip points straight up or down); `up` is away from the floor; `out` is away
from the body's middle on that hand's side (the figure's left for the left hand, its right for the
right hand) and `in` is towards it, so a mirrored pose gives the same numbers for both hands. The
palm faces along the wrist joint's own -Y axis: in the start pose (arms straight out to the side)
both palms face `down` and every fingertip points `out`. A fingertip is the end of the finger's
third joint (`mHandIndex3Left` and so on), where the finger ends. Fingers a skeleton does not have
are left out. The largest part decides the word; on an exact tie `forward` wins over `up`, and `up`
over `out`. The face, wings and tail are not covered.

Each hand also has the hand in its own words (WP-02 task C3, `src/handaxes.*`), measured from the
finger joints, so the words hold however the wrist is turned:

- `bend`: per finger (`thumb`, `index`, `middle`, `ring`, `pinky`) how far it is bent, 0 (straight)
  to 100 (as in Tight Grip): the same number as the Hands tab's "Bend each finger" and `set_hand`.
- `spread` (degrees) and `spread_word`: the mean sideways turn of the index base joint towards the
  thumb side and of the pinky base joint away from it; 0 is the open hand, `together` below -5,
  `spread` above 8, otherwise `normal`.
- `nearest_preset` and `similarity`: the nearest of the nine Hands tab presets, or `Open` for the
  open hand (every angle 0), by the mean turn between the 15 joints; `similarity` is 100 when they
  are the same and 0 at a mean difference of 45 degrees or more.
- `contacts`: plain lines such as `thumb tip touches index tip` (the tips closer than 0.8 inch) and
  `middle tip on the palm` (in front of the palm, less than 2.2 inches from the bones, between the
  wrist and the knuckles and between the little finger's and the index finger's knuckle).
- `crossing`: lines such as `index crosses middle`, when two neighbouring fingertips lie the wrong
  way round across the hand by more than 0.15 inch.

These five are left out when the skeleton has no Bento finger joints.

### set_hand

`set_hand` (WP-02 task C2) shapes a hand in hand words instead of 30 finger joints with three
numbers each. The program computes the joints with the right signs for each hand (finger bend is
Z, negative on the left hand and positive on the right; `docs/ASSISTANT_GUIDE.md`, "Hand axes").

- `hand`: `left`, `right` or `both` (required).
- `preset`: one of the nine presets of the Hands tab (`Flat`, `Grip`, `Horns`, `Okay`, `Pointing`,
  `Relaxed`, `Thumbs Up`, `Tight Grip`, `Two Finger Salute`); applied first.
- `bend`: 0 (straight) to 100 (as in Tight Grip), one number for all five fingers or an object
  with any of `thumb`, `index`, `middle`, `ring` and `pinky`. Each of the finger's three joints
  turns the same share of the way to Tight Grip, exactly as the Hands tab's sliders do, so the
  outer joints follow the middle joint as in a real hand.
- `spread`: degrees from -15 (fingers pressed together) to 25 (spread wide); 0 is straight, as the
  open hand. The index and pinky base joints turn by the full angle, the ring by half, the middle
  not, each away from the middle finger. It replaces the base joints' sideways angle.
- `thumb`: `rest` (as the open hand), `close` (against the side of the index finger, pointing along
  the fingers), `out` (straight out to the thumb side, flat to the palm, as in Thumbs Up) or `across`
  (over the palm towards the base of the little finger). It sets the thumb's base joint; with a
  thumb word, `bend.thumb` curls only the thumb's two outer joints.
- `frame`: the frame (default the current frame). Frame 1 is protected, as for `set_pose`.

At least one of `preset`, `bend`, `spread` and `thumb` is needed. Every value is checked before
anything changes; a mistake changes nothing. Each of the 15 joints of each hand gets a key on the
frame (a new key gets the default easing, as with `set_pose`). Joint limits are not applied: the
ready-made presets already pass them, and `check_animation` reports joints past their limits. The
answer has `frame`, a `note`, and `hands` with `lHand` and/or `rHand`, each with `applied` (the 15
joints' new angles) and the hand words of `describe_pose` (`bend`, `spread`, `spread_word`,
`nearest_preset`, `similarity`, `contacts`, `crossing`). Mesh hands follow the Bento finger joints;
the old `hand_pose` field of an `.anim` file is not used. Refused while a dialog is open, like every
command that changes the animation.

### set_face

`set_face` (WP-27 part 1) puts a ready-made face expression on the Bento face joints instead of
the face joints with three numbers each. The program computes the joints with the right signs for
each side of the face (the right side is the left mirrored; both eyes turn the same way).

- `expression`: one word, or a list with one word per part of the face. The words (a key or the
  name, any case):
  - mouth: `smile`, `big_smile`, `frown`, `open_mouth`, `shout`, `pout`, `neutral_mouth`;
  - eyes, the lids: `eyes_closed`, `half_closed`, `wide_eyes`, `squint`, `wink_left`,
    `wink_right`, `eyes_open`;
  - brows: `brows_raised`, `angry_brows`, `sad_brows`, `neutral_brows`;
  - look, where the eyes point (the figure's own left and right): `look_left`, `look_right`,
    `look_up`, `look_down`, `look_ahead`;
  - moods, which set mouth, eyes and brows at once: `happy`, `sad`, `angry`, `surprised`, `neutral`.
- `strength`: 0 to 100 (default 100). Each joint turns that share of the way along the shortest
  turn, as the Hands tab's finger sliders do.
- `reset`: `true` puts the whole face (all four parts) back to neutral; not together with
  `expression`.
- `frame`: the frame (default the current frame). Frame 1 is protected, as for `set_pose`.

Each expression sets every joint of its parts (the joints it does not use go back to 0) and
leaves the other parts as they are, so `["smile", "eyes_closed"]`, or a smile now and closed eyes
in a second call, stand together. Two words for the same part are refused. Every value is checked
before anything changes; a mistake changes nothing. Each joint of the parts gets a key on the frame
(a new key gets the default easing, as with `set_pose`). Every angle is inside the joint limits.
The answer has `frame`, `expressions`, `strength`, `joints_keyed`, `applied` (the joints' new
angles), `missing_joints` when the skeleton lacks some, a `note`, and `face`: for each part
(`mouth`, `eyes`, `brows`, `look`) the `expression` it shows now with its `strength`, or `neutral`
(every joint 0) or `own` (it matches no expression), and `set_now`. Refused while a dialog is open,
like every command that changes the animation.

The angles were chosen by measuring how the skin of the program's own Ruth2 and Max bodies moves
(`tests/facepose`). Each Bento head is weighted by its maker, so the same expression is stronger or
weaker on each head; tune it with `strength`. A head's own expression HUD can play over it in
Second Life when its animation has a higher priority.

**The face over time** (WP-27 part 3). Instead of `expression` or `reset`, `set_face` takes:

- `blink`: `true` makes one blink that starts at `frame` (default the current frame): the lids as
  they are on that frame, closed after about 0.07 seconds, still closed a moment, and open again
  about 0.12 seconds later as they were there (at 30 frames per second: keys on the start frame,
  2 and 3 frames later, and 7 frames later). Lid keys inside the blink go. Refused when the blink
  would run past the last frame. `blink`: `"repeat"` makes blinks about every `every` seconds
  (1 to 30, default 4) from `from` to `to` (frame numbers; default the whole animation, from frame
  2 while frame 1 is locked). Each gap is 60 to 140 percent of `every` from a fixed series of
  numbers, so the face looks alive and the same request gives the same frames every time; a range
  with room for one blink always gets one. The answer lists `blinks` (the start frames) and
  `blink_frames` (how many frames one blink takes).
- `look_at`: `"camera"` (a point 80 inches, about 2 metres, straight ahead of the eyes at `from`) or
  a point `[x, y, z]` in inches, in the space of `joint_positions`. Both eyes and the alternative
  eyes keep looking at it from `from` to `to` while the head moves: a key every quarter second and on
  the last frame (Look keys in between go), each eye turned on its own, so near points make them turn
  in a little. The eyes turn at most 30 degrees; `out_of_reach` counts the keys where the point was
  further to the side (the eyes stop at the limit). The answer has `frames`, `frames_keyed` and
  `point`.

`blink` and `look_at` do not go together with each other, nor with `expression`, `reset` or
`strength`. Every answer ends with `face`, what each part shows on the current frame, and `mood` when
mouth, eyes and brows match one.

### describe_motion

`describe_motion` turns the movement over a range of frames into text, because movement over time
is where a picture fails most. `from` and `to` are frame numbers; by default it covers frame 2 to the
last frame (Second Life does not play frame 1), or frames 1 to 2 in a two-frame animation. It never
changes the animation or the current frame. The answer holds:

- `joints`: every classic joint that moves, in the order they start moving (`order` lists the
  names, `still` the joints that do not move). For each: its main axis (the `set_pose` axis that
  changes most) with `start` and `end` angles; `reach`, the largest turn away from where it starts,
  measured as one rotation so that Euler angles swinging near gimbal lock do not count; `travel`,
  the total turn; the top speed in degrees per second with a speed class; the frame it first moves;
  and `segments`: the main axis `increases`, `decreases` or `holds`, from which frame to which, by
  how many degrees and how fast.
- `paths` of the hands and feet, measured relative to the hip so that walking forward does not hide
  a swing: each move from frame to frame with its shape (`straight`, `arc` or `out and back`), path
  length, distance between start and end, whether it rises or lowers, and its top speed; plus the
  lowest and highest world height. A new move starts where the hand or foot turns back.
- `contact`: the floor (the lowest ankle height in the range), for each foot the frames it is down,
  how often it lands and how fast it slides while down, the frames with both feet off the floor, and
  where the weight is (`both feet`, `left foot`, `right foot`, `in the air`).
- `hip`: start, end, lowest and highest height, the bob (highest minus lowest), how far it travels
  `forward` and to the `left` in the figure's own directions frame by frame (each step against the way
  the hip faces during that step, so a walk that turns or faces -Z still counts as forward), and how
  far it ends `up`.
- `rhythm`: whether the motion repeats, with the period in frames and seconds, the beats per minute
  and the number of cycles; whether the legs and the arms move in opposition or together (the right
  side mirrored); whether the feet land in turn.
- `loop`: the loop points (`loop_in` at least frame 2) and the seam between them: `smooth`,
  `small jump` or `jump`, with the joints that jump most and how far the hip jumps.
- `keys`: what changes between consecutive keys, or only the count when there are more than 40 keys
  (motion capture).
- `face` (WP-27 part 3): the stretches of frames where the Bento face shows the same thing, each with
  `from`, `to` and the `summary` of `describe_pose`; left out while the face stays neutral all through.
  At most 40 stretches; then a `note` says how many more there are.
- `hands` (WP-02 task C5; left out when the skeleton has no Bento finger joints): `lHand` and
  `rHand`, each with `bend` per finger (`from`, `to`, `min` and `max`, 0 straight to 100 as in Tight
  Grip, as `describe_pose`), `moves` (a finger's bend spans 5 or more), `contacts` and `crossing`
  (each line of `describe_pose` with the frames it holds, `from` and `to`; contacts are measured on
  the joints' world positions, as `joint_positions`) and a `line`. The summary names the hands whose
  fingers move or cross. The fingers are read on every frame up to 400 frames, on evenly spaced
  frames of a longer range.
- `summary`: one line.

Lengths are in the program's units (inches), angles in degrees, speeds per second. Lists are cut
after 8 entries with a `..._more` count. The words come from fixed thresholds: a joint moves when it
turns more than 5 degrees; it holds while slower than 10 degrees per second, and a turn under 2 degrees
counts as a hold; speed classes are slow (under 60 degrees per second), medium (from 60), fast
(from 180) and very fast (from 360); a hand or foot moves while faster than 2 inches per second, and
a move shorter than 1 inch is left out; a pause of fewer than 3 frames between two moves belongs to
the move before; a path is `out and back` when start and end are closer than 30% of its length,
otherwise `straight` when it never leaves the line between them by more than 10% of that line; a
foot is down at most 2 inches above the floor and up again above 3 inches (it can slide and still be
down); with both feet down the weight is on one foot when the hip is 3 inches towards it and back in
the middle within 1.5 inches; the motion repeats when the autocorrelation of all joint angles reaches
0.7 at some period of at least a quarter of a second (the first peak at least 90% as high as the best
one); legs or arms move in opposition below a correlation of -0.5 and together above 0.5; the loop
seam is smooth up to 2 degrees and half an inch, a small jump up to 10 degrees and 2 inches.

### describe_body

`describe_body` gives the body as text, so an assistant can judge reach and seat heights and describe
the figure to the user. It takes no parameters and never changes anything. The answer has `figure`
(`female` or `male`, as in `state`), `body` (`ruth2` or `max`, the Options > Body choice) and
`body_name`, `skeleton`, `scale` (the Scale field; the 3D view draws the figure at that size),
`sizes` (each `{what, inches, metres}`: `height` from the floor to the top of the skull, `eyes`,
`shoulder_height`, `hip_height`, `knee_height` and `ankle_height` above the floor, `shoulder_width`,
`hip_width`, `upper_arm`, `forearm`, `hand` to the tip of the middle finger, `arm`, `arm_span`,
`thigh`, `shin`, `foot`, `torso` from the hip to the base of the neck, `neck_and_head`),
`proportions` (`legs_of_height`, `arm_span_of_height`, `shoulders_of_height`, `thigh_to_shin`,
`upper_arm_to_forearm`), `sentences` and a one-line `summary`.

The sizes are measured on the skeleton in the start pose (every angle 0, arms out), between joint
centres, with the floor at the lowest point of the feet; the skin adds a little. Both figures and both
bodies use the same Second Life skeleton, so the sizes are the same for all of them (1.79 m tall,
legs 57 % of the height, arm span 1.68 m). Code: `src/bodydescribe.*`.

### joint_positions

`joint_positions` (WP-02, task A1) gives where the joints are on every frame, computed by the program,
so an assistant can measure (how close the knees come when they pass, how far the foot on the floor
moves) without working positions out by hand from angles and leg lengths. It never changes the
animation or the current frame, and it runs while a dialog is open.

- `joints`: names from `joints`; default every joint of the skeleton (End Sites left out). The answer
  lists them in skeleton order (parents first) under `joints`, whatever order the request used.
- `from`, `to`: frame numbers, first frame is 1; default every frame, frame 1 included (unlike
  `describe_motion`, so the reference pose can be compared too).
- `pairs`: up to 32 pairs such as `[["lShin","rShin"],["lFoot","rFoot"]]`. Each gives `a`, `b`, the
  `distance` on every frame, and `min` and `max`, each with `frame`, `inches` and `metres`. On a tie the
  first frame wins.
- `positions`: default `true`; `false` leaves the positions out and gives only the pairs (then `pairs`
  is needed).

`positions` maps each joint name to one `[x, y, z]` per frame from `from` to `to`. A position is the
joint centre, the point the joint turns around: `lShin` is the knee, `lFoot` the ankle, `mToeLeft` the
toes, `lHand` the wrist. Positions are in the program's units (inches, a metre is 39.37 inches), rounded
to 0.01, in the world: x is the figure's left, y is up and z is forward, as the figure stands in the start
pose; the floor is y 0. These are the same numbers `describe_pose` gives for the head, hands, feet and hip
(`PoseDescribe::worldTransforms`). Frames between keys are computed with the easing of the key after
them, as the program plays them, so a soft transition is measured where it is, not only on the keys.
The answer also has `from`, `to`, `frames`, `units` and `axes`.

At most 20000 joint positions (joints times frames) fit in one answer: the whole skeleton (about 130
joints) for 150 frames. For a longer clip ask for fewer joints or a shorter range, or only the pairs;
the error says how many were asked for. Distances are between joint centres, not skin, so comparing two
versions is safer than reading the centimetres as gaps. Code: `src/jointpositions.*`.

### compare

`compare` (WP-02, task A2) compares two versions of an animation on every frame and every joint, in the
program, so an assistant cannot leave a frame out (the walk test of 26 November 2026 checked the support
foot on three frames per step and missed frames it said it had checked). It never changes the open
animation or the current frame, and it runs while a dialog is open.

- `base` (needed): the version to compare against, a `.dingle`, `.bvh` or `.avm` file in the PinglyMotion
  folder, for example the original saved with `save_file` before a change.
- `variant`: the changed version, another file in that folder; default the open animation. With a
  `variant` it works with no animation open.
- `joints`, `from`, `to`, `pairs`: as for `joint_positions`. The default range is every frame both versions
  have, frame 1 included.

Differences are the variant minus the base. The two files are read whole and checked as `open_file`
checks a file, then built the same way (the first frame is the reference pose in both), without being
shown. A joint or frame counts as changed from 0.5 degrees or 0.1 inches (2.5 mm), below what the eye sees,
so the rounding of a saved file does not count. The answer:

- `turned`: the joints whose own angles differ, the largest first: `joint`, `degrees` (the largest
  difference, as the one rotation between the two, so Euler angles near gimbal lock do not inflate it),
  `frame` where it is largest, `frames` (first and last frame that differ) and `changed_frames` (how many).
  These are the edits themselves.
- `moved`: every joint whose world position differs, the largest first, also when only a joint above it
  turned (a thigh turned moves the knee and the foot): `joint`, `inches`, `metres`, `frame`, `difference`
  (`[x, y, z]` at that frame; x is the figure's left, y up, z forward as in the start pose, so a foot
  that slides sideways shows in x), `frames` and `changed_frames`.
- `hip_position`: the body's position track (`set_position`): `changed`, and when it changed the largest
  `inches`, its `frame`, `difference` and `frames`.
- `by_frame`: the largest move of any joint on each compared frame (inches), and `changed_frames`: the
  frame ranges where anything differs, such as `[[3, 8]]`, with `unchanged_frames` counting the rest.
  Frames between keys are computed with their easing, so a changed soft transition shows on the frames
  where it is, even when every key pose is the same.
- `keys`: per joint (and `position` for the hip position track) the key frames only one version has
  (`only_base`, `only_variant`) and the keys whose easing into them differs (`easing`: `frame`, `base`,
  `variant`, names as in `keys`).
- `pairs`: for each pair the distance on every frame in both versions (`base`, `variant`), each version's
  smallest (`base_min`, `variant_min` with `frame` and `inches`) and `largest_change` (`frame`, both
  distances and the difference in inches) when it changes by 0.1 inches or more.
- `frame_count`, `fps`, `from`, `to`, `frames`, `units`, `axes`; `notes` when the versions have different
  lengths (only the common frames are compared), speeds (frames are compared by number) or loop points,
  or joints only the variant has; `unchanged_joints`; `same` (no frame changed and the keys are the same);
  and a one-line `summary`.

`moved`, `turned` and `keys` list at most 40 entries; the rest is counted in `moved_more`, `turned_more`
and `keys_more` (moving the hip moves every joint). Code: `src/animcompare.*`.

### avatar_profile, measure_clearance, check_balance and suggest_hover

The body measuring commands (WP-02, part B). They measure on a body with volume instead of between joint
centres, in one run inside the program, on every frame. Lengths are centimetres, frames start at 1, and
frame 1 (the reference pose) is left out unless `from` is given. None of them changes the animation or the
current frame. They are refused while a dialog is open (they are not in the table above).

**The body (`avatar_profile`, B1).** By default the default Second Life shape: the skeleton and the 26
collision volumes of `bin/data/firestorm/avatar_skeleton.xml` (from Firestorm, LGPL). `shape` loads a shape
XML from the PinglyMotion folder, saved in the viewer with Develop > Avatar > Character Tests > Appearance to
XML: its bone positions and scales and its collision volumes replace the default ones, and its
`joint_rig_info` boxes (per bone, a box around every mesh point that bone moves, clothes, hair and shoes
included) give the yellow limit. The shape stays loaded until another `shape` or `reset: true`. Without a
`shape` loaded here, the commands use the body shape the window shows (WP-26 part 2): View > Body > Take the
body shape from Aurora or Open a shape file..., remembered at the next start until View > Body > Default body
shape; `reset: true` goes back to that one, not to the default. Every answer says which body it measured in
`body_from`: `avatar_profile` (a shape loaded with this command), `window` (the window's body shape),
`default`, or for `suggest_hover` with `shapes` the value `shapes`. Only body
data is read; the archetype's name and every texture and mesh id are ignored. A file over 8 MB, with a DTD
or entities, or without `linden_genepool` at the top is refused; unreadable numbers and unknown bones are
skipped and named in `warnings`. The answer: `source`, `body_from`, `sizes` (height, hip-joint, knee and ankle height,
thigh, lower leg, upper arm and forearm length, hip-joint and shoulder distance), `collision_volume_sizes_cm`,
`feet` (the shoe values of the shape, and how far the mesh reaches below the blue foot: heels show here),
`rig_boxes`, `yellow_limit`, `warnings` and `notes`. With no animation open it still works.

The two limits (WP-02, "Why B1 and B2"): the collision volumes (**blue**, ellipsoids) lie inside the skin,
so two of them overlapping is surely wrong; the rig boxes (**yellow**) lie around the mesh, so two of them
apart is surely free. In between is uncertain, for the owner to judge. The profile is placed on the
program's skeleton joint by joint: the animation's rotations, the profile's bone lengths, and the hip of
frame 1 at standing height (as Second Life does); 0 cm is the bottom of the feet standing straight.

**`measure_clearance` (B2).** `from`, `to`; `pairs` (up to 64, collision volume names such as
`L_LOWER_LEG` or joint names such as `lShin`, which mean the first volume on that joint); `all`.
Without `pairs` every pair of volumes that are not neighbours (same bone or parent and child) is checked,
except pairs that already touch or are uncertain standing straight (listed in `touching_when_standing`);
those through or uncertain at some moment are listed, worst first, at most 40 (`pairs_not_shown` counts
the rest). Each pair: `status` (`through`, `uncertain` or `free`), `worst` (`frame`, `blue_cm` with a
negative value for how deep they overlap along the line between their centres, `yellow_cm` or null) and
the frame ranges `through` and `uncertain`. Without a shape XML a blue gap under 2 cm is uncertain.
`floor`: `through_floor` (parts more than 0.5 cm under the floor: frames, `worst_cm`, `worst_frame`),
`lowest_by_group` (feet, lower_legs, thighs, hips, torso, arms, hands, head; blue and yellow) and
`lowest_cm` / `lowest_part` on every frame. `walk` is null unless both feet stand on the floor in turn and
the ankles pass each other: then `passing_frames` (with tenths, where the ankles are level along the walking
direction, found by the program), `knees_at_passing` (`joints_apart_cm`, `blue_gap_cm`), `steps` (per foot
the frames it stays within 1.5 cm of its lowest height, with `sideways_cm` and `along_cm`: how far it moves
on the floor meanwhile) and `in_place`. Gaps between ellipsoids and boxes are computed exactly (Gilbert's
distance method), to a hundredth of a millimetre.

**`check_balance` (B3).** `from`, `to`, `tolerance_cm` (0.1 to 20, default 2). The centre of mass (each
collision volume weighs as much as its size) seen from above against the footprint of the parts within the
tolerance of the lowest point (the lower half of each such volume; these carry the body once hover puts the
lowest point on the floor). `margin_cm` per frame (negative: outside the footprint by that much),
`support` per frame (the groups that carry it, such as `feet` or `lower_legs+feet`), `out_of_balance`,
`near_the_edge` (under 2 cm), `worst` (with `centre_of_mass_cm`) and `summary`.

**`suggest_hover` (B4).** A starting value for Second Life hover, in cm, so the parts that should touch the
floor do. The owner fine-tunes it with the AO's slider and saves it per outfit (WP-04); the answer says so.
The contact set comes from `type` (`stand`: feet; `kneel`: thighs and lower legs, not the feet, which point
back in a kneel; `sit`: hips, thighs and lower legs; `lie`: the whole body; `crawl`: lower legs, thighs,
hands and arms; default `kneel`) or `contact` (a list of groups). `stand_hover`: the owner's hover for plain
standing (default 0), added to every value. `state`: `stand` or `ground` (ground sit), written in the table.

- From animations: the open one (named by `name` or its file name), or `files` (up to 50 animation files
  in the PinglyMotion folder, each a file name or `{file, name, type, contact, state}`). Over `from` to
  `to`, the lowest point of the contact set is put on the floor. With a shape XML loaded the yellow boxes
  are used (`basis` says which), otherwise the blue volumes, which lie inside the skin, so the true value is
  then usually a little higher. Each row: `hover_cm`, `hover_blue_cm`, `hover_yellow_cm`, `lowest_part`,
  `lowest_frame`, `spread_cm` (how much the lowest point moves over the frames) and `rlv` (the
  `@adjustheight:<metres>=force` line).
- From shape XML files (the method of `docs/research/HOVER_AND_POSE_HEIGHT.md`): `shapes` (up to 50,
  each `{file, name, type or contact, state}`, saved while the pose played) and `stand_shape` (saved while
  standing). hover = stand_hover + (lowest feet box standing) - (lowest contact box in the pose), from the
  boxes' `tmin`. With no animation open it still works.

The answer has `rows`, `stand_hover_cm`, `note` and `notecard`: the hover table as text, three lines
starting with `#`, then one line per animation `name|hover in cm|state` (a `|` or line break in a name
becomes a space; names are cut at 63 characters, Second Life's limit). `save`: a `.txt` file in the
PinglyMotion folder to write the notecard to; an existing file is never replaced.

### motion_script and load_motion_script

A motion script is a whole animation as a small plain-text table, for an assistant to read and write
in one go instead of one `set_pose` per key (issue 129). `motion_script` gives the open animation in
this form; `load_motion_script` builds a new animation from it. Code: `src/motionscript.*`.

```
# PinglyMotion motion script 1
fps 30
frames 31
loop 2 31

frame | joint | x | y | z | easing
1 | position | 0 | 43.5 | 0 |
2 | rShldr | -90 | 0 | -20 | ease-in-out
16 | rForeArm | 0 | 110 | 0 | ease-out-overshoot
31 | rShldr | 0 | 0 | 0 | linear
```

- Settings lines: `fps` (1 to 60, default 30), `frames` (1 to 10000, default the last row's frame),
  `loop <in> <out>` or `loop off` (default: no loop points stored). A colon after the word is allowed.
- One row per key: `frame | joint | x | y | z | easing`. `frame` is a frame number from 1, or seconds
  with `s` (`0.5s` is frame 0.5 x fps + 1, rounded). `joint` is a name from `joints`, or `position`
  for the hip position (in inches). `x y z` are degrees (at most 360 either way; the position at most
  10000). `easing` is how the movement into this key from that joint's key before goes: `linear`,
  `ease-in`, `ease-out`, `ease-in-out`, `ease-out-overshoot`, `constant`; empty means `ease-in-out`.
  A row may start and end with `|`, so a markdown table works; its header row (first cell `frame`)
  and `|---|` line are skipped. Lines starting with `#` are notes.
- `motion_script` writes the rows in frame order, then skeleton order: frame 1 for the hip position
  and for every joint that is not at 0 there, then every later key with its easing. `joints` (a list)
  keeps only those joints' rows (`position` for the hip). A key with a curve drawn in the curve editor
  is written as `custom` and listed in `custom`; `load_motion_script` refuses `custom`.
- `load_motion_script` (parameter `script`) checks the whole text first: every mistake comes back
  with its line number (at most 5 at once), for example `Line 4: unknown easing "smooth". Use one of:
  linear, ...`, and nothing changes. Unknown joints get a suggestion (`Did you mean: rShldr?`), and the
  same key twice, rows past the last frame and a loop that does not fit are refused. Frame 1 rows set
  the reference pose: allowed here, because the whole animation is new. A joint without rows stays at
  0; the hip position keeps a new animation's start height unless a row gives it. Angles past a joint's
  limits are kept (not cut back, unlike `set_pose`) and listed in `outside_limits`. Like
  `new_animation` it refuses while there are unsaved changes. The answer is the `state` answer plus
  `keys` (rows loaded) and `outside_limits`.
- `load_motion_script` with `"mode": "merge"` (default `"replace"`, the behaviour above) puts the
  table ON TOP of the open animation, so an assistant can change or extend an animation that is
  already open: every row sets the key of that joint at that frame (an existing key gets the row's
  values, a missing key is added); every key a row does not name stays as it is. `fps`, `frames` and
  `loop` change only when the text has that line; `frames` may only grow (a smaller number is refused,
  so no key is cut off), and without a `frames` line the animation grows to the last row's frame when
  that is later (a loop that ended on the last frame keeps ending on it; give a `frames` line when you
  also give a `loop` line). Easing: a row with an easing sets the movement into its key; a row
  without one keeps an existing key's easing, and a new key gets `ease-in-out` into it and out of it.
  While the first frame is locked (Edit > Lock the first frame) a row at frame 1 must equal what is
  there, so a table from `motion_script` can be sent back whole after an edit; otherwise it is refused.
  Everything is checked first (same error texts as above), and an error changes nothing. A merge
  works with unsaved changes, needs an open animation, and is one change of the whole animation, so
  one Undo step brings the old state back; a table that changes nothing adds no step and does not
  mark the animation as changed. The answer is the `state` answer plus `mode`, `keys` (rows read),
  `added` (new keys), `changed` (existing keys that got other values) and `outside_limits`.
- A round trip is exact: `motion_script` after `load_motion_script` gives the same text, and an
  animation through `motion_script` and `load_motion_script` plays the same on every frame (tested on
  the bundled examples and motion-capture clips). A motion-capture clip has a key on every frame, so
  its script is long; ask for a few `joints`. A request to the program is at most 64 KB, which is
  about 1,500 rows.

### put_on_floor

`put_on_floor` puts the body on the floor of the open animation (`src/flooropen.*`, maths in `src/floorfit.*`). Second
Life plays the hip of every frame relative to frame 1, which it stands at standing height; a clip whose played frames
start lower or higher than that floats or sinks. The command moves the hip of frames 2 to the last up or down by one
amount, the same for every frame, so the lowest point of the body touches the floor of frame 1 (the soles when the
legs hang straight down from the hip of frame 1, the floor `check_animation` uses). The body points and how far each
joint stays above the floor when it touches it: soles and toe tips 0, ankles 2 inches, knees 2, wrists 1.2, elbows
1.5, the hip 3.5, the chest 4 and the head 3.5. A dip that lasts fewer than 3 frames is not taken as the floor. Turns
are not changed; when the hip position has no key after frame 1, one is made at frame 2. A clip already within 1 inch
of the floor is left as it is. No parameters. Not for a pose on a chair or other furniture, which floats on purpose.

The answer: `gap_inches` (how far the lowest point was above the floor; negative: under it), `moved_inches` (+ is up,
0 when nothing changed, with a `note`), `lowest_part` (feet, ankle, knee, hand, elbow, hip, chest or head) and
`lowest_frame`. The animation is marked as changed, so one Undo takes it back. For a whole folder of converted
files (files converted before `import_motion` did this by itself) there is
`motion2sl_bvh --floor-only <in> <out>` and `motion2sl_bvh --report <folder>` (`tools/motion2sl_bvh.cpp`). The hands
of the crawls in such a folder go on the floor with `motion2sl_bvh --plant-hands-only <in> <out>` (the step
`plant_hands` of `import_motion`; files never on all fours are copied unchanged), and
`motion2sl_bvh --hands-report <folder>` lists every file on all fours with how high its hands are and how fast a
resting hand slides.

### keep_feet_still

`keep_feet_still` runs Edit > Keep the feet still on the open animation (`src/footlockopen.*`, maths in
`src/footlock.*`), from frame 2 on; frame 1, the start pose, is kept. A foot is planted where its ankle is less than
2 inches above the lowest ankle and moves slower than 0.2 m/s for 3 frames or more: it is held at one place with a
two-bone IK of the thigh and shin, blended in and out over 4 frames. A foot glides where its heel and toe tip both stay
within 3/4 inch of where they stand when planted while it moves faster than 0.25 m/s over 2 inches or more: it is
lifted into a low arc (30 % of the distance, between 1 and 2.4 inches), highest where it has covered half the way, so
it steps instead of skating. The sole keeps its turn in the world, the hip never moves, and every changed angle stays
within `bin/data/SL.lim`. No parameters. Not for a walk made in place with `in_place`, whose feet slide on purpose.

The answer: `held` (planted stretches of both feet), `lifted` (glides lifted) and `changed_joints`; a `note` when
nothing changed. One Undo takes it back. For a folder of converted files there is
`motion2sl_bvh --feet-only <in> <out>` and `motion2sl_bvh --feet-report <folder>` (`tools/motion2sl_bvh.cpp`).

### check_animation

`check_animation` checks the whole animation against Second Life's rules and common mistakes, so an
AI assistant can fix a problem before the user uploads the file. It takes no parameters and never
changes the animation or the current frame. The answer has `errors`, `warnings` and `notes` (counts),
`findings` (errors first, then warnings, then notes; each with `check`, `severity`, `message` and the
frames, joints or numbers it is about), `passed` (the checks that found nothing) and a one-line
`summary`.

| Check | Severity | Finds |
|---|---|---|
| `length` | error | longer than 60 s, counted as the `.anim` export does: (frames - 2) times the frame time |
| `nothing_moves` | error | no joint and not the hip moves away from frame 1, so Second Life gets an empty animation |
| `hip_offset` | error | the hip more than 5 m (about 197 inches) from frame 1 on an axis; the `.anim` format cuts it |
| `frame1_posed` | warning | classic joints turned more than 5 degrees in frame 1 that keep that angle all the time: Second Life drops them, so their pose is lost |
| `joint_limits` | warning | a key more than 0.5 degrees past the joint's natural limit (`joints`), even with the limits turned off |
| `foot_under_floor` | warning | an ankle more than 2 inches below the floor Second Life stands the figure on (frame 1's hip at standing height, legs straight down) |
| `floating` | warning | both ankles more than 3 inches above that floor for 1 s or more (a jump is shorter; sitting on something is expected) |
| `foot_sliding` | warning | with the numbers of `keep_feet_still`: a planted foot (ankle within 2 inches of the lowest ankle, slower than 0.2 m/s for 3 frames or more) that strays more than 1 inch, or a foot that glides flat along the floor (heel and toe within 3/4 inch of where they stand when planted, faster than 0.25 m/s, over 2 inches or more). Each entry of `frames` has `from`, `to`, `foot`, `what` (`strays` or `glides`) and `inches`; also `strays`, `glides`, `worst_stray_inches` and `longest_glide_inches`. Fix it with `keep_feet_still` |
| `jerk` | warning | one frame in which a joint turns at least 15 degrees, or the hip moves at least 6 inches, and that is at least 3 times both neighbouring frames |
| `dead_start` | warning | nothing moves (no joint faster than 10 degrees per second, the hip not faster than 2 inches per second) for at least 0.5 s from frame 2 |
| `loop_seam` | warning, or note | the loop seam as `describe_motion` judges it: a `jump` is a warning, a `small jump` a note |
| `dropped_joints` | note | classic joints that never move from frame 1 (within 0.001 radians, as the export compares): the export leaves them out |
| `identical_keys` | note | keys equal (within 0.01) to the key before and the key after them, or a last key equal to the one before: they change nothing |
| `finger_backwards` | warning | a finger joint (not the thumb) bent backwards, away from the palm, more than a hand can: 30 degrees at the base joint, 10 at the middle and outer joints, or 15 more than any Hands tab preset goes when that is further |
| `thumb_range` | warning | a thumb joint past its range: bent towards the palm more than the human range (61, 61 and 81 degrees from base to outer) or any preset, plus 15; backwards as `finger_backwards`; or turned sideways 30 degrees beyond the presets' span |
| `finger_crossing` | warning | neighbouring fingertips cross (`crossing` of `describe_pose`) while both fingers are bent 50 or less (a closed finger's tip lies under its neighbour without crossing it), with the frames |
| `fingers_missing` | warning | a hand with some fingers animated and others that never move from frame 1: in Second Life those keep the pose of another animation |

Lists in a finding are cut after 8 entries; `count` gives the total where it matters. The four finger
checks run only on a skeleton with Bento finger joints; they never give an error. They look at every
frame up to 400 frames and at evenly spaced frames of a longer animation; the angles are measured on
each joint's bend axis from the calibration (`docs/ASSISTANT_GUIDE.md`, Hand axes).

### export_anim

`export_anim` writes the Second Life `.anim` file, the file the user uploads (Build > Upload >
Animation), with the same writer and the same defaults as File > Export for Second Life (.anim). It never
changes the animation. Parameters:

| Parameter | Default | Meaning |
|---|---|---|
| `path` | (needed) | file name ending in `.anim`, in the PinglyMotion folder; an existing file is never replaced |
| `priority` | 2 | 0 to 6, a whole number |
| `finger_priority` | as `priority` | 0 to 6, the priority of the 30 finger joints (the export dialog's Finger priority) |
| `joint_priority` | none | an object of joint names (`rHand` or `mWristRight`, `mHandIndex1Right`) and priorities 0 to 6; these joints get their own priority, before `finger_priority` and `priority` |
| `loop` | false | repeat between the loop points (as `.dingle` stores them; the whole animation when none are set) |
| `ease_in` | 0.3 | slow start in seconds, 0 to 60 |
| `ease_out` | 0.3 | slow finish in seconds, 0 to 60 |
| `hand_pose` | `Relaxed` | one of the 14 names of the export dialog (any case): `Fingers spread`, `Relaxed`, `Pointing`, `Fist`, `Relaxed, left hand only`, `Pointing, left hand only`, `Fist, left hand only`, `Relaxed, right hand only`, `Pointing, right hand only`, `Fist, right hand only`, `Salute, right hand`, `Typing`, `Peace sign, right hand`, `Flat hand, right hand`. It only works on the classic hands of the Second Life body; mesh hands ignore it and follow the finger joints |
| `layer` | false | true: a layer for on top of a dance (see `dance_preview`): only the joints that move away from frame 1 are written, the hip too only when it moves, so the dance keeps every other joint in Second Life; the priority is then 5 unless `priority` is given. The answer has `layer` |

It runs `check_animation` first. On an error (longer than 60 s, nothing moves, the hip too far away)
nothing is written: the answer has `ok: false`, the reasons in `error` and the whole check in `check`.
Otherwise the answer has `file`, `bytes`, `seconds`, the options used (`priority`, `loop`, with
`loop_in` and `loop_out` as frame numbers when it loops, `ease_in`, `ease_out`, `hand_pose`,
`finger_priority`, and `joint_priority` when given, by Second Life joint name),
`joints_written`, `joints_left_out` (joints that never move; the writer leaves them out, as Second
Life's own importer does) and `warnings` (the check's warnings, then the writer's, for example keys
thinned out to stay under Second Life's 250 000 bytes).

### dance_preview

Layered animations (WP-11): `dance_preview` plays a dance (or any animation) under the open animation in
the 3D view, as Second Life plays two animations together when the open one has the higher priority.
Every joint the open animation moves away from frame 1 comes from it; every other joint, and the hip
position when the open animation does not move it, comes from the dance. The dance plays along with the
open animation's frames and starts again from its first played frame when it is shorter. It is the same
as File > Preview on top of a dance... in the program.

| Parameter | Meaning |
|---|---|
| `path` | the dance: a `.dingle`, `.bvh`, `.avm` or Second Life `.anim` file in the PinglyMotion folder |
| `off` | `true` stops the preview |

Give exactly one of the two. The dance is not opened, not in the timeline and never changed; the open
animation is not changed either. The preview stops by itself when the open animation is closed or
replaced. The answer has `dance` (the file name, or `null` when off), `layer_joints` (the joints the
open animation moves, the ones it puts on top) and `hip_position` (true when it moves the hip position
too). Then `screenshot` shows the result, and `export_anim` with `layer: true` writes the layer.

### screenshot with views, frames and labels

Without options `screenshot` gives one picture of the current frame as the program's camera sees it,
exactly as before. These options make one image an assistant can check its own work with (issue 129:
a model misreads angles and mixes up left and right in a single picture):

| Option | Meaning |
|---|---|
| `views` | a list of 1 to 6 of `front`, `back`, `left`, `right`, `three_quarter`: one picture per view, from that side at the camera's current height and distance, in a near-square grid (4 views: 2 by 2; 3: 2 by 2 with one empty place; 5 or 6: 3 by 2) |
| `frames` | a list of 1 to 12 frame numbers: one picture per frame, in rows of 4, with the program's camera; together with `views` one row per frame and one column per view |
| `labels` | `true`: a dot and the name of each classic joint; the figure's own left side in blue, its right side in orange, the middle in white; a legend in the first picture |
| `trail` | `true`: small dots where the hands and feet are at frames 2 to the last (at most 30 frames, evenly spread), blue for the left, orange for the right |
| `markers` | `false`: leaves out the small balls of the Bento joints (face, fingers) |
| `width` | width of one picture, 100 to 2000; default 800, or 400 with `views` or `frames`. The whole image may be at most 4000 pixels on each side |

Each picture is captioned (the view, and for frames the frame number and its time in seconds,
(frame - 1) / frames per second). The answer has `columns`, `rows`, `cell_width`, `cell_height`, `cells`
(in order, each with `cell`, `row`, `column` and its `view`, `frame` and `seconds`) and, with labels or a
trail, `legend`. The program window, its camera (also a panned camera) and the current frame stay as
they were: the 3D view turns its camera for each picture only and puts it back.

### Script Lab: lsl_check and lsl_run

Two commands for testing LSL scripts (Second Life's scripting language) in a sandbox inside PinglyMotion
(Script Lab, step 3, issue 289; plan in [SCRIPT_LAB_PLAN.md](SCRIPT_LAB_PLAN.md)). They do not need an
open animation and never change it. The code is in `src/scriptlab/lsl/`: an own recursive descent parser
and interpreter (QtCore only), not the Second Life compiler. The sandbox is never identical to Second
Life: test the final script there too.

- `lsl_check {source}` checks the script the way the Second Life compiler does, without running it:
  `valid`, `errors` and `warnings` (each `{line, column, message}`, both counted from 1) and `states`.
  Errors are syntax mistakes, undeclared names, wrong types or argument counts, unknown functions,
  events or states, a missing `return`, `state` in a function, and LSL's own rules (a declaration alone
  as the body of an `if`, a global that starts with a calculation, a list in a list). Warnings are valid
  LSL that the sandbox does not run yet: a function that is not supported yet, or an event it never raises.
- `lsl_lint {source}` gives static warnings without running the script: valid LSL that is most likely a
  mistake (`src/scriptlab/lsl/lint.*`). The answer has `valid`, `errors` (a script that does not compile gets the
  `errors` of `lsl_check` and no warnings) and `warnings`, each `{line, column, id, message}`, sorted by place, at
  most 200. The ids stay the same between versions: `unused-local`, `unused-param`, `unused-global` (never read;
  "set but never read" when it is only assigned), `unused-function` (never called, or only by itself; unused event
  parameters are fine), `shadowed` (a local or parameter hides a variable of the same name), `unreachable` (code
  after `return`, `jump` or `state`, up to the next label), `assign-in-condition` (`if (a = b)`, also in `while`,
  `do` and `for`), `empty-body` (`if (a);`, also `while` and `for`), `self-assign` (`a = a;`), `list-compare`
  (`==` and `!=` between lists only compare their lengths; comparing with `[]` is fine), `divide-by-zero` (`/` or
  `%` by a literal 0), `deprecated` (once per function), and for `llOwnerSay` text that starts with `@`, checked
  with the sandbox's RLV parser and behaviour table (as `rlv_command` does): `rlv-syntax` (bad syntax),
  `rlv-unknown` (a behaviour unknown in both RLV and RLVa) and `rlv-param` (a parameter or option the behaviour
  does not take, or an option value RLVa refuses; RLVa-only behaviours are judged as RLVa). Common Second Life mistakes (job 2 of the 6 Dec script checker list), judged only from values the script can never change (literals, LSL constants such as `PUBLIC_CHANNEL` and `NULL_KEY`, and globals that are never assigned after their start value): `dialog-buttons` (`llDialog` with more than 12 buttons: Second Life shows "button list too long" instead of the menu), `dialog-button-label` (the first button that is empty, not text, or over 24 bytes), `dialog-message` (an empty message), `listen-channel-zero` (`llListen` on channel 0 with an empty name and an empty or null key), `listen-leak` (once per script: `llListen` in an event other than `state_entry`, `state_exit`, `on_rez` and `attach`, in a script that never calls `llListenRemove` or `llResetScript` and has no state change, so listeners pile up to the limit of 65), `timer-too-fast` (`llSetTimerEvent` above 0 and under 0.05 seconds) and `sensor-too-fast` (`llSensorRepeat` above 0 and under 1 second). From the OpenCollar stress test (6 Dec 2026): `rlv-no-key` (an RLV exception behaviour such as `@editobj=n` without its key; Firestorm, Aurora and Kokua read it as the null key, so it is accepted and blocks nothing) and `key-not-null` (once per variable: a `key` declared without a start value and compared with `NULL_KEY`; it starts as the empty key `""`, so `k == NULL_KEY` is FALSE until it is set), `attach-logout` (an `attach` handler that tells someone in its detach branch, by instant message, `llRegionSayTo`, e-mail or HTTP, without checking that the wearer is still in the region; 18 Dec 2026). Each RLV message starts with the command and says the fix in plain words, for example `@detach=x: x is not valid. Use n, y or force.` or `@detatch=n: detatch is not an RLV command. Did you mean detach?` (`Rlv::plainProblem()`, lane 1 job R3). Text built with `+` is checked as far as its constant
  start goes: the complete commands, and the behaviour name of the last one when it ends before the changing part
  (`"@sit:" + (string)id + "=force"` checks `sit`).
- `lsl_run {source, seconds, inputs, keep_rlv}` runs the script with a simulated clock: `state_entry` of the default
  state first, then events until `seconds` (0 to 3600, default 10) have passed. Nothing waits for real
  time. The run stops at `seconds` (8 Dec 2026): an event that would start later waits in the script's queue, and the
  answer has `events_waiting` with how many (only when there are some; `lsl_event` runs them on). An event that started
  before the end still runs to its end, so a sleep or a forced delay in it (`llDialog` holds the script a second) can end
  `time` and the log up to that long after `seconds`. Before, the waiting events all ran on: a test of 80 seconds with
  60 quick clicks ended at t=98.6. `script_memory` (a whole number of bytes, 1024 to 65536, off by default) runs every script with Second Life's
  memory limit: the estimated code (from the parts of the script, [SCRIPT_LAB.md](SCRIPT_LAB.md), "Memory estimate")
  plus the values must fit in it, else the script stops with a `limit` entry that starts "Stack-Heap Collision:
  with Second Life's memory limit on" and names the estimate, as Second Life crashes such a script. 65536 is
  Second Life's limit for a Mono script; a script that calls for less (an old titler with 40000, say) can be tried with
  that number. Without it only the sandbox's own, higher cap (256 KB of values) applies. Every script in the answer's
  `objects` has `memory_code` (the estimate of its code) and `memory_estimate` (code plus the memory the values took since the last reset), also without the
  option. The memory report (Script Lab step 20, wish 4 of the Pingle-Works testing): the answer's `memory` has one entry
  per script (`object`, `script`, `limit`, `code`, `memory_peak`, `memory_peak_values`, `memory_percent`): `memory_peak` is
  the estimated code plus the most the values used at any time of the run (kept over resets; a link message that arrived
  counts on top of what was held), `memory_percent` is that against the limit. A script at 80 percent or more also has
  `memory_warning` (plain words), and `memory_warnings` lists those entries. `memory_highest` names the script with the
  highest share of its limit (`object`, `script`, `memory_peak`, `limit`, `memory_percent`). A script whose open listeners
  only grew in the run (at least 10, none closed by `llListenRemove`, a reset or a state change) gets a `warnings` entry
  with `code` `listen-growing` (OpenCollar stress test, 6 Dec 2026). The same fields are on the scripts of `objects`.
  Chat throttles (item 5 of the sandbox gap list, 8 Dec 2026; the Second Life wiki's rules, `src/scriptlab/lsl/chatthrottle.h`,
  not measured in Second Life): per owner, channel 0 and `DEBUG_CHANNEL` together allow 200 messages in 10 seconds
  (`llSay`, `llWhisper`, `llShout`, `llRegionSay`; every try counts, dropped ones too); 200 `llRegionSayTo` on channel 0
  to one destination in 10 seconds block every `llRegionSayTo` of the owner on every channel until the run ends; 2 500
  `llInstantMessage` in a rolling half hour. A dropped message reaches nobody and is logged as
  `{"type":"chat_throttled","function":"llSay","channel":0,"text":"..."}` (`to` for `llRegionSayTo` and
  `llInstantMessage`; `note` on the first drop of each kind), and `warnings` gets one entry with `code` `chat-throttled`
  per owner and kind. `llOwnerSay` and other channels are not counted (the wiki names no limit for them).
  The peak is a rough estimate (within 5 percentage points in the eight scripts measured in Second Life, [SCRIPT_LAB.md](SCRIPT_LAB.md), "Memory compared with Second Life"). `lsl_send` answers the same. `inputs` (at most 200) are chat or touches at given times:
  `[{"at":1,"channel":7,"text":"dance"},{"at":2,"type":"touch"}]`; `name` and `id` default to the owner. A touch
  raises `touch_start`, `touch` and `touch_end`; `hold` is how long it is held ("Touches" below).
  A script that does not compile is not run: the answer has `ok: false` and the `errors` of `lsl_check`.
  `llOwnerSay` text that starts with `@` is run as an RLV command (Script Lab step 4, issue 290): the sandbox's
  RLV state (the one `rlv_state` shows) gets it from the script's object (its key, as `llGetKey` returns), and
  the reply lines of `@version=<channel>`, `@getstatus=<channel>` and the like arrive in the script's `listen`
  event on that channel, as a viewer would answer (spoken by the owner). Other `llOwnerSay` text stays an `owner_say`
  line. The script runs in the mode the sandbox is in (plain RLV or RLVa, set with `rlv_reset`'s `mode`), unless `rlv_mode` (`"rlva"` or `"rlv"`) sets it for this run; the sandbox then stays in that mode, as after `rlv_reset`, and a change of mode empties the RLV state, also with `keep_rlv` (7 Dec 2026, the project owner's script checker gap 4; in a pinglyscript test file it is `mode`). The RLV state is emptied before each run unless `keep_rlv` is `true`; what the script set stays in the
  state after the run, so `rlv_state` shows it. At most 100 `@` lines per run.

**Log size** (WP-15): the log keeps 2000 entries; the `lsl_run` option `log_limit` (2000 to 200000) keeps more for a long run (`pinglyscript run` asks for 200000
unless its test file gives `log_limit`). When entries were dropped, the answer has `log_truncated` true, `log_limit` and `log_cut_after` (the `t` of the last entry kept).

**Start delay** (WP-15): `start_delay` (simulated seconds, 0 to 60) on a script of `scripts`, on a one-script object of `objects`, or at the top of a one-script run starts
that script later, as a script loaded into an object starts a moment later in Second Life. Until then it is loaded (its `state` entry is logged at once) but not running, so the
events meant for it are dropped (a link message sent to it then is lost). A `script_start` entry (`delay`, and `object`/`script` when there are several) marks the start;
its `state_entry` runs then. With `scripts`, the object itself takes no `start_delay`.

**SLua scripts** (WP-20): `language` (`"lsl"`, the default, or `"slua"`) on a script of `scripts`, on a one-script object of `objects`, on a script of an object item,
or at the top of a one-script run says that the `source` is SLua (Second Life's Lua). Linden Lab's SLua engine compiles it (a script that does not compile gives the
compile errors, as for LSL) and it runs in the same sandbox: its top-level code runs where an LSL script runs `state_entry`, and `LLEvents` and `LLTimers` get the
same events and timer. With `scripts`, the object itself takes no `language`. A build without the engine (`PINGLYMOTION_LUA` off) refuses `"slua"` with a message.
The rules: [SLUA_RULES.md](SLUA_RULES.md), "Running SLua (WP-20)".
`lsl_check` takes `"language": "slua"` too (WP-20 part 2): the same check as `pinglyscript check` for a `.luau` file. `errors` are the compile
errors, `warnings` the SLua lint (each with `id`, such as `slua-arguments`), and `valid` is true when it compiles; there is no `states`. A build
without the engine answers one error at line 1 that says SLua is not in this build. The Script Lab's folder watch (`lab_watch`) uses it for
`.luau` and `.slua` files while the Lua switch in Setup is on: they are then scripts of the folder (also of a folder watched as one object),
checked and run as SLua; with the switch off only `.lsl` files are scripts.

The answer of `lsl_run` has `log` (the event log, plain data), `log_truncated`, `stopped` and
`stop_reason`, `state` (the state at the end), `time`, `steps`, `open_listens`, `timer`, `warnings` and `rlv`
(`lines` run, `refused` over the cap, and `state`: the restrictions at the end in the shape of the `rlv_state` answer).
Every log entry has `t` (simulated seconds) and `type`:

| type | What happened | Other fields |
|---|---|---|
| `state` | the script entered a state | `name` |
| `script_start` | a script with `start_delay` starts now (WP-15); its `state_entry` follows | `delay`, `object` and `script` when there are several, `note` |
| `event` | the script handled an event | `name`, `args` (as text) |
| `owner_say` | `llOwnerSay` | `text` |
| `say`, `whisper`, `shout`, `region_say` | chat | `channel`, `text` |
| `instant_message` | `llInstantMessage` | `to`, `text` |
| `rlv_command` | `llOwnerSay("@...")` went to the RLV core | `object`, `text`, `results` (one per command, as in `rlv_command`), `replies` (`channel`, `text`, and `lost: true` or `delay` when the `replies` option says so), `restrictions` (how many are held now), or `error` when the whole line was refused |
| `listen`, `listen_remove` | `llListen`, `llListenRemove` | `handle`, `channel`, `name`, `id`, `message` |
| `timer_set` | `llSetTimerEvent` | `seconds` |
| `sleep` | `llSleep`, or a forced delay after a function such as `llInstantMessage` (moves the simulated clock; see "Forced delays") | `seconds`, `forced` (the function, for a forced delay) |
| `permissions` | `llRequestPermissions`; the owner's are granted at once, then `run_time_permissions` follows, unless the `permissions` option or an offline owner says otherwise | `mask`, `granted`, `note`, `answer` and `delay` (only with the `permissions` option) |
| `avatar` | an avatar of the `avatars` list logged in or out (its `login` or `logout` time) | `avatar` (the key), `name`, `online`, `note` |
| `reply_lost` | the `replies` option says this `dataserver` reply never comes | `kind` (`dataserver`), `query`, `note` |
| `reply_delayed` | the `replies` option says this `dataserver` reply comes later | `kind` (`dataserver`), `query`, `delay`, `note` |
| `animation_start`, `animation_stop` | `llStartAnimation`, `llStopAnimation` (the 3D view plays them while the Script Lab's "Show effects in 3D view" box is ticked; [SCRIPT_LAB.md](SCRIPT_LAB.md)) | `name` |
| `input` | chat or a touch from `inputs` | `input`, `channel`, `name`, `text`; a held touch `hold`; `money`, `http_request` and `email`: "Money, web server and mail"; `remote_data`: "Obsolete functions and remote data" |
| `debug` | what Second Life says on the debug channel without stopping the script (an animation without permission, `llRegionSay` on channel 0); a script error in Second Life's script warning window, so `no_errors` fails on it | `channel`, `text`, `line` and `column` (the call), `error_expected` (a `log` expectation names it) |
| `event_dropped` | more than 64 events were waiting, as in Second Life | `name`, `message` |
| `reset` | `llResetScript`, or `llResetOtherScript` from another script (then the reset script's entry) | |
| `reset_other` | `llResetOtherScript` reset another script of the prim (its `reset` entry follows) | `target` (the script's name) |
| `script_state` | `llSetScriptState` changed whether a script runs | `target` (the script's name), `running` |
| `die` | `llDie` deleted the object: the calling script's entry (with `line` and `column`), then one for each other script of the object | `message`, `line`, `column` |
| `error` | a runtime error stopped the script (division by zero, too many listens) | `message`, `line`, `column` |
| `unsupported` | the script called a function the sandbox does not run yet, and was stopped there | `message`, `line`, `column` |
| `limit` | a limit stopped the script | `message`, `line`, `column` |
| `removed` | the script removed itself with `llRemoveInventory(llGetScriptName())` and stopped, as in Second Life (an `inventory` entry with `op` `remove` comes first) | `message`, `line`, `column` |
| `agent_rot` | `llSetAgentRot` with `PERMISSION_TRIGGER_ANIMATION`: nothing is turned, the call is recorded with the turn Second Life keeps (only about the vertical axis) | `avatar`, `rotation`, `degrees` |
| `message_linked` | `llMessageLinked` (step 9a) | `link` (as given, for example -1 for `LINK_SET`), `num`, `text`, `id`, `scripts` (how many scripts are in the prims it reaches) |
| `linkset_data` | a Linkset Data write, delete or reset (step 9a; reads are not logged) | `op` (`write`, `delete`, `reset`, `delete_found` with `pattern` and `deleted`), `name`, `value` (writes), `result` (`LINKSETDATA_OK`, `LINKSETDATA_NOUPDATE` and so on), `used` (bytes in use after it) |
| `prim` | a change of the simulated prim state (step 9b-3): nothing is drawn | `op` (`sit_target` (step 9b-5: `set`, `offset`, `rotation`), `text`, `color`, `alpha`, `texture`, `position`, `rotation`, `size`, `name`, `description`, `fullbright`, `glow`, `physics`, `phantom`, `temp_on_rez`, `status`, `sit_text`), `link` (0 in a single-prim object), the values (`face`, `text`, `color`, `alpha`, `texture`, `position`, `rotation`, `size`, `value`, `status`) and sometimes `note` |
| `linden_dollars` | `llTransferLindenDollars` (step 9b-3; simulated, no L$ ever moves) | `to`, `amount`, `transaction` (the key the call returned), `result` (`ok`, the failure tag, or `none` when the `transfers` option says no answer comes), `delay` (only when the answer comes later, see the `transfers` option), `note` |
| `give_inventory` | `llGiveInventory` (step 9b-4) | `to`, `item`, `result` (`given`, `not_found`, `unknown_target`, `name_exists`, or WP-09 `no_transfer`, `sandbox_limit`, `inventory_full`) |
| `give_inventory_list` | `llGiveInventoryList` (several-objects job) | `to`, `folder`, `items` (the names found and given), `result` (`given`, `not_found` when no item was found, `unknown_target`), `missing` and `name_exists` (names, only when there are any) |
| `remote_pin` | `llSetRemoteScriptAccessPin` (several-objects job; the pin itself is not logged) | `enabled` |
| `remote_load` | `llRemoteLoadScriptPin` (several-objects job) | `target`, `item` (the script's name), `running`, `param`, `result` (`loaded`, `replaced`, `wrong_pin`, `unknown_target`, `no_source`, `too_many_scripts` or `other_owner_attachment`) |
| `allow_drop` | `llAllowInventoryDrop` (several-objects job) | `allow`, and `note` when a child prim's call was ignored |
| `inventory` | a script removed an item with `llRemoveInventory` (step 9b-4) | `op` (`remove`), `item` |
| `dataserver_request` | `llGetNotecardLine`, `llGetNumberOfNotecardLines` or `llRequestInventoryData` (item, no notecard) found the item; the `dataserver` event follows (step 9b-4) | `function`, `notecard`, `line` (not for the line count), `query` (the key the call returned) |
| `land_edit` | `llModifyLand` (steps 13 to 15) | `action`, `brush`, `name`, `size_m`, `position`, `result` (`ok`, `bad_value` or `not_owner`) |
| `object_animation` | `llStartObjectAnimation` or `llStopObjectAnimation` changed the list (steps 13 to 15) | `op` (`start`, `stop`), `animation` |
| `rez` | `llRezObject` or `llRezAtRoot` (step 9b-4) | `item`, `position`, `velocity`, `rotation`, `param`, `at_root`, `result` (`ok`, `too_far` or, WP-09, `sandbox_limit` with `note`), `object` (the new object's key, with `ok`) |
| `rezzed` | WP-09: an object item with scripts became a live object, or a taken object came back | `object` (its handle), `key`, `item`, `by` (the rezzing object or `owner`), `param`, `scripts`, `state` (`ran_before`, `new` or `kept`) |
| `take` | WP-09: the `take` input, or `llDerezObject` with `DEREZ_TO_INVENTORY` | `object`, `key` (the key it had), `item` (its name in the inventory), `to` (`owner`, the avatar's name or the rezzer), and `error` when the inventory was full |
| `copied` | WP-09 part 3: the `copy` input | `object` (the copy's handle), `key`, `from`, `scripts` |
| `owner_changed` | WP-09 part 4: `llTransferOwnership` changed the owner | `object`, `key`, `owner`, `owner_name`, `how` (`transfer`, `transfer_take`) |
| `ownership` | `llTransferOwnership` | `op` (`transfer`, `copy`, `refused`), `agent`, `flags`, `result`, `name`, `item`, `note` |
| `sensor_set` | `llSensorRepeat` started a repeating scan (step 9b-7) | `name`, `id`, `sense` (the type mask), `range`, `arc`, `rate` |
| `sensor_remove` | `llSensorRemove`, or a rate of 0 or less, ended the repeat (only when one was running) | |
| `sensor` | a scan ran (`llSensor` or a repeat), and the `sensor` or `no_sensor` event follows | `found` (how many), `names` |
| `controls` | `llTakeControls` took controls or `llReleaseControls` gave them back (step 9b-6) | `op` (`take`, `release`), `avatar`, and for `take` `controls`, `accept`, `pass_on` |
| `unsit` | `llUnSit` took an avatar off the object (step 9b-5; a `stand` input is an `input` entry instead) | `avatar`, `by` (`llUnSit`) |
| `animation_override` | `llSetAnimationOverride` or `llResetAnimationOverride` succeeded (step 9b-8) | `op` (`set` or `reset`), `state`, `animation` |
| `http_request` | `llHTTPRequest` passed its checks (step 9b-9; nothing goes on the network) | `method`, `url`, `mimetype`, `body` (when not empty), `headers` (the custom headers as `[name, value]` pairs, when given), `result` (`canned`, `no_reply` or `throttled`), and except for `throttled` `request` (the key the call returned), `status` and `truncated_at` (when the reply body was cut) |
| `give_money` | `llGiveMoney` (second gap list, step 4; simulated, no L$ ever moves; with balances the counted balances change, WP-15) | `to`, `amount`, `result` (`ok`, the failure tag, or `LINDENDOLLAR_INSUFFICIENTFUNDS` with balances), `note` |
| `prim_media` | `llSetPrimMediaParams`, `llGetPrimMediaParams`, `llClearPrimMedia` (second gap list, step 5; record only) | `link`, `face`, `op` (`set`, `get` or `clear`), `params` (the rule list as its elements; not for `clear`), `result` (a `STATUS_*` name for `set` and `clear`; `ok`, `no_media` or a `STATUS_*` name for `get`), `note` (`set` and `clear`) |
| `email_sent` | `llEmail` (second gap list, step 4; no mail is sent) | `address`, `subject`, `message`, `bytes` (with the header), `result` (`recorded` or `too_long`), `note` |
| `remote_data` | the remote data functions (steps 17) | `op` (`open`, `close`, `set_region`, `send` or `reply`), `channel`; `open`: `new`; `close`: `result` (`closed` or `not_found`); `send`: `dest`, `idata`, `sdata`, `message`; `reply`: `message`, `sdata`, `idata`, `result` (`sent`, `unknown_message` or `unknown_channel`) |
| `email_check` | `llGetNextEmail` (second gap list, step 4) | `address`, `subject` (the filters), `found`, `left` (when found) |
| `url_request` | `llRequestURL` or `llRequestSecureURL` (second gap list, step 4) | `secure`, `request` (the key the call returned), `result` (`granted` or `denied`), `url` (when granted) |
| `url_release` | `llReleaseURL` (second gap list, step 4) | `url`, `result` (`released` or `not_found`) |
| `http_server_response` | `llHTTPResponse` (second gap list, step 4; nothing is sent) | `request`, `status`, `body`, `result` (`sent`, `timed_out` or `unknown_request`) |
| `damage` | `llSetDamage` (third gap-list run, step 7) | `damage` (the stored value, -100 to 100), `note` (when the value was cut to that range) |
| `keyframed` | `llSetKeyframedMotion` (step 8) | `op` (`set`, `command`, `clear` or `refused`), `applied`; `set`: `frames`, `mode` (`forward`, `loop`, `ping_pong`, `reverse`), `data` (1 rotation, 2 translation, 3 both), `seconds`; `command`: `command` (`play`, `stop`, `pause`); `note` (why not applied) |
| `link` | `llCreateLink`, `llBreakAllLinks` (step 9) and `llBreakLink` (step 18) | `op` (`create`, `break_all` or `break`); `break` (`llBreakLink`): `link`, `released` (true when an object was separated), `root`, `separated` (its key) and `prims` (the linkset's prims now) when released, else `note`; `create`: `target`, `parent`, `linked`, with `root` and `prims` when it linked, else `note`; `break_all`: `released` (objects separated), `root`, `objects`, or `note` when nothing was linked |
| `physics` | `llSetPhysicsMaterial` (step 18) | `op` (`material`), `mask` (the flags given, 0 to 15), `material` (the four values now: gravity multiplier, restitution, friction, density) |
| `recorded_only` | a function whose effect the sandbox does not play: `llParticleSystem`, `llLinkParticleSystem`, `llTriggerSound`, `llPlaySound`, `llLoopSound`, `llStopSound`, `llPreloadSound`, `llTargetOmega`, `llLoadURL` (since job A4 a particle system with `PSYS_SRC_TARGET_KEY` also has `emitter_link`, `target` and, for a prim of the same object, `target_link`; an empty rule list has `emitter_link`), the 37 stubs of step 9b-8, the five movement stubs of the second gap list, step 6, part 1, and the six vehicle stubs of step 7 (see "Recorded only"; `llApplyImpulse` and `llSetBuoyancy` moved out of this list in part 3) | `function`, `args`, `note` |

**Forced delays** (job 3 of the 6 Dec script checker list): after 62 functions the script sleeps as in Second Life's Mono runtime, with the numbers from Linden Lab's lsl-definitions (`src/scriptlab/lsl/forced_delays.inc`, made by `tools/gen_lsl_delays.py`): for example `llInstantMessage` 2 s, `llGiveInventoryList` 3 s, `llSetPos` 0.2 s, `llEmail` 20 s. The simulated clock moves on and a `sleep` entry with `forced` and `seconds` is logged; events that come meanwhile wait in the queue. A refused `llDialog` does not sleep. Details: [SCRIPT_LAB.md](SCRIPT_LAB.md), "Forced delays".

#### Smaller answers: rlv and log_types

A run answer holds the whole RLV state (with the list of every behaviour and action) and every log entry, which can be
tens of kilobytes. `lsl_run`, `lsl_event`, `lab_watch` and `lab_result` take two options that only change the answer,
never the run:

- `rlv`: `true` (the default, the whole `rlv` block as before), `false` (left out) or `"used"` (kept only when a script
  sent an RLV line, a line was refused or a restriction is held at the end).
- `log_types`: a list of 1 to 64 log entry types, for example `["owner_say", "dialog", "error"]`; only those entries stay
  in `log`, and `log_left_out` counts the others. A `text_box` is a `dialog` entry with `text_box` true.

For `lab_watch` and `lab_result` they apply to every run answer inside the answer (`result`, `folder_result` and the
results per script). `rlv_state` still gives the whole state. The `pinglyscript` test files take `log_types` too (WP-14),
but there it only shortens what is printed: its expectations read the whole log
([SCRIPT_CLI.md](SCRIPT_CLI.md), "Test files for `run`").

#### Avatars with their own RLV viewer, ready Linkset Data and scripts that do not run (WP-14)

- An `avatars` entry can give `rlv`: `true` (the avatar wears an RLV viewer in the owner's dialect), `"rlv"` or `"rlva"`.
  The sandbox then keeps a second RLV state for it. An object whose `owner` is that avatar's `key` sends its `@` lines to
  that viewer (a worn object holds restrictions; a rezzed one gets `NOT_WORN`, as for the owner). The inputs of that
  avatar (its `id`) are checked against its restrictions: `chat` (`@sendchat`, `@chatshout` and so on), `touch`
  (`@touchall` and friends), `sit` and `stand`, and `attach` and `detach` of its objects. The owner's restrictions never
  apply to it and its restrictions never apply to the owner. The answer has `rlv_avatars`: `[{name, key, mode, lines,
  refused, state}]` with `state` in the shape of `rlv.state`; the `restrictions` of each object in `objects` come from
  its owner's viewer. The owner is not given `rlv` (it has the run's own state); the built-in `relay` and `rlv_folders`
  belong to the owner only. An object owned by an avatar without `rlv` still sends its lines nowhere (the `rlv_command`
  entry says so). `expect` takes `avatar` with `restriction` and `no_restriction`.
- An `objects` entry can give `linkset_data`, an object of names and text values: the object starts with that Linkset
  Data (the same 131072-byte limit as `llLinksetDataWrite`). It is written before any script runs, so no `linkset_data`
  event is raised.
- A script of an object's `scripts`, of an object item's `scripts` and a one-script object (`source`) can give
  `running`: `false`. The script sits in the object without running: its default state is entered, `state_entry` waits and
  new events are dropped until another script of the same prim calls `llSetScriptState(name, TRUE)` (or the same call
  from `llRemoteLoadScriptPin`'s `running`). `running` is `false` in the object's `scripts` list of the answer meanwhile.

#### lsl_crawl: press every menu button (WP-29)

`lsl_crawl` takes the fields of `lsl_run` for the world and presses every button of every menu (`llDialog`, and `llTextBox`) it reaches, many presses in one `lsl_run` of the whole world (crawler 2.0: the menu is opened again in the same run), following each new dialog until no new one appears (Pingle-Works issue 651). `entry` (required) is 1 to 20 inputs that open the first menu; `inputs` are a set-up before it. Optional: `textbox`, `same`, `close`, `back`, `max_runs`, `max_depth`, `step`, `chain` (new presses in one run, 1 to 100, default 20; 1 is a fresh run per press), `skip` (button words never pressed), `max_seconds` (simulated seconds of all runs, 100 to 2000000, default 100000) and `no_close` (`summary`, `each` or `off`). The answer has `runs`, `complete`, `passed`, `dialogs` (`object`, `message`, `buttons`, `text_box`, `path`, `where`, `depth`, `pressed`, `not_pressed`, `answered`), `coverage` (`buttons`: `total`, `pressed`, `not_pressed`, `percent`; `dialogs`: `found`, `every_button_pressed`) and `findings` (`severity`, `code`, `message`, `path`, `where`, `run_path`) with the codes `dialog-no-close`, `dialog-no-back`, `button-silent`, `blank-slot`, `input-rejected`, `no-dialog`, `runtime-<kind>` and `crawl-incomplete`. Every run has an RLV state of its own in the sandbox's RLV mode; `rlv_state` and the world of `lsl_event` are not touched. A crawl stops after 20 seconds, 100000 simulated seconds of runs together (`max_seconds`), or 25 runs that a script limit stopped (`crawl-incomplete`). `pinglyscript crawl` is the same code ([SCRIPT_CLI.md](SCRIPT_CLI.md), "Press every menu button: crawl"), where every field is described.

`lsl_crawl` starts the world once, up to just before the first entry input, and begins every run from a copy of it (WP-08 task 39, the
world snapshot); the first 2 runs are also made fresh and must give the same answer, else every run starts fresh. `"snapshot": false`
turns it off, and the answer's `snapshot` says whether it was used (`used`, `until`, `checked_runs`, or `reason`). See
[SCRIPT_CLI.md](SCRIPT_CLI.md), "Press every menu button: crawl".

#### Several objects and lsl_event (Script Lab step 5, issue 291)

`lsl_run` can run several scripts in one world: instead of `source` give `objects`, a list of 1 to 256 entries
`{name, source, key, owner, owner_name, position, attached}`. Only `name` (1 to 63 characters, each object its own) and
`source` are needed. `key` and `owner` are keys (1 to 36 letters, digits or `-`; default: the object keys
`c0ffee00-0000-4000-8000-000000000002`, `...03` and so on in list order, and the owner's key); `owner_name` needs
`owner`. `position` is `[x, y, z]` in region metres (x and y 0 to 256, z 0 to 4096; default `[128, 128, 20]`, where the
owner's avatar stands); `attached` is an attachment point from 1 to 55 (0, the default, means rezzed at `position`). A
worn object is where the avatar is, and gets `attach` with the owner's key after its `state_entry`. `file` can take the place of `source` (at the top, in `objects` and in `scripts`): the path of a `.lsl` file, whole or relative to
the watched folder of `lab_watch`, read only inside the folders `lab_watch` may read (the PinglyMotion folder and the folders the
user added in the AI Assistant window); the `name` then defaults to the file name without `.lsl`. So a world of several objects is built
from the files on disk, as `pinglyscript run --test` does, instead of pasted text. All scripts
together are at most 1 048 576 characters (524 288 until 25 November 2026); nothing runs unless every script compiles (the answer then names the
`object` and lists its `errors`).

- One simulated clock for all objects. Things due at the same moment run in a fixed order, so the same request always
  gives the same log: every object's `state_entry` first, in list order; then timers before inputs, objects in list
  order, inputs in the order given; an object's events run before the next object's. A message said in `state_entry`
  is heard only by objects whose `state_entry` (and `llListen`) ran before, so put the listeners first. Or give
  `"startup": "settle"`: every `state_entry` runs first with the chat held, then the chat said in them is delivered in
  the order said (a `startup` log entry counts it; `lab_watch` takes it too). In Second Life this start-up is a race;
  separate objects have usually settled long before they talk.
- Objects hear each other's chat within the Second Life ranges: `llWhisper` 10 m, `llSay` 20 m, `llShout` 100 m,
  `llRegionSay` the whole region, `llRegionSayTo` only the object with that key, at any distance. An object never
  hears itself. Inside one object (several prims), a prim never hears itself but the other prims do. Each prim has its
  own key, as in Second Life: the root prim has the object's key, a child prim the key `llGetLinkKey` gives it, which is
  also `llGetKey` in that prim and the `id` its chat is heard from. `llRegionSayTo` to a prim's key reaches only the
  scripts of that prim ("Script in tasks other than target can neither listen for, nor receive these text messages",
  Second Life wiki, `llRegionSayTo`), so `llRegionSayTo` to the object's key reaches the root prim only, and a server
  prim can answer a client prim of the same linkset with the key it heard it from. `llKey2Name`, `llGetOwnerKey` and
  `llGetObjectDetails` know a child prim's key and answer for its object (with the object's name; parked item 5,
  7 Dec 2026). RLV lines from any prim stay held under the object's key.
- `llRegionSayTo` to an avatar's key on a channel other than 0 reaches every prim of every object that avatar wears, HUDs
  too, as the Second Life wiki says ("the message can be heard by any attachment on the avatar"); that is how RLV relay
  controllers speak to a relay. On channel 0 it reaches the avatar only (OpenCollar test round 2, 7 Dec 2026).
- Every script has its own `llFrand` sequence (the first script of the world keeps the numbers a single script always
  had; the same request gives the same numbers), so two scripts that pick a random channel get different channels, as
  in Second Life. Second Life's own numbers are not repeatable, so the sandbox's numbers are never Second Life's. The speaker's name is the object's and its key is the speaking prim's, so `llListen` filters on name, key and message work.
- Each object's `llOwnerSay("@...")` goes to the shared RLV state under the object's own key: two objects can hold
  the same restriction (the count is 2), and `@clear` from one removes only its own. The cap of 100 `@` lines is per object (per script since step 9a).
- More inputs (in `inputs` and in `lsl_event`): `object` names the object (default the first); `type` is also
  `changed` (see below), `dialog` (`button`: the text of a button of that object's last `llDialog`; the avatar says it on the dialog's
  channel; in the sandbox the object that showed the dialog always hears it, other objects within 20 m of the avatar
  too), `changed` (`change`: what changed; step 9b-2, below), `attach` (`point`, default the object's point or 1) or `detach` (the object is dropped where the avatar stands
  and gets `attach` with `NULL_KEY`). `textbox` (`text`: what the avatar types into the object's newest `llTextBox`; it is said on that
  text box's channel, so a test need not know a channel the script picked with `llFrand`; without `object` it goes to the
  object whose text box came last; `"text": ""` is an empty submission, issue 647; `input` entry with `error` when the object has shown no text box). Chat from an avatar is heard by the objects within `kind`'s range of the avatar
  (`say`, the default, 20 m; `whisper` 10 m; `shout` 100 m). `money`, `http_request` and `email` (second gap list,
  step 4): "Money, web server and mail" below.
- New functions: `llDialog` (Second Life's checks: a message, at most 12 buttons of at most 24 bytes; an empty list
  gives `OK`; a refused dialog is a `debug` line), `llRegionSayTo`, `llGetPos`, `llGetAttached`, `llGetOwnerKey` (the
  key itself when the sandbox does not know it); `llKey2Name` knows every object. New event: `attach`.
- Log entries with several objects have `object` (the object's name). New entry types: `dialog` (`to`, `message`,
  `buttons`, `channel`) and `region_say_to` (`to`, `channel`, `text`); `input` entries can be `dialog`, `attach` and
  `detach` (with `error` when there is nothing to answer, detach or no such object).
- The answer with `objects` has `objects` (per object: `name`, `key`, `owner`, `attached`, `position`, `state`,
  `stopped`, `stop_reason`, `open_listens`, `timer`, `steps`, `restrictions` it holds, and its last `dialog`), `dialog`
  (the newest dialog of any object), `stopped` (true when every script stopped), `time`, `warnings` (each with
  `object`), `rlv` and `log`. A limit stops only the script that hit it; the others run on. The answer of a single
  script (`source`) is as before, plus `objects` and `dialog`.

`lsl_event {type, object, channel, text, kind, name, id, button, point, link, amount, url, method, body, headers, address, subject, phase, pos, tnum, targetpos, ourpos, seconds}` sends one event to the world of the
last `lsl_run` (with `source` or `objects`; each `lsl_run` starts a new world) at the moment that run or the last event
ended, then runs the world on for `seconds` (default 1, at most 3600) of simulated time. The fields are those of an
input, without `at`. The answer has the `log` of this command only, `objects`, `dialog`, `rlv`, `stopped` and `time`.
The RLV state is not emptied. Each command gets a fresh real-time, step and event budget per script. It fails when no
`lsl_run` has run yet, when the object does not exist, or when every script has stopped. The Script Lab panel lists
the objects and the newest dialog after each `lsl_run` and `lsl_event` ([SCRIPT_LAB.md](SCRIPT_LAB.md)).

```
{"command": "lsl_run", "seconds": 2, "objects": [
   {"name": "hud", "source": "...", "attached": 35},
   {"name": "cuffs", "source": "...", "attached": 30}]}
{"command": "lsl_event", "type": "touch", "object": "hud"}
{"command": "lsl_event", "type": "dialog", "object": "hud", "button": "Lock"}
```

Examples: `examples/scriptlab/hud_cuffs_hud.lsl` and `hud_cuffs_cuffs.lsl`.

#### Several scripts in one object: link messages and Linkset Data (Script Lab step 9a, issue 305)

An entry of `objects` can give `scripts` instead of `source`: a list of 1 to 256 entries `{name, source, link}`
(`name` 1 to 63 characters, each script of the object its own, as `llGetScriptName` gives it; `link` the prim the
script is in, 1 the root, default 1), and `prims`, how many prims the object has (1 to 256; default the highest
`link`). Each script has its own interpreter: its own variables and memory, its own queue of 64 waiting events, its
own listens and timer. At most 512 scripts in all objects together and 4194304 characters of source. These numbers are the sandbox's own guard for its memory, not Second Life's (Second Life has no fixed number of scripts in an object, and a region holds as many objects as its land allows); a message that refuses a run says so. The built-in relay holds up to 512 controllers. An entry with `source` is one script named
`Script` in a single prim, as before.

- `llMessageLinked(link, num, str, id)` queues `link_message(sender, num, str, id)` in every script of the prims the
  link reaches, the sending script too when its prim is reached; `sender` is the sender's link number. In an object
  of several prims the root is link 1 and the children 2 and up; `LINK_SET` reaches every prim, `LINK_ROOT` the root,
  `LINK_ALL_OTHERS` every prim but the sender's, `LINK_ALL_CHILDREN` every prim but the root, `LINK_THIS` the
  sender's prim, a number that prim. A single prim is link 0: there `0`, `LINK_THIS` and `LINK_SET` reach it and
  `LINK_ROOT`, `LINK_ALL_OTHERS` and `LINK_ALL_CHILDREN` reach nothing (Second Life wiki). A link number the object
  does not have reaches nothing, without an error. `llGetLinkNumber` answers 0 in a single prim.
- Linkset Data belongs to the object, not to a script: every script of the object reads and writes the same pairs,
  and they survive `llResetScript` and stay for `lsl_event`. `llLinksetDataWrite` answers `LINKSETDATA_OK`,
  `LINKSETDATA_EMEMORY` (more than 131 072 bytes, 128 KiB, in all; a pair costs the UTF-8 bytes of its name plus its
  value), `LINKSETDATA_ENOKEY` (empty name), `LINKSETDATA_NOTFOUND` (empty value for a name that is not there) or
  `LINKSETDATA_NOUPDATE` (the same value again); an empty value deletes the pair. `llLinksetDataRead` answers `""`
  for a missing name, `llLinksetDataDelete` `LINKSETDATA_OK` or `LINKSETDATA_NOTFOUND`; `llLinksetDataListKeys(start,
  count)` lists the names in alphabetical order (`count` below 1: all from `start`; a `start` below 0 counts as 0);
  `llLinksetDataAvailable`, `llLinksetDataCountKeys` and `llLinksetDataReset` as in Second Life. Every change sends
  `linkset_data(action, name, value)` to every script of the object, the writer too: `LINKSETDATA_UPDATE` (1) with
  the new value, `LINKSETDATA_DELETE` (2) with an empty value, `LINKSETDATA_RESET` (0) with an empty name and value.
  Not supported yet (known to `lsl_check`, which warns; the script stops there with `unsupported`): the protected
  functions (`llLinksetDataWriteProtected`, `llLinksetDataReadProtected`, `llLinksetDataDeleteProtected`) and
  `llLinksetDataCountFound`. Since 25 November 2026 `llLinksetDataFindKeys(pattern, start, count)` lists the names that
  match a regular expression anywhere (alphabetical; `start` counts the matches from 0, `count` below 1 means all) and
  `llLinksetDataDeleteFound(pattern, pass)` deletes them and answers `[deleted, 0]` (no pair is protected in the
  sandbox), with one `linkset_data` event `LINKSETDATA_MULTIDELETE` (3) whose name is the deleted names, comma separated;
  a pattern of more than 800 characters, or one that is not a regular expression, matches nothing and gives a debug line.
- A `link_message` or `linkset_data` event whose arguments do not fit in the receiving script's free memory crashes
  that script with a Stack-Heap Collision (an `error` entry), as in Second Life; the other scripts run on.
- Chat: a prim never hears its own chat (no script in the same prim hears it); the other prims of the same object
  do, at distance 0 (Second Life wiki, `llListen`). Every prim has the object's key and name in the sandbox (in
  Second Life each prim has its own key), so a script's RLV lines are held under the object's key, whichever prim
  it is in. The cap of 100 `@` lines is per script.
- A touch (an input or `lsl_event` with `type` touch) can name `link`, the prim touched (default the root): the
  scripts of that prim that handle `touch_start`, `touch` or `touch_end` get it; when none does, the root's scripts
  get it, as Second Life passes touches on. Each script gets only the touch events it has a handler for.
- Time jump: an input `{"at": 5, "type": "time_jump", "skip": 86400}` (in the `inputs` of `lsl_run`, or `lsl_event` with
  `type` `time_jump` and `skip`) moves the whole simulated clock forward by `skip` seconds at once (0.001 to 8,640,000, which
  is 100 days, for all jumps of one run together), so a day-long rule is tested in seconds. `llGetUnixTime`,
  `llGetTimestamp`, `llGetWallclock`, `llGetTimeOfDay` and `llGetTime` all move. A timer or sensor that fell due in the
  skipped time fires once (not once per interval) and counts its interval from the new time. Replies waiting for their time
  (dataserver, HTTP) are delivered, and incoming HTTP requests that waited longer than their time-out are gone. Times in a
  run (`at`, `seconds`) are on the one clock, skipped time included: after a jump of a day at second 5, the next input is at
  86406 or later and `seconds` must reach it. The limit of 3600 for `at` and `seconds` grows by the seconds skipped in that
  run (a run with no jump keeps 3600). The jump writes a `time_jump` log entry (`skipped`, `from`, `to`, `unix_time`). The
  `login` and `logout` times of `avatars` (0 to 3600) stay as they are. The clock stops at 10 million seconds: a longer jump
  is cut short and the entry says so in `note`. The Script Lab recipe has the same thing as the step `skip`.
- Timing like a real region (15 Dec 2026, from the project owner's measurements in Second Life): `"timing"` is `"sl"`
  (everything on), `"plain"` (frames and script time off, the sandbox before 15 Dec 2026) or an object with `frames`
  (default true: every 1500 steps of one event move the script's clock one frame, 1/45 s), `script_time` (default true:
  `OBJECT_SCRIPT_TIME` is about 1 ms after a start, an attach, a rez or a crossing and falls to 0.001 ms within minutes),
  `timer_late` (default false; true or `{median_ms, rare_ms, rare_every}`: timer events come a few milliseconds late,
  now and then 300 ms, on the timer's own beat), `dips` (default false; true or `{every_min, every_max, seconds, fps,
  dilation}`: `llGetRegionFPS`, `llGetRegionTimeDilation` and `llGetSimStats` dip to 37 and 0.65 for 2 seconds every
  10 to 20 minutes, and to 42.4 and 0.96 for 2 seconds after a `cross`), `scripts_run` (29 Dec 2026: 1 to 100, default 100, the
  percent of the scripts that run in a frame; `"timing": "busy"` is `"sl"` with 89, an ordinary busy region; `"timing": "overloaded"` with 21, the worst region measured) and `seed` (default 1; the same seed gives the same run). When it is given, the answer's `timing`
  says what was on and lists the dips (`dips.times`). A `cross` input `{"at": 30, "type": "cross", "region": "East Side",
  "pause": 1.5}` is a region crossing: every script waits `pause` seconds (0 to 30, default 1.5; events wait in the
  queue), then gets `changed(CHANGED_REGION)`, and `llGetRegionName` and `llGetRegionCorner` answer the new region (default
  name `Next Region`); `"teleport": true` adds `CHANGED_TELEPORT`, and a rezzed object with `"stays": true` is left in
  the old region until the owner comes back (19 Dec 2026). Details: [SCRIPT_LAB.md](SCRIPT_LAB.md), "Time like a real region". Since 18 Dec 2026
  `OBJECT_SCRIPT_TIME` falls as the time used since arrival divided by the seconds since arrival (0.48 ms after one
  second, 0.24 ms after two). A `relog` input `{"at": 10, "type": "relog", "offline": 20, "detach_event": false,
  "name_wait": 2}` logs the owner out and in again: the worn scripts stop (with `detach_event` they first get
  `attach(NULL_KEY)`), the owner is not in the region, and at the login every worn script gets `on_rez` and
  `attach(owner)`; for `name_wait` seconds avatar names are `""`; the owner's RLV restrictions stay ([SCRIPT_LAB.md](SCRIPT_LAB.md), "Log out and in again").
- Reset, repeat inputs, chaos, memory curve and contracts (WP-08 tasks 36 and 37): the input `{"type": "reset", "object": "hud"}`
  resets every script of the object, as the viewer's Reset button (not a removed or dead script); a `repeat` input
  (`at`, `times`, `every`, `input`, and `texts` or `random_text` `{min, max, seed}`) stands for many inputs; `chaos`
  (`seed`, `count`, `faults`: `reset`, `region_restart`, `relog`, `permissions`, `replies`; `from`, `until`) adds faults
  from a seed, and the answer's `chaos` lists them; `memory_curve` (seconds between samples) adds `memory_curve` to the
  answer and the warnings `memory-growing` and `listens-growing`; `contracts` checks the link messages and chat between
  the scripts and adds `contract-broken` and `contract-unused` to `warnings` with `"severity": "error"`. With repeats and
  chaos a run takes up to 5000 inputs. The fields are explained in [SCRIPT_CLI.md](SCRIPT_CLI.md), "Chaos, repeat inputs,
  memory curve and contracts".
- Order: Second Life runs scripts at the same time, in no set order. The sandbox runs them one after the other in a
  fixed order (objects in list order, each object's scripts in list order; a script runs every event waiting for it
  before the next script runs), so the same request always gives the same log. A set of scripts that only works in
  one order may still fail in Second Life. To find such bugs, give `lsl_run` an `order` (below).
- **The `order` option** of `lsl_run` (Anafin HUD test, gap 3) changes that order for the whole world, objects and
  scripts alike: `"fixed"` (the default: list order, as without the option), `"reverse"` (the last script of the last
  object first) or `"shuffle"` with `seed` (a whole number from 0 to 4294967295; the same seed and the same scripts give
  the same order on every computer; without `seed` the sandbox picks one). The order decides which script enters its
  default state first and, at every moment, which script's waiting events run first (timers too). The world keeps its
  order for `lsl_event`. `seed` without `"shuffle"`, or another `order` word, is an error. With `order` the answer has
  `order`: `mode`, `scripts` (each `"object/script"` in the order they ran; a script given with `source` is
  `Object/Script`) and, for `"shuffle"`, `seed`, so a run that showed a bug can be repeated exactly. Without `order` the
  answer is the same as before. It does not make scripts run in parallel: a script still runs an event to its end
  before the next script runs, so a bug that needs two events to overlap is not found. `lab_watch` takes `order` and
  `seed` too.
- When more than 64 events wait for a script, Second Life drops the rest without a word; the sandbox drops them too
  and writes an `event_dropped` entry for each. An endless exchange of link messages at one moment ends when a script
  reaches its limit of events or steps (the other scripts run on), never in a hang.
- Log entries of an object given with `scripts` have `script` (the script's name). The answer's `objects` entry of
  such an object has `prims` and `scripts` (per script: `name`, `link`, `state`, `stopped`, `stop_reason`,
  `open_listens`, `timer`, `steps` and `memory`, the rough byte count below; since queue 1 item 5, part b, also
  `memory_limit`, what `llGetMemoryLimit` answers, and `messages`: `sent` (`llMessageLinked` and chat), `received`
  (the `link_message` and `listen` events it handled), `unused` (those its handler did nothing with: it wrote no
  global variable, changed no state and made no log entry) and `ignored` (how many of its own messages the script
  that got them did nothing with), counted over the whole run and across resets, also when the log is full); its `stopped` is true only when all its
  scripts stopped (then `stop_reason` names each script), and `steps` and `open_listens` add up its scripts.
  `linkset_data` (`count`, `used`, `available` and `pairs`, at most 5000 pairs, each name and value cut at 1 023
  UTF-8 bytes, between whole characters) is in every entry given with `scripts` and in any entry whose store is not empty.

```
{"command": "lsl_run", "seconds": 2, "objects": [{"name": "box", "prims": 2, "scripts": [
   {"name": "main", "source": "...", "link": 1},
   {"name": "door", "source": "...", "link": 2}]}]}
{"command": "lsl_event", "type": "touch", "object": "box", "link": 2}
{"command": "lsl_run", "order": "shuffle", "seed": 7, "objects": [...]}
```

#### Prim state, L$ and recorded-only functions (Script Lab step 9b-3, issue 317)

The sandbox keeps a simulated state for every prim of an object (shared by all its scripts) and records each change as a `prim` log
entry. Nothing is drawn, played or sent; the 3D view is not touched. A prim is a box with 6 faces; `ALL_SIDES` is every face, a face number
outside 0 to 5 changes nothing (as in Second Life, silently).

- **Set:** `llSetText` (at most 254 characters, colour and alpha clamped to 0..1), `llSetAlpha`, `llSetColor`, `llSetTexture`, the link forms
  `llSetLinkAlpha`, `llSetLinkColor`, `llSetLinkTexture`, `llSetPos`, `llSetRot`, `llSetStatus`, `llSetSitText`, and
  `llSetPrimitiveParams`, `llSetLinkPrimitiveParams`, `llSetLinkPrimitiveParamsFast` with the rules `PRIM_LINK_TARGET`, `PRIM_POSITION`, `PRIM_POS_LOCAL`,
  `PRIM_SIZE`, `PRIM_ROTATION`, `PRIM_ROT_LOCAL`, `PRIM_COLOR`, `PRIM_TEXTURE`, `PRIM_TEXT`, `PRIM_NAME`, `PRIM_DESC`, `PRIM_FULLBRIGHT`, `PRIM_GLOW`,
  `PRIM_PHYSICS`, `PRIM_PHANTOM` and `PRIM_TEMP_ON_REZ` (and `PRIM_TYPE` on a mesh prim, which it skips; see "Mesh prims" below), and the appearance rules below. Only `PRIM_TYPE` on a box (a new shape) and a rule number Second Life
  does not know stop the script with "... is not supported yet". A malformed rule (a wrong type or a missing value) is a `debug` line on the debug channel; the rules before it are kept and the rest of the list is skipped.
- **Appearance and other kept-only rules** (8 Dec 2026, item 10 of the OpenCollar stress test, round 2: theme scripts such as OpenCollar's Themes app): `PRIM_BUMP_SHINY`, `PRIM_TEXGEN`, `PRIM_NORMAL`, `PRIM_SPECULAR`,
  `PRIM_ALPHA_MODE`, `PRIM_GLTF_BASE_COLOR`, `PRIM_GLTF_NORMAL`, `PRIM_GLTF_METALLIC_ROUGHNESS`, `PRIM_GLTF_EMISSIVE` and `PRIM_RENDER_MATERIAL` per face; `PRIM_POINT_LIGHT`, `PRIM_PROJECTOR`, `PRIM_REFLECTION_PROBE`, `PRIM_FLEXIBLE`,
  `PRIM_OMEGA`, `PRIM_SLICE`, `PRIM_MATERIAL`, `PRIM_PHYSICS_SHAPE_TYPE`, `PRIM_CLICK_ACTION`, `PRIM_ALLOW_UNSIT`, `PRIM_SCRIPTED_SIT_ONLY`, `PRIM_SIT_FLAGS`, `PRIM_SIT_TARGET`, `PRIM_DAMAGE`, `PRIM_HEALTH`, `PRIM_COLLISION_SOUND`
  and the deprecated `PRIM_CAST_SHADOWS` (does nothing, reads 0) per prim. Each is set and read back with the parameter lists of the Second Life wiki and Linden Lab's lsl-definitions, and each change is a `prim` entry
  (`op` is the rule's name without `PRIM_` in lower case, for example `normal`, `point_light`, `gltf_base_color`). Nothing is drawn, lit, turned or cut. What a new prim reads: no maps (`NULL_KEY, <1,1,0>, ZERO_VECTOR, 0.0`, and for the
  specular map `<1,1,1>, 51, 0`), alpha mode `[PRIM_ALPHA_MODE_BLEND, 0]`, light off with `<1,1,1>, 1.0, 10.0, 0.75`, flexible off with softness 2, gravity 0.3, friction 2.0, wind 0, tension 1.0, material wood (3), physics shape
  prim (convex for a mesh prim), click action touch (0), health 0; a glTF value without an override reads `""`, and a projector and a probe read 0 and `NULL_KEY` (those three are not measured in Second Life). Values outside the
  wiki's ranges are brought to the nearest end (light intensity 0 to 1, radius 0.1 to 20, falloff 0.01 to 2; map repeats -100 to 100 and offsets 0 to 1; glossiness and environment 0 to 255; mask cutoff 0 to 255, kept only in
  mask mode; projector field of view 0 to 3, focus -20 to 20; probe ambiance 0 to 100, clip distance 0 to 1024; damage at most 100); shine keeps two bits and bump five, as the texture entry does. `NULL_KEY` as the texture of
  `PRIM_NORMAL` or `PRIM_SPECULAR` clears the map, `""` in any glTF value clears that override, and `PRIM_RENDER_MATERIAL` (an inventory material by name or key, or a key) clears the glTF overrides except repeats, offsets and
  rotation. `PRIM_ALLOW_UNSIT`, `PRIM_SCRIPTED_SIT_ONLY` and `PRIM_SIT_FLAGS` are the bits `llGetLinkSitFlags` reads, and `PRIM_SIT_TARGET` is `llSitTarget`'s target (it can make `<0, 0, 0>` a target). `llSetClickAction`,
  `llTargetOmega` and `llCollisionSound` still write their `recorded_only` entry and now also keep their value for `PRIM_CLICK_ACTION`, `PRIM_OMEGA` and `PRIM_COLLISION_SOUND`. Tests: `tests/tst_lslappearance.cpp`.
- **Read:** `llGetColor`, `llGetAlpha` (for `ALL_SIDES` the average of the faces), `llGetTexture`, `llGetPos`, `llGetLocalPos`, `llGetRootPosition`, `llGetRot`,
  `llGetLocalRot`, `llGetRootRotation`, `llGetStatus`, and `llGetPrimitiveParams` / `llGetLinkPrimitiveParams` with `PRIM_NAME`, `PRIM_DESC`, `PRIM_POSITION`,
  `PRIM_POS_LOCAL`, `PRIM_SIZE`, `PRIM_ROTATION`, `PRIM_ROT_LOCAL`, `PRIM_TEXT`, `PRIM_COLOR`, `PRIM_TEXTURE`, `PRIM_FULLBRIGHT`, `PRIM_GLOW`, `PRIM_PHYSICS`, `PRIM_PHANTOM`,
  `PRIM_TEMP_ON_REZ`, `PRIM_TYPE` and the appearance rules below. A set of links (`LINK_SET` and so on) or a link the object does not have gives an empty list.
- **Where the sandbox simplifies:** a new prim starts white, opaque, with Second Life's default plywood texture, size 0.5 m, and `STATUS_ROTATE_X`, `_Y` and `_Z` set. `llSetPos`
  moves a rezzed object at most 10 m per call and not at all when the target is outside the region (0 to 256 in x and y, 0 to 4096 in z); in a child prim it sets the offset from the root,
  and `PRIM_POSITION` in a child prim takes region coordinates. A worn object's `llSetPos` only records the offset (`llGetPos` stays at the avatar). Rotations multiply as in LSL
  (a child's region rotation is its local rotation times the root's). `llSetObjectName` and the root prim's `PRIM_NAME` are the object's name. The root prim's `PRIM_SIZE` is `llGetScale`.
- **Text boxes:** `llTextBox` is `llDialog` with the single button `!!llTextBox!!`, and so is `llDialog` with that button first. The log entry is a `dialog` entry with `buttons` empty and `text_box: true`
  (the newest dialog in the answer has it too). The avatar's typed text is answered with the existing `dialog` input: `{"type": "dialog", "button": "the text typed"}` is said on the dialog's channel.
- **`llTransferLindenDollars` and `PERMISSION_DEBIT`:** logic and messages only; no L$ ever moves and the sandbox has no balance (the owner always has enough). The function returns a key and a
  `transaction_result(key id, integer success, string data)` event follows with that key. Without `PERMISSION_DEBIT` (the sandbox grants the owner's permissions at once, as for every permission, unless the `permissions` option says otherwise) the
  call logs a `debug` line and fails with `MISSING_PERMISSION_DEBIT` (the debug wording is the sandbox's). Other failures: `INVALID_AMOUNT` (0 or less), `INVALID_DESTINATION` (not a key),
  `LINDENDOLLAR_ENTITYDOESNOTEXIST` (the key of an object; objects cannot be paid). Success gives `data` as `<avatar key>,<amount>`. The failure tags and the success format follow the Second Life wiki
  (page "transaction_result"). Each call is a `linden_dollars` log entry.
  **The `transfers` option** of `lsl_run` (Anafin HUD test) lets a test control the answer, so a script's retry and error handling can be tried: a list of at most 64
  entries `{"result": ..., "delay": ...}`, used in call order by every `llTransferLindenDollars` call of the world that passed the checks above (a call that fails them takes no entry).
  `result` is `ok` (the default), `none` (no `transaction_result` ever comes; the log entry says `result: "none"`) or one of the failure tags `THROTTLED`, `EXPIRED`, `SERVICE_ERROR`,
  `LINDENDOLLAR_INSUFFICIENTFUNDS` (`transaction_result` with `success` 0 and the tag as `data`); `delay` is the simulated seconds until `transaction_result` comes, 0 (the default, at once) to 300
  (the log entry then has `delay`). A reset or a state change does not cancel a delayed answer; a script that does not handle the event when it comes, or has stopped, does not get it. Calls after the list,
  and every call without the option, succeed at once. The list belongs to the world, so a call made in a later `lsl_event` takes the next entry. Example:
  `"transfers": [{"result": "THROTTLED"}, {"delay": 5}]`: the first call fails at once with `THROTTLED`, the second succeeds after 5 simulated seconds, the rest succeed at once.
  **L$ balances** (WP-15, Pingle-Works report after WP-14): the `lsl_run` option `balance` (whole L$, 0 to 1000000000) is the owner's balance, and `balance` on an
  entry of `avatars` is that avatar's. Without any balance nothing is counted and the owner always has enough L$ (as before). With balances, `llGiveMoney` and a
  `llTransferLindenDollars` that passed its checks take the L$ from the object's owner (when counted) and add them to the avatar paid (when counted); too little and
  nothing moves: `llGiveMoney`'s `give_money` entry has result `LINDENDOLLAR_INSUFFICIENTFUNDS`, and `llTransferLindenDollars` gets `transaction_result` with that tag
  (without taking an entry of `transfers`). A `money` input takes the L$ from the payer and gives them to the object's owner; a payer with too little gets an `error` in the
  input entry and no `money` event comes. The answer (of `lsl_run` and `lsl_event`) has `balances`: `[{"name", "key", "balance"}]` for everyone counted. Simulated only.
- **Recorded only:** `llParticleSystem`, `llLinkParticleSystem`, `llTriggerSound`, `llPlaySound`, `llLoopSound`, `llStopSound`, `llPreloadSound`, `llTargetOmega`, `llLoadURL` do nothing but write a
  `recorded_only` entry with the function and its arguments (a list argument as its length). Nothing is played or opened.
  Job A4: when the rules of `llParticleSystem` or `llLinkParticleSystem` hold `PSYS_SRC_TARGET_KEY` (rule 20), the entry also has
  `target` (the key), `target_link` when the key is a prim of the same object (`llGetKey()` gives 1, `llGetLinkKey(n)` gives n)
  and `emitter_link`, the prim that emits (the script's own prim, or the one link of `llLinkParticleSystem`; none for
  `LINK_SET` and the other groups). An empty rule list has `emitter_link` too, so the prim whose particles stop is known.
  The Script Lab panel draws such a chain as a line in the 3D view ([SCRIPT_LAB.md](SCRIPT_LAB.md), "Chain and ribbon lines").
  Step 9b-8 adds 37 more with the same behaviour: `llTriggerSoundLimited`, `llLoopSoundMaster`, `llLoopSoundSlave`, `llPlaySoundSlave`, `llSoundPreload`, `llAdjustSoundVolume`, `llSetSoundQueueing`, `llSetSoundRadius`, `llCollisionSound`, `llSetTextureAnim`, `llSetLinkTextureAnim`, `llOffsetTexture`, `llScaleTexture` (both also keep their values on the faces since steps 13 to 15), `llRotateTexture` (likewise), `llSetCameraEyeOffset`, `llSetCameraAtOffset`, `llSetCameraParams`, `llClearCameraParams`, `llSetLinkCamera`, `llSetPayPrice`, `llSetClickAction`, `llSetTouchText`, `llPointAt`, `llStopPointAt`, `llLookAt`, `llStopLookAt`, `llMakeExplosion`, `llMakeFountain`, `llMakeSmoke`, `llMakeFire`, `llCollisionFilter`, `llPassTouches`, `llPassCollisions`, `llSetRemoteScriptAccessPin` (real since the several-objects job: see "Several objects: giving, remote script load and inventory drop"), `llSetParcelMusicURL`, `llRefreshPrimURL`, `llSetPrimURL`.
- **Land and parcel (second gap list; several parcels since 19 Dec 2026):** without `parcels` in `region` the region is one parcel (x and y from 0 up to 256); with it each parcel answers for its own blocks, and a point in no parcel answers as off the region ([SCRIPT_LAB.md](SCRIPT_LAB.md), "Sensor of 32, Full Region of 20 000 and several parcels"). Off the region: `llGetLandOwnerAt` gives NULL_KEY, `llGetParcelFlags` and `llGetParcelMaxPrims` 0, the list functions `[]`. `llOverMyLand` is 1 for a key the sandbox knows that stands on a parcel of the script's owner, 0 otherwise. `llGetParcelPrimCount` counts the prims of the objects that stand on the parcel (attachments do not): TOTAL without temp-on-rez objects, OWNER and OTHER by the parcel owner, TEMP the temp-on-rez ones, 0 for GROUP and SELECTED; `sim_wide` counts every parcel of the same owner. `llGetParcelMaxPrims` is the region's capacity x the parcel's area / 65536, rounded down, and with `sim_wide` the same for the summed area of the owner's parcels. `llGetParcelPrimOwners` lists owners and prims sorted by key (at most 100), and only for a parcel the script's owner owns (else `[]`). `llGetParcelDetails` skips an unknown PARCEL_DETAILS_* number. Ban list, pass list, `llMapDestination`, `llEjectFromLand` write a `recorded_only` entry; `llReturnObjectsByOwner` and `llReturnObjectsByID` do too and answer 0. `llSetParcelMusicURL` records and stores the address for `llGetParcelMusicURL`. Canned values: name `Sandbox Parcel`, area 65536, 20000 prims (a Full Region), flags 134217803, TP routing 2.
- **Animation overrides (step 9b-8):** `llSetAnimationOverride(state, animation)`, `llResetAnimationOverride(state)` (also `"ALL"`) and `llGetAnimationOverride(state)` need `PERMISSION_OVERRIDE_ANIMATIONS`; without it a debug line says so. An unknown state name gives a debug line. A successful set or reset writes an `animation_override` entry (`op`, `state`, `animation`), and the get answers the stored name, or an empty string.
- **Movement and physics stubs (second gap list, step 6, part 1):** `llMoveToTarget`, `llStopMoveToTarget`, `llPushObject`, `llRotLookAt` and `llVolumeDetect` do nothing but
  write a `recorded_only` entry with the function and its exact arguments, the same way as the step 9b-8 stubs above: no motion model runs, the object never moves or turns, and nothing is simulated of
  target seeking, push, look-at rotation or volume detection. A test script's intent (target, look-at rotation, detect flag) can still be read back from the log. `llApplyImpulse` and `llSetBuoyancy` are
  real functions now (part 3, below), not record only; the vehicle functions are not part of this step (step 7, below).
- **Collision-family events (second gap list, step 6, part 2):** there is still no motion model, so these events never happen on their own; new `inputs` types raise them for testing, with exactly the
  llDetected* data or vector arguments given. `collision` (`phase`: `"start"`, `"end"` or left out for the continuous `collision`; `link`: the prim hit, default the root; `name`/`id`: the other object or avatar, as for `touch`) raises
  `collision_start`, `collision_end` or `collision(num_detected)` (always 1) in the scripts of that prim that handle it, or the root's when none does (collisions are passed on, as touches are). When `id` is an avatar of the `avatars` list, `llDetectedVel` in those events answers that avatar's `velocity` (Anafin HUD test; zero for anyone else, the owner too unless listed). Since job 23 an input (collision, touch or any other) with only the `id` of an avatar of the `avatars` list has that avatar's name in `llDetectedName`; an input's own `name` always wins, and an id that is not listed keeps the owner's name. `land_collision`
  (`phase`: `"start"`, `"end"` or left out for the continuous `land_collision`; `pos`: `[x, y, z]`, the event's own vector argument) and `moving` (`phase`: `"start"` or `"end"`, no detected data: `moving_start`
  and `moving_end` take no arguments) go to every script of the object, as `changed` does. `at_target` (`tnum`, `targetpos`, `ourpos`: the event's own arguments; `llTarget`'s target number is not tracked)
  and `not_at_target` (no fields) likewise go to every script. None of this simulates collisions, gravity or `llTarget`; it only lets a script's handler be tested against given data. Part 3, below, gives
  `moving_start`/`moving_end` a second source (the motion model itself); this manual `moving` input is unchanged.
- **A simple motion model (second gap list, step 6, part 3):** not a physics engine, one `inputs` type and two real functions, for one object at a time. `llApplyImpulse(vector impulse, integer local)`
  changes the object's velocity **at once** by `impulse / mass` (the mass `llGetMass` gives); `local` turns the impulse by the object's root rotation first, as `llSetPos`'s local flag does.
  `llSetBuoyancy(float buoyancy)` stores the value, clamped to 0 (full gravity) .. 1 (floats); other values that Second Life allows are refused here by clamping, not by an error. The new `inputs` type
  `step` (`dt`: seconds, 0 to 60; `object`: as for the other types) advances the model for one object by `dt` simulated seconds: velocity changes by simple gravity (`-9.8` m/s² along z, scaled by
  `(1 - buoyancy)`), then position changes by the new velocity; nothing happens between `step` inputs on its own. `llGetVel` answers the model's velocity (always `ZERO_VECTOR` before this step); in a worn object it answers the wearer's velocity instead: the `velocity` of the object owner's entry in the `avatars` list, `ZERO_VECTOR` when the owner is not listed (Anafin HUD test; the model never moves a worn object, so `llApplyImpulse` and `llSetVelocity` there change nothing `llGetVel` shows). Each
  `step` writes an `input` entry (`dt`, the new `velocity` and `position`), and `llApplyImpulse` writes its own `velocity` entry (`op: "impulse"`, the impulse turned, the mass, the new velocity);
  `llSetBuoyancy` writes a `velocity` entry too (`op: "buoyancy"`). When the object's speed crosses `0.1` m/s (the sandbox's own threshold) a `step` input also fires `moving_start` or `moving_end` itself,
  with a `moving` log entry (`phase`) that says it came from the model, not a manual input. A worn object's `step` does nothing but log a note that the model does not apply to an attachment. An object with keyframed motion (`llSetKeyframedMotion`, below) is moved by its frames instead of by gravity, and its `step` entry also has `keyframed` (`playing`, or `paused_or_ended`) and the new `rotation`. Left out on
  purpose, for a later job: `llMoveToTarget`/`llStopMoveToTarget` stay record only, so the model never seeks a target; `at_target`/`not_at_target` come from the manual inputs and, since the third gap-list run, from `llTarget` targets after a `step` ("Limits, targets and region reads"); `llPushObject`,
  `llRotLookAt` and `llVolumeDetect` stay record only; real collisions from motion (two objects actually touching) are untouched.
- **Vehicle function stubs (second gap list, step 7):** `llSetVehicleType`, `llSetVehicleFloatParam`, `llSetVehicleVectorParam`, `llSetVehicleRotationParam`, `llSetVehicleFlags` and `llRemoveVehicleFlags`
  do nothing but write a `recorded_only` entry with the function and its exact arguments, the same way as the movement stubs above: no vehicle physics is simulated, and the object's position, rotation
  and velocity never change because of these calls. A test script's intent (vehicle type, parameter, value, flags) can still be read back from the log.
- Not done: setting `PRIM_TYPE` on a box, the prim's real shape and face count, touch text, physics and everything that needs a 3D world; they say "not supported yet" where a function is involved. `OBJECT_HEALTH`, `OBJECT_DAMAGE` and `OBJECT_DAMAGE_TYPE` of `llGetObjectDetails` stay 0 and do not read `PRIM_HEALTH` or `PRIM_DAMAGE`.

#### HTTP requests with canned replies (Script Lab step 9b-9)

The sandbox never goes on the network: no request leaves the program. `lsl_run` takes `http` (at most 64), the replies to give:
`[{"url": "https://example.com/api", "method": "GET", "status": 200, "body": "{\"ok\":true}"}]`. Only `url` is needed: the exact URL (case-sensitive), or a prefix that ends in `*`
(`"*"` alone answers every URL); `method` is `GET`, `POST`, `PUT` or `DELETE` (any case; omitted: every method); `status` is 100 to 599 (default 200); `body` is text of at most 65 536 characters (default empty);
`delay` (job 23) is the simulated seconds until the reply comes, 0 to 300 (default 0, at once): from 60 on the reply never comes and the request gets status 499 with an empty body after 60 seconds, as Second Life does for a request that times out (the `http_request` entry then has `result: timed_out`; a reply that comes later has `delay`).
A request gets the first reply in list order that matches its method and URL. The same list is used for a single script and for `objects`, and it is kept for `lsl_event`.

- `llHTTPRequest(url, parameters, body)` checks the URL (it must start with `http://` or `https://`, any case, name a host and have no spaces or control characters) and the parameter list:
  `HTTP_METHOD` (`"GET"`, `"POST"`, `"PUT"` or `"DELETE"`, upper case; default `GET`), `HTTP_MIMETYPE` (default `text/plain;charset=utf-8`), `HTTP_BODY_MAXLENGTH` (0 to 16 384; default 2 048),
  `HTTP_CUSTOM_HEADER` (a name and a value; not `Content-Type`; all custom headers together at most 4 096 characters), `HTTP_USER_AGENT` (no spaces), `HTTP_VERBOSE_THROTTLE`, and `HTTP_VERIFY_CERT`, `HTTP_PRAGMA_NO_CACHE`,
  `HTTP_ACCEPT` and `HTTP_EXTENDED_ERROR`, which are accepted and change nothing here. A request that fails a check writes a `debug` line that starts with `llHTTPRequest:` and says what is wrong, returns `NULL_KEY`
  and raises no event (the sandbox's own wording; Second Life's messages are not documented in full).
- A request that passes returns a request key (`5c11ab00-...`, numbered in the script like the notecard query keys), writes an `http_request` entry and queues `http_response(key request_id, integer status, list metadata, string body)`
  at once (Second Life answers later) in every script of the prim that made the request, as Second Life does. With no matching reply the status is 499 and the body is empty (Second Life gives 499 for a request that
  times out after 60 seconds). A reply body longer than `HTTP_BODY_MAXLENGTH` UTF-8 bytes is cut there (never inside a character) and `metadata` is `[HTTP_BODY_TRUNCATED, <the limit>]`; otherwise `metadata` is empty.
- The throttle of Second Life: at most 25 requests per object in 20 seconds (counted over the last 20 simulated seconds). A request over it returns `NULL_KEY`, writes an `http_request` entry with `result: throttled`
  and, unless `HTTP_VERBOSE_THROTTLE` is `FALSE`, a `debug` line.
- Incoming HTTP (`llRequestURL` and the `http_request` event): "Money, web server and mail" below.
- Not done: the RFC 7807 answers of `HTTP_EXTENDED_ERROR`, status 415 for `HTTP_ACCEPT`,
  the per-owner throttle, and response headers.

#### Sensors (Script Lab step 9b-7)

`lsl_run` takes `avatars` (at most 64), the people the sensors can find: `[{"name": "Ann", "position": [128, 133, 20], "velocity": [1, 0, 0], "rotation": [0, 0, 0, 1], "in_group": true, "key": "..."}]`. Only `name` is needed;
`position` is region metres as for objects (default `[128, 128, 20]`), `key` defaults to `a0000000-0000-4000-8000-000000000001` and so on in list order. The owner always stands at `[128, 128, 20]`, unless an avatar
with the owner's key is listed. Avatars do not move: a scan always sees them where the input put them. The same list is used for a single script and for `objects`. `height` (metres, default 1.8) is for `llGetAgentSize` (second gap list, step 3). `friend` (true or false, default false) says whether the avatar is a friend of the owner, for `llIsFriend` (job 23). `born` (29 Dec 2026) is the day the account was made, `"2009-05-17"`, which `llRequestAgentData(id, DATA_BORN)` answers; without it the day the run starts.

- `llSensor(name, id, type, range, arc)` scans once, now, and queues `sensor(integer num_detected)` (or `no_sensor()` when nothing is found) at once. It finds the avatars (type `AGENT`, 1) and the other objects of the
  world (type `SCRIPTED`, 8; the sensing object itself is never found) that match: `name` exact and case-sensitive (empty: any), `id` (empty or `NULL_KEY`: any), a `type` mask that has the type's bit (a mask of 0, or `ACTIVE` and
  `PASSIVE` alone, finds nothing: the sandbox has no passive or moving objects), within `range` metres (a range of 0 or less finds nothing; more than 96 counts as 96) of the sensing object's position, and inside `arc` radians
  (more than PI counts as PI) of its forward direction (its x axis turned by the root prim's rotation, as set with `llSetRot`; something at distance 0 is always inside). The nearest come first, ties in list order (avatars,
  then objects), and at most 32 are returned (Second Life since 19 March 2024; 16 before). A worn object is where the avatar is, and the wearer is found like anyone else (Second Life may leave the wearer out). Each scan is a `sensor` log entry.
- `llSensorRepeat(name, id, type, range, arc, rate)` does the same every `rate` seconds, the first scan one `rate` after the call (a sandbox choice), at least 0.01 s apart. A new call replaces the earlier repeat; a `rate`
  of 0 or less (or `NaN`) removes it (sandbox choice); `llSensorRemove` removes it; a state change removes it. They write `sensor_set` and `sensor_remove` entries.
- `llDetectedName`, `llDetectedKey`, `llDetectedOwner` (an avatar is its own owner), `llDetectedType` (1 or 8, not the combinations Second Life reports for moving or physical objects), `llDetectedPos`, `llDetectedRot`
  (an object's root rotation), `llDetectedVel` (an avatar's `velocity`; objects do not move, so zero; a `collision` input from a listed avatar gives its `velocity` too) and `llDetectedGroup` (1 for an avatar with `in_group`, else 0) read the list of the `sensor` event. An index out of range
  gives `NULL_KEY`, an empty string, the zero vector, the identity rotation or 0. A touch has one detected avatar with name, key and owner, and `llDetectedPos`, `llDetectedRot` and `llDetectedVel` are that avatar's (issue 649): the owner stands at `<128, 128, 20>` and an avatar of `avatars` has its own `position`, `rotation` and `velocity`; anyone else gives zero. The touch data `llDetectedTouch*` is canned, see "Leftover reads and media". A variable declared without a value starts empty, a `key` as `""`, not `NULL_KEY` (issue 652; believed to be what Second Life does, not checked there).
- Not done: `llDetectedGrab`, passive and physical objects, avatars that move, and the `collision` and `land_collision` events.

#### Answers that are slow, refused or lost (Anafin HUD test, gaps 4 and 6)

In the sandbox every answer from outside comes at once by default: the owner grants every permission, every avatar
is online, the RLV viewer answers every query and every `dataserver` reply comes. Second Life is not like that, so
three options let a test try a script's timeouts, retries and error handling. Without them every answer is the same
as before.

- **`permissions`** of `lsl_run`: how the owner answers `llRequestPermissions`, a list of at most 64 entries
  `{"result": ..., "delay": ...}` used in call order by every request to the owner in the world. `result` is `grant`
  (the default: every permission asked for), `deny` (`run_time_permissions` comes with 0; `llGetPermissions` is then 0
  and `llGetPermissionsKey` the owner) or `none` (the owner never answers the dialog; no `run_time_permissions`
  comes). `delay` (with `grant` or `deny`) is the simulated seconds until the answer comes, 0 to 300: the permissions
  change at that moment, not before. A script reset forgets an answer that is still waiting. Requests after the list
  are granted at once. An avatar sitting on the object still gets `PERMISSION_TRIGGER_ANIMATION` and
  `PERMISSION_TAKE_CONTROLS` at once and takes no entry. The `permissions` log entry has `answer` and, for a late
  answer, `delay`. Example: `"permissions": [{"result": "deny"}, {"delay": 30}]`: the first request is denied, the
  second granted after 30 simulated seconds.
- **Avatars online and offline:** an entry of `avatars` can have `online` (`true` or `false`, whether the avatar is
  online at the start), `login` and `logout` (the simulated second, 0 to 3600, it logs in or out). `online` defaults to
  `true`, or to `false` when the avatar logs in before it logs out; an avatar that is online at the start cannot log
  in first, and one that is offline cannot log out first. An offline avatar is not in the region: `llGetAgentList`,
  the sensors, `llGetAgentInfo` (0), `llGetAgentSize` (`ZERO_VECTOR`), `llKey2Name` (`""`), `llGetDisplayName` and
  `llGetObjectDetails` (an empty list) do not find it. `llRequestAgentData`, `llRequestDisplayName` and
  `llRequestUsername` still answer, with `DATA_ONLINE` `"0"`. The owner can be listed with the owner's key and
  `online: false`: then `llRequestPermissions` to the owner gets no answer (a `permissions` entry says so). Each login
  and logout writes an `avatar` log entry at its time; no event comes, because Second Life tells scripts nothing when
  an avatar logs in or out.
- **`replies`** of `lsl_run`: `{"rlv": ..., "dataserver": ...}`, how the RLV viewer's replies (to `@version`,
  `@versionnew`, `@getstatus` and the other queries, heard on the reply channel) and the `dataserver` replies (to
  `llGetNotecardLine`, `llGetNumberOfNotecardLines`, `llRequestAgentData`, `llRequestDisplayName`, `llRequestUsername`,
  `llRequestSimulatorData`, `llRequestInventoryData` and the experience store) come. Each kind is either one answer
  `{"result": ..., "delay": ...}` for every reply of that kind, or a list of at most 64 answers used in call order
  (after the list: at once). `result` is `ok` (the default) or `none` (the reply never comes); `delay` (with `ok`) is
  the simulated seconds until it comes, 0 to 300. A late RLV reply is heard when it comes, so a listen the script
  closed before then does not hear it. The `rlv_command` entry marks each such reply with `lost: true` or `delay`; a
  `dataserver` reply writes a `reply_lost` or `reply_delayed` entry with its `query` key. Examples:
  `"replies": {"rlv": {"result": "none"}}` (a viewer without RLV: no query is ever answered) and
  `"replies": {"rlv": [{"delay": 20}], "dataserver": [{"result": "none"}]}` (the first RLV reply comes after 20
  seconds, the first `dataserver` reply is lost).
- **Force commands in the panel's log:** an RLV force command (`@attach...=force`, `@detach...=force`, `@tpto...=force`,
  `@sit...=force`, `@setrot...=force` and the like) is accepted but not carried out in the sandbox: its result is
  `retained`. The Script Lab panel's log line then says, for each one, `force command @detach:hat=force was accepted
  but is not carried out in the Script Lab sandbox`. Nothing is said to the script in chat, because a real RLV viewer
  sends no reply to a force command. A late or lost RLV reply is marked in the log line too: `(comes after 2.5 s)` or
  `(lost: the script never hears it)`.

#### RLV restrictions stop the avatar's inputs, and who controls RLV (3 December 2026, RLVa source 4 December 2026)

A restriction held in the sandbox now stops the matching input of the owner (the avatar who wears the RLV viewer):
chat (`@sendchat`, `@sendchannel`, `@sendchannel_sec`, `@sendchannel_except`, `@redirchat`, `@rediremote`,
`@chatshout`, `@chatnormal`, `@chatwhisper`), `touch` (`@interact`, `@touchfar`, `@touchall`, `@touchthis`,
`@touchworld`, `@touchhud`, `@touchattach`, `@touchattachself`, `@touchattachother`, with `@touchme` as an
exception), `sit` (`@interact`, `@sit`, `@sittp`, `@touchfar`; `@unsit` and `@standtp` while seated),
`stand` (`@unsit`), `attach` (`@addattach`, `@detach:<point>`) and `detach` (`@detach`, `@detach:<point>`,
`@remattach`). The input's log entry then has `blocked` (plain words: the command, the object key that holds it,
and what did not happen) and nothing reaches a script; a changed chat line has `changed`, `sent_on` (the channels of
`@redirchat`/`@rediremote`), `sent_as` (the new volume) or `sent_text` (what was heard instead: `...` or a shortened
emote under `@sendchat`, which does not stop the line). Inputs of other avatars are never stopped. In a world of
several objects (`objects`), an object without `attached` is rezzed: its RLV lines run as RLVa runs them for the
owner's own rezzed object, its `rlv_command` entry has `"worn": false`, and `warnings` has `rlv-rezzed`. A world of
one object counts it as worn. An object with another `owner` never reaches the viewer (an `rlv_command` entry with
`error`); it needs the relay. The rules and where they come from: [SCRIPT_LAB.md](SCRIPT_LAB.md), "RLV restrictions
that stop the avatar, and who controls RLV".

#### The built-in RLV relay (job 23)

`lsl_run` takes `rlv_folders` (optional, Kokua findings of 3 December 2026): the #RLV shared folder, as
`{"folders": [{"name": "PinglyTest", "items": [...], "folders": [...]}]}` (the root may have `items` too). An item is
`{"name": "ting", "point": "right hand", "worn": false, "object": "<object name or key>"}`; `point` is an attachment
point name or a number from 1 to 55 (default 1), `object` an object of the run (a name becomes its key). At most 256
folders, 512 items, 16 levels, names of 1 to 63 characters without `/`, `,` or `|`. Without it the folder of the RLV
state is emptied (kept with `keep_rlv`). `@getinv`, `@getinvworn`, `@findfolder(s)` and `@getpath(new)` answer from it
and the folder force commands (`@attach`, `@attachall`, `@detach:<folder>`, `@detachall`, `@detachme`, `attachthis` ...)
change what is worn ([SCRIPT_LAB.md](SCRIPT_LAB.md), "Kokua findings in the sandbox"). With `objects`, the answer's
`warnings` holds one entry with `code` `rlv-rezzed` for each rezzed object that sent RLV lines.

`lsl_run` takes `relay` (optional): `true` puts a simulated RLV relay on the owner, `false` or no option puts none
(as before). `{"mode": "auto"}` is the same as `true`; `{"mode": "deny"}` refuses every object; `{"mode": "ask",
"answers": ["accept", "decline", ...]}` asks the avatar once per object through a simulated dialog and takes the next
answer (at most 64; when the list is used up the answer is `decline`, as if nobody pressed a button). The relay
answers the relay protocol (1.100, with the ORG core x-tension 0003), written from the protocol's description; no
relay's code was copied. Traps, capture guns, furniture and capture HUDs can be tested with it without putting a relay
script on a worn object.

- A controller says on channel `-1812221819` (whisper, say, shout or region say, within reach of the avatar at
  128, 128, 20), or sends with `llRegionSayTo` to the owner's key (any distance), `<ident>,<avatar key>,<command>|<command>...`.
  Exactly two commas; another avatar's key or another number of fields is ignored (a `relay` log entry with `ignored`
  says why). The wildcard key `ffffffff-ffff-ffff-ffff-ffffffffffff` counts as the avatar's key (ORG core).
- For every command the relay answers the sender alone, on the same channel, from the object `RLV Relay`, with
  `<ident>,<controller key>,<command>,<answer>`: `!version` `1100`; `!implversion` `PinglyMotion Script Lab relay 1`;
  `!x-orgversions` `ORG=0003`; `!release` `ok` (every restriction of that controller is lifted and it must be accepted
  again next time); `!pong` gets no answer; any other `!` command `ko` (ORG core; `!handover` and `!who` are unsettled
  in the protocol and refused); an `@` command `ok` or `ko` from the RLV core; anything else `ko`.
- **Restrictions per controller:** the RLV core holds each restriction under the controller's key, so `rlv_state`, the
  answer's `rlv.state.objects` and the panel show which object holds what (in Second Life the viewer sees the relay as
  the holder). A query such as `@version=2222` is answered by the viewer on its own channel, as the owner, to the
  controller.
- **Ask or accept:** a command that sets a restriction (`=n`, `=add`), forces something (`=force`) or asks a query other
  than `@version`, `@versionnew`, `@versionnum` and `@versionnumbl` needs the controller to be accepted first; lifting
  (`=y`, `=rem`) and `@clear` never do. The choice holds until the controller's `!release`.
- **Inputs** (for `inputs` of `lsl_run` and for `lsl_event`): `relay_release` is the avatar freeing herself from the
  relay's menu: every controller is freed and told `release,<controller key>,!release,ok` (the protocol defines no
  safeword; this is the sandbox's choice). `relay_ping` is the reachability check (ORG core): every controller that
  holds a restriction gets `ping,<controller key>,ping,ping`, and each one that is not reachable (its object is no
  longer in the world, for example deleted with `llDie`, or stands beyond shout range, 100 metres, of the avatar) is
  freed at once. The protocol sets no time for an answer, so no time-out is simulated; a `!pong` is logged with a note
  (the relay never drops restrictions on its own, so there is nothing to put back). A relay input without a relay writes an `input` entry with an `error`.
- **The answer** of `lsl_run` and `lsl_event` has `relay` when one is worn: `mode`, `key` (the relay's object key),
  `controllers` (`key`, `name`, `trust`: `accepted`, `declined` or `not asked`, and `restrictions`) and, in mode ask,
  `answers_left`. Each message the relay hears writes a `relay` log entry: `from`, `object`, `text`, `commands` (one
  per command: `command`, `reply`, and `asked`, `answer`, `result`, `reason` or `note` when they apply), `replies`
  (`channel`, `text`, `viewer: true` for a query's answer) and `restrictions` (what that controller holds now). The
  inputs write a `relay` entry with `action` (`release` or `ping`), `freed` and, for ping, `pinged`.
- Not done: `!handover`, `!who` and the other ORG x-tensions, a time-out for the ping, the relay's
  own menu, and a relay worn by another avatar. The simple relay script `examples/objects/RLV_relay/relay.lsl` still
  runs as before, with or without the built-in relay.

#### Controls (Script Lab step 9b-6)

A new input type `control`, for `inputs` of `lsl_run` and for `lsl_event`: `{"at": 2, "type": "control", "levels": ["forward", "left"], "edges": "forward", "id": "<avatar key>"}` says which keys the avatar
holds now (`levels`) and which just changed (`edges`). Each is a name (`forward` or `fwd`, `back`, `left`, `right`, `up`, `down`, `rot_left`, `rot_right`, `lbutton`, `ml_lbutton`; also written `CONTROL_FWD`), a list of names,
or the `CONTROL_*` flags as a whole number; at least one must not be empty. `id` and `name` default to the owner. The log has an `input` entry (`input`: `control`, `id`, `levels`, `edges`).

- `llTakeControls(controls, accept, pass_on)` needs `PERMISSION_TAKE_CONTROLS` (an avatar sitting on the object gets it at once, the owner as for every permission); without it a `debug` line
  `Script trying to take controls but PERMISSION_TAKE_CONTROLS permission not set` is logged (the wording is the sandbox's) and nothing is taken. A taken set replaces the earlier one; `llReleaseControls` clears it.
  Each is a `controls` log entry (`take` with `controls`, `accept`, `pass_on`; `release` only when something was held).
- The `control(key id, integer level, integer edge)` event goes to a script that holds controls, has the permission from that avatar, and whose taken controls the input touches; `level` and `edge` are cut to the
  controls the script took (Second Life's exact filtering with `accept` false is not simulated: `accept` and `pass_on` are only recorded). A script that did not take the control, or holds the permission from another avatar, gets nothing.
- Not done: the avatar's movement itself (nothing moves), the repeat of `control` while a key is held (send one input for each change), and camera permissions (`llTakeCamera` is recorded only, see "Obsolete functions and remote data").

#### Sitting and pose balls (Script Lab step 9b-5)

Two input types, for `inputs` of `lsl_run` and for `lsl_event`: `sit` (`{"at": 1, "type": "sit", "object": "chair", "link": 2, "id": "<avatar key>", "name": "<avatar name>"}`) puts an avatar on a prim
of an object (`link` 1 to the prim count, default the root; `id` and `name` default to the owner), and `stand` (`{"type": "stand", "id": ...}`; `object` is optional: without it the avatar's object is used)
takes it off. Each is an `input` entry (`input`: `sit` or `stand`, `id`, `name`; for `sit` also `on_target`, true when the avatar took the prim's sit target) and every script of the object gets `changed`
with `CHANGED_LINK` (32). An avatar that is already sitting, a `stand` of an avatar that does not sit on the object, a link the object does not have and a 17th avatar on one object (16 at most) are an `input`
entry with an `error`. The answer's `objects` entries have `sitters` (`key`, `name`, `link`, `on_target`) while someone sits.

- **Sit targets:** `llSitTarget(offset, rotation)` sets the sit target of the script's prim and `llLinkSitTarget(link, offset, rotation)` that of a prim by link number (the `LINK_*` values reach the prims they name);
  an offset and rotation that are both zero (rotation with x, y and z zero) remove it. Each call is a `prim` entry with `op` `sit_target` (`set`, `offset`, `rotation`). An avatar takes a prim's sit target when it has one and
  no one else sits on it; otherwise it sits on the prim without a target (as in Second Life) and `llAvatarOnSitTarget` does not name it. `llAvatarOnSitTarget` is the avatar on the script's prim's target (`NULL_KEY` when none),
  `llAvatarOnLinkSitTarget(link)` that of one link (`NULL_KEY` for a link the object does not have or a set of links). The sit position and the avatar's real place are not simulated, and the 3D view is not touched.
- **`llGetNumberOfPrims`** counts the avatars that sit on the object, as Second Life does. `llGetLinkNumber` of a one-prim object stays 0 (Second Life gives 1 while an avatar sits on it).
- **`llUnSit(key)`** takes an avatar off the script's own object (no other object; a key that does not sit there does nothing) and writes an `unsit` entry; every script of the object gets `changed` with `CHANGED_LINK`.
  Second Life also asks for the right to do it (object owner or land owner); the sandbox does not.
- **Permissions of a sitter:** `llRequestPermissions` on an avatar that sits on the object grants `PERMISSION_TRIGGER_ANIMATION` and `PERMISSION_TAKE_CONTROLS` at once (as Second Life does for sitters); the other bits
  are not granted, and when none is left nothing is granted and no `run_time_permissions` comes. The `permissions` entry says so. The owner still gets everything at once, any other key nothing. So the usual pose ball works:
  `changed` with `CHANGED_LINK`, `llAvatarOnSitTarget`, `llRequestPermissions`, `run_time_permissions`, `llStartAnimation`. Standing up does not stop the animation or take the permission away here: the script
  must stop it itself (in Second Life the animation stops when the avatar stands).
- **`llGetAnimationList(key)`** lists the keys of the animations this script started for that avatar (the avatar it holds permissions for) and has not stopped; an animation in the inventory (type `animation`) gives its
  key, any other name a key made from the object's key and the name. The avatar's own animations (standing, sitting) are not in the list. **`llGetAnimation(key)`** answers `Sitting` for an avatar sitting on any object of the
  world, `Standing` for the owner, and an empty string for any other key. **`llGetAgentInfo(key)`** answers `AGENT_SITTING | AGENT_ON_OBJECT` (0x30) for a sitting avatar, plus `AGENT_ATTACHMENTS` (2) for the owner
  while any object of the world is worn, and 0 for everyone else (walking, flying, typing and the other flags are never set).
- Not done: the avatar's position and rotation on the sit target, `llSitOnLink`, `llGetObjectPrimCount`, touch-to-sit (`llSetClickAction`), sit-text display, stand-up stopping animations, and the `control` event (the next step).

#### Inventory, notecards and rezzing (Script Lab step 9b-4)

An object holds the inventory the request gives it, and nothing else: no file is read. Give `inventory` inside an object of `objects`, or at the top of the
request with `source`: a list of at most 224 items `{name, type, key, lines}`. `name` is 1 to 63 characters (each item its own); `type` is `texture`, `sound`,
`landmark`, `clothing`, `object`, `notecard`, `script`, `bodypart`, `animation`, `gesture`, `setting` or `material` (also written `INVENTORY_NOTECARD`, any case;
omitted when `lines` is given, which means a notecard); `key` is the asset key (default: the MD5 of the object's key, `/` and the name, written as a key, so it is
the same in every run); `lines` is a notecard's list of text lines (at most 2000 lines and 65536 characters per notecard, 131072 per object). The object's scripts
are in the inventory too, as type `script` (an item may not have a script's name). The answer's `objects` entries list the inventory as it is at the end (`name`, `type`).

- `llGetInventoryNumber(type)` counts the items of that type (`INVENTORY_ALL`, -1, counts every item; a type with no items, or an unknown number, gives 0).
  `llGetInventoryName(type, index)` lists them sorted by name, upper and lower case alike, and gives an empty string for an index out of range (also a negative one).
  `llGetInventoryType(name)` gives the type or `INVENTORY_NONE` (-1; the name must match exactly). `llGetInventoryKey(name)` gives the item's key or `NULL_KEY`.
  Every item counts as full permission here: Second Life gives `NULL_KEY` for an item the script may not read.
- `llGiveInventory(destination, name)` writes a `give_inventory` entry: `given` to the owner's avatar (or the owner of any object of the world) and to another object of
  the world (the item is copied into that object's inventory and every script there gets `changed` with `CHANGED_INVENTORY`), `not_found` when this object has no such item,
  `unknown_target` for a key the sandbox does not know (including `NULL_KEY`), `name_exists` when the receiving object already has an item of that name (Second Life would rename
  the item). The item stays in the giver (Second Life keeps a copy-permission item, too). `llGiveInventory` does not sleep here (Second Life sleeps 2 seconds).
- `llRemoveInventory(name)` removes the item (a missing name does nothing, as in Second Life) and every script of the object gets `changed` with `CHANGED_INVENTORY`;
  an `inventory` entry is logged. Removing the running script itself stops the script as "not supported yet". Removing another script only removes the item: that script keeps running here.
- `llGetNotecardLine(name, line)` and `llGetNumberOfNotecardLines(name)` return a query key (`5c11ab00-...` numbered in the script, with a second group of its own for each script, so copies of an object never make the same key; like every `llGenerateKey` and
  `llTransferLindenDollars` key) and queue `dataserver(key query, string data)` at once (Second Life answers some time later): the line (cut at 255 bytes, never in the middle of a
  character), `EOF` (`"\n\n\n"`) for a line past the end or a negative one, or the line count as text. A name that is missing or is not a notecard gives a `debug` line
  `Couldn't find notecard <name>` and `NULL_KEY`, and no event. The queue holds 64 events, so asking for more than 64 lines at once drops the rest (`event_dropped`), as Second Life does.
- `llRezObject(name, position, velocity, rotation, param)` and `llRezAtRoot` need an item of type `object` (else a `debug` line `Couldn't find object '<name>'`) and a position
  within 10 m of the rezzing object (exactly 10 m is fine; farther gives a `rez` entry with `result: too_far` and nothing else). On success the entry has the new object's key and
  the rezzing script gets `object_rez(key)`. An item without `scripts` stays as before: the rezzed object is only a key, it does not run, has no `on_rez` and does not appear in
  the world. An item with `scripts` becomes a live object (WP-09, next section). The sandbox does not check the other limits of Second Life (the region's object limit, the rez throttle).
- Not done: `llGetNotecardLineSync` and `llGetInventoryAcquireTime`. Giving a list, loading a script into another object and inventory drop: the next section.

#### Objects that are rezzed, taken and rezzed again (WP-09 parts 1 and 2)

An `inventory` item of type `object` can hold scripts. Then it becomes a live object when a script rezzes it, and the owner can take it and rez it
again. Every answer here is `simulated`; nothing was compared with Second Life yet.

- **The item.** `{"name": "Carrot", "type": "object", "scripts": [{"name": "Carrot", "source": "..."}], "linkset_data": {"kind": "carrot"}}`. `scripts`
  holds 1 to 256 scripts (`name`, `source` and optional `link`; in a pinglyscript test file `file` instead of `source`), at most 256 in the object items of one
  inventory, all compiled before the run starts (a script that does not compile stops the request). Optional: `linkset_data` (names and text values, at
  most 131072 bytes), `prims` (default the highest `link`), `description` and `state_entry` (default false, see below); these are refused on any other
  item. Every item (WP-09 parts 3 and 4) can give its permissions: `copy` (default true; false: the item leaves the inventory when it is rezzed or
  given, and the holder's scripts get `changed` with `CHANGED_INVENTORY`), `modify`, `transfer` and `next_owner`; see "Objects that are copied and given".
- **Rez.** `llRezObject`, `llRezAtRoot` and `llRezObjectWithParams` of such an item make a new object after the scripts of that moment have run: a new key
  (`c0ffee00-0000-4000-9000-...`, numbered in the run), the rezzer's owner, the item's name (`llGetObjectName`), its description and Linkset Data, at the
  rez position. Its scripts count as scripts that ran before the item was taken: they enter the default state **without** `state_entry` and get
  `on_rez(start_param)`. The sandbox does not know what they did before, so their globals have their starting values and they have no listens and no
  timer; a script that needs set-up does it in `on_rez` (or calls `llResetScript` there, as many Second Life scripts do). An object item that holds a
  real object (taken by the owner and dropped into the rezzer with a `drop` input with `"item_type": "object"`, derezzed into it, or given to it)
  comes back with the state it had, as in Second Life (the project owner's run of 5 Dec 2026: globals, listens and the remembered key were kept):
  `state` `kept` in the `rezzed` entry. With `"state_entry": true` the
  scripts start as if made at that moment: `state_entry`, then `on_rez`. `llGetStartParameter` gives the start parameter, `llGetStartString` the
  `REZ_PARAM_STRING`, `llGetObjectDetails(key, [OBJECT_REZZER_KEY])` and `llDetectedRezzer` the rezzing object. The rezzing script gets `object_rez(key)`
  once the object exists, so a sensor in `object_rez` finds it. The log has a `rezzed` entry (`object`: the new object's handle, `key`, `item`, `by`: the
  rezzing object or `owner`, `param`, `scripts`, `state`: `ran_before`, `new` or `kept`). The handle is the name in logs, inputs and the answer's
  `objects`: the item's name, or the name with a number (`Carrot 2`) while another object has it; an input may name such a handle.
- **Die.** `llDie` deletes a rezzed object as any other. `llDerezObject(key, DEREZ_DIE)` from the object that rezzed it deletes it too (its scripts stop).
- **Take.** An input `{"type": "take", "object": "Carrot"}`: the owner takes the object into the owner's inventory. Only the owner, only an object that is
  not worn (a worn one is taken off with `detach`) and not linked. The object keeps its Linkset Data and the whole state of its scripts (globals, state,
  listens, timer, waiting events), frees its URLs, and its sitters stand up. While taken its scripts run nothing and hear nothing, sensors and
  `llGetObjectDetails` do not find it, and inputs to it are refused. A `take` entry is logged (`object`, `key`, `item`, `to`: `owner`); the answer's
  `objects` entry has `taken: true`. The item gets the object's name, with a number when the inventory has that name already (`Carrot 1`).
- **Rez again.** An input `{"type": "rez", "item": "Carrot", "position": [130, 128, 20]}` (position optional: where it was taken): the owner rezzes the item
  from the owner's inventory. The object comes back with a new key and the item's name, and every script gets `on_rez(0)` (a person rezzed it) with its
  state as it was; a timer that fell due while it was taken fires once, then keeps its interval. Only objects taken or given there are in an avatar's
  inventory. With `name`/`id` an avatar of `avatars` rezzes from their own inventory (part 4). A copyable item stays in the inventory (part 3).
- **Back into the rezzer.** `llDerezObject(key, DEREZ_TO_INVENTORY)` from the object that rezzed it puts the object, with its state, into the rezzer's
  inventory as an `object` item (with a number when the name is taken, `Carrot 1`); the rezzer's scripts get `changed` with `CHANGED_INVENTORY` and a
  `take` entry is logged with `to`: the rezzer. Rezzing that item again brings the same object back with a new key and its state.
- **Where the sandbox differs from Second Life** (written down, not guessed): the
  RLV restrictions of a taken object stay with its old key (a real viewer drops them when the object is gone). Nested items inside an object item, the
  rotation and velocity of the rez, temporary objects and the region's object limit are not simulated. The sandbox holds at most 512 objects and 1024
  scripts in all, the deleted and taken ones too; past that a rez gives `result: sandbox_limit` with a `note` (Second Life would have rezzed it).

#### Objects that are copied and given (WP-09 parts 3 and 4)

Copy and give with a real owner change, so shop, vendor and gift scripts can be tested without a second account. Every answer is `simulated`; the
project owner's run of `tools/firestorm/lsl_questions_lifecycle.lsl` in Firestorm (5 Dec 2026) is the comparison so far (copy, rez by an object, give
to a second avatar). Test files: `tests/tst_lslgive.cpp` and `tests/pinglyscript/give.json`.

- **Permissions.** An object of `objects` and any `inventory` item can give `copy`, `modify` and `transfer` (true or false, default true: what the owner
  may do) and `next_owner`: `{"copy": false, "modify": false, "transfer": true}` (the default, as Second Life gives a new object). So can a run with
  one `source` (at the top) and a script in `scripts` of an object. A script without its own has the permissions of its object (8 Dec 2026), so
  `"next_owner": {"copy": true, "modify": true, "transfer": true}` on the object makes a full-permission product such as OpenCollar, whose scripts
  check `llGetInventoryPermMask(llGetScriptName(), MASK_NEXT)` at start, quiet (`tests/pinglyscript/perms_full.json`, `perms_scripts.json`). When the owner changes
  (a give to another avatar, `llTransferOwnership`), the owner keeps only what the next owner was allowed. `llGetObjectPermMask`,
  `llGetInventoryPermMask` and `OBJECT_PERMS` answer from them (`MASK_BASE` and `MASK_OWNER` the owner's, `MASK_NEXT` the next owner's with `PERM_MOVE`,
  `MASK_GROUP` and `MASK_EVERYONE` nothing).
- **Copy.** An input `{"type": "copy", "object": "Box"}`: the owner copies the object, as shift-drag in Second Life. Only the owner, only an object in
  the world that is not worn or linked, and only with copy permission. The copy stays at the same place with a new key and a new handle (`Box 2`), the
  same name, description, Linkset Data, prims, inventory and permissions. Its scripts start again at once, as in Second Life (measured by the project
  owner in Firestorm on 5 Dec 2026, `reference/lsl/firestorm_lifecycle_2026-12-05.lslref`): a `reset` entry, then `state_entry` with the globals at
  their starting values and no listens, timer, sensor or permissions; the Linkset Data stays. No script gets `on_rez`. The object the owner drags on
  keeps its key and its whole state. A `copied` entry is logged (`object`: the copy's handle, `key`, `from`, `scripts`, `state`: `restarted`).
- **Rezzing a copyable object.** Rezzing an item that holds an object (taken, derezzed or given) leaves the item in the inventory when it has copy
  permission: the item then holds a copy in the state of that moment, so every rez is a new object with that state. A no-copy item leaves the inventory.
- **Avatar inventories.** The owner and every avatar of `avatars` have an inventory in the sandbox; it holds only objects (what is taken, given or
  transferred). The answer's `inventories` lists those that hold something: `[{name, key, items: [{name, type, stored, copy, transfer}]}]`.
- **Give.** An input `{"type": "give", "item": "Carrot", "to": "Bob"}` (`name`/`id`: the giver, default the owner; `to`: the owner or an avatar of
  `avatars`, by name or key, who must be online): the item goes to that avatar's inventory. It needs transfer permission; a copyable item stays with the
  giver too (the receiver gets a copy in the same state), a no-copy item moves. The receiver's item has the next owner's permissions.
- **`llGiveInventory` of an object to an avatar.** To the owner or an avatar of `avatars` the object item lands in that inventory, so a vendor can be
  tested: the buyer touches, gets the item, and rezzes it with a `rez` input with the buyer's `id`. To another owner the item needs transfer permission
  (otherwise `result: no_transfer` and nothing is given); a no-copy item leaves the giver (its scripts get `changed` with `CHANGED_INVENTORY`).
  Other item types to an avatar are logged as given, as before.
- **New owner.** An item that came to another owner gives its scripts `changed(CHANGED_OWNER)` after `on_rez` when the new owner rezzes it (the wiki:
  "in the new object when it is first rezzed"); the object belongs to the avatar who rezzed it (`llGetOwner`, `owner` and `owner_name` in the answer's
  `objects`).
- **`llTransferOwnership(agent, flags, [])`.** Answers `TRANSFER_OK` (0), `TRANSFER_BAD_OPTS` (-1, a flag other than `TRANSFER_FLAG_TAKE` and
  `TRANSFER_FLAG_COPY`), `TRANSFER_NO_TARGET` (-2, the agent is not the owner or an online avatar of `avatars`), `TRANSFER_THROTTLE` (-3, a transfer of
  this object waits already: a sandbox choice), `TRANSFER_NO_PERMS` (-6, no-transfer, or no-copy with `TRANSFER_FLAG_COPY`) or
  `TRANSFER_NO_ATTACHMENT` (-7). The change comes after the scripts of that moment have run: flags 0 change the owner in place and the scripts get
  `changed(CHANGED_OWNER)`; `TRANSFER_FLAG_TAKE` puts the object into the new owner's inventory (the event comes when they rez it);
  `TRANSFER_FLAG_COPY` puts a copy there and the object stays with its owner. An avatar with `"accepts_objects": false` refuses: nothing changes and
  no `changed` event comes (the only sign Second Life gives a script). Log entries: `ownership` (`op` `transfer` with `result`, `copy` or `refused`) and
  `owner_changed` (`object`, `key`, `owner`, `owner_name`, `how`: `transfer`, `transfer_take`).
- **Expectations.** `owner` and `inventory` (pinglyscript test files and the `expect` option): [SCRIPT_CLI.md](SCRIPT_CLI.md), "Test files for `run`".
- **Where the sandbox differs from Second Life:** the receiver never has to accept a give (only `accepts_objects` for `llTransferOwnership`); script
  permissions granted by the old owner are kept after an owner change; no-transfer items inside a transferred object are not removed; group
  ownership, deeding, selling (`llSetClickAction` buy) and "take copy" are not simulated; `llGiveInventoryList` gives an avatar nothing it keeps (only logged), while `llGiveAgentInventory` gives the objects like `llGiveInventory` ([LSL_GAP_FUNCTIONS.md](LSL_GAP_FUNCTIONS.md));
  linked objects are not copied. Every copy counts against the 64 objects and 128 scripts of the sandbox (a copy left in an inventory too).

#### Several objects: giving, remote script load and inventory drop (Script Lab gap list)

Between objects of the same `lsl_run` world these do what Second Life does; for anything else the sandbox only logs.
The forced delay is simulated (3 seconds after `llGiveInventoryList` and `llRemoteLoadScriptPin`, 0.2 after `llSetRemoteScriptAccessPin`; see "Forced delays").

- An inventory item (in `inventory`, see above) may also have `creator` (a key) and `description` (at most 127 characters), and a landmark a `position` (three numbers; steps 13 to 15, see "Ray casts, land, landmark data, texture reads, scale factor and object animations").
  **`llGetInventoryCreator(name)`** gives `creator`, or the key of the owner of the object that holds it when none is given; an item given with
  `llGiveInventory` or `llGiveInventoryList` keeps the giver's answer, so the receiver sees the giver's owner. **`llGetInventoryDesc(name)`** gives
  `description` (empty by default). For a missing item both log the `debug` line `No item named '<name>'` and give `NULL_KEY` and an empty string
  (the wiki says an error is shouted, but gives neither its text nor the return value).
- **`llGiveInventoryList(target, folder, list)`** gives every item of the list this object has (other list entries than strings and keys are skipped, a
  name twice counts once) and writes one `give_inventory_list` entry. To another object of the world: no folder is made, each item it does not have
  yet goes into its inventory (names it has already are listed under `name_exists`; Second Life would rename them) and its scripts get one `changed`
  with `CHANGED_INVENTORY` for the whole list. To the owner's avatar (or the owner of any object): `given` and nothing else (the folder is only logged).
  Missing items are listed under `missing` (Second Life shouts an error whose text the wiki does not give); with no item found the result is `not_found`.
- **`llSetRemoteScriptAccessPin(pin)`** sets the object's pin for remote loading; 0 (the start) turns remote loading off. The sandbox keeps one pin per
  object, where Second Life keeps one per prim. A `remote_pin` entry says whether loading is on; the pin is not logged.
- **`llRemoteLoadScriptPin(target, name, pin, running, start_param)`** copies a script of this object into another object of the world and writes a
  `remote_load` entry. The sandbox has code only for the object's own scripts (the ones given with `source` or `scripts`), so a script that is only an
  inventory item gives `no_source` and nothing is loaded. The target must have set the same pin, not 0 (else `wrong_pin` and the `debug` line
  `Task <this object> trying to illegally load script onto task <target>!`, Second Life's text). A target worn by another owner gives
  `other_owner_attachment` without a `debug` line (Second Life fails without a word there). The target's own key gives the `debug` line
  `Unable to add item!` and a name that is missing or not a script `Couldn't find script '<name>'` (the sandbox's own text; the wiki gives none);
  neither writes a `remote_load` entry. A key the sandbox does not know gives `unknown_target`. More than 256 scripts in the target or 512 in the
  world give `too_many_scripts`. A loaded script goes into the target's root prim, after its other scripts, and appears in its inventory; a script
  of the same name is replaced (`replaced`: it starts again with fresh memory). It is added once the scripts running at that moment have finished,
  at the same simulated time. With `running` not 0 it gets `state_entry` (no `on_rez`); with 0 it waits until another script of the prim calls
  `llSetScriptState(name, TRUE)`, then gets `state_entry`. `llGetStartParameter` in it gives `start_param` until the script resets, then 0. The
  target's other scripts get `changed` with `CHANGED_INVENTORY`.
- **`llAllowInventoryDrop(add)`** lets anyone drop items into the object (`allow_drop` entry). In a linkset only the root prim's call counts; a
  child prim's call is ignored (with a `note`). A new input type `drop`, for `inputs` of `lsl_run` and for `lsl_event`, drops an item:
  `{"at": 1, "type": "drop", "object": "box", "item": "Gift", "item_type": "texture", "name": "Ann", "id": "<avatar key>"}` (`item` is needed, 1 to 63
  characters; `item_type` as an inventory `type`, default `notecard`; no `name` and `id`: the owner). The owner may always drop, and the scripts get
  `changed` with `CHANGED_INVENTORY`. Anyone else only after `llAllowInventoryDrop(TRUE)`, and then the scripts get `changed` with
  `CHANGED_ALLOWED_DROP` (64); a script from them is refused with `Not permitted to edit this!` (Second Life wiki). The dropped item's creator is
  the avatar who dropped it. A name the object already has is refused (`name_exists`; Second Life would rename the new item). The `input` entry
  has `item`, `item_type`, `id`, `result` (`dropped`, `refused` or `name_exists`), `change` when dropped, and `error` when not.
  With `"item_type": "object"` and an object of that name in the dropping avatar's inventory (taken, given or derezzed there, WP-09) that object goes
  in with the state of its scripts, as dragging it from the inventory does in Second Life; rezzed by the object later it keeps that state. A copyable
  item stays in the avatar's inventory too, a no-copy item moves; into another owner's object it needs transfer permission (`refused`) and gets the
  next owner's permissions. The `input` entry then has `from_inventory` true and `stored` true (`result` `sandbox_limit` when no copy fits).

#### The events on_rez and changed (Script Lab step 9b-2, issue 314)

- `on_rez(integer start_param)` is raised once when an object starts, after its `state_entry` and before `attach` (for a worn object).
  The parameter is the object's `start_parameter` (default 0; per object in `objects`, or at the top of the request with `source`).
  The log has an `event` entry named `on_rez`. Not as in Second Life: there, a script saved or reset in an object gets `state_entry` only,
  and a rezzed object gets `on_rez`; the sandbox always starts a fresh script, so it gives both, in that order. `llResetScript` runs
  `state_entry` again and does **not** raise `on_rez` again (as in Second Life). A `state` change in `state_entry` empties the event queue,
  so an `on_rez` still waiting is dropped (as with any waiting event).
- `changed(integer change)` comes from an input of type `changed` (in `inputs` and in `lsl_event`): `{"at": 1, "type": "changed", "object": "box", "change": "inventory"}`.
  `change` is a name (`inventory`, `allowed_drop`, `color`, `shape`, `scale`, `texture`, `link`, `owner`, `region`, `teleport`,
  `region_start`, `media`, `render_material`; also written `CHANGED_OWNER`, in any case), a list of names (the flags are added: `["link", "region_start"]` gives 1056), or
  the flags as a whole number (1 to 8191, only known flags). Every script of the object gets the event, in any prim; other objects do not.
  The log has an `input` entry (`input`: `changed`, `change`: the flags) and then the scripts' `event` entries. The event is only the event:
  `llGetOwner`, the prim count and the inventory do not change with it (`owner` does not give the object a new owner). This is a new input type
  for the existing `inputs`; no new control command.

#### Touches (Script Lab, second gap list, step 1)

- A touch input (`inputs` of `lsl_run` and `lab_watch`, or `lsl_event` with `type` touch) raises the three touch events of
  Second Life in order: `touch_start` when the avatar presses the mouse button, `touch` while it is held, and `touch_end`
  when it is let go (Second Life wiki, `touch`, `touch_start`, `touch_end`). `num_detected` is 1 unless the input has `with`.
- `hold` (seconds, 0 to 60, default 0) is how long the touch is held. A touch at `t` gives `touch_start` and `touch` at `t`,
  then `touch` at `t + 0.1`, `t + 0.2`, ... while that is before `t + hold`, and `touch_end` at `t + hold`. So a click
  (`hold` 0) gives `touch_start`, `touch` and `touch_end` at the same time. Second Life raises `touch` about once per
  minimum event delay while the button is held; the fixed 0.1 simulated seconds is a sandbox choice.
- `llDetectedName`, `llDetectedKey`, `llDetectedOwner` (the avatar) and `llDetectedLinkNumber` (the prim touched) work in
  all three events. The log has one `input` entry for the touch (with `hold` when it is more than 0); the later phases
  show as the scripts' `event` entries only.
- The events go to the prim's scripts as described under "Several scripts in one object". The prim and the scripts are
  chosen again for each phase, so a script that changes state while the touch is held gets the events its new state
  handles.
- A touch held past the end of `lsl_run` (or of `lsl_event` with `seconds`) goes on in the next `lsl_event`. `lsl_event`
  with `hold` and without `seconds` runs on at least until the touch is let go.
- `{"command": "lsl_event", "type": "touch", "hold": 1.5}` holds the touch 1.5 seconds: `touch_start`, 15 `touch` events and `touch_end`.
- **Several avatars at once:** `with` (touch only) lists more avatars that touch in the same event, each `{"id": <key>, "name": <optional>}`, at most 7 (8 touch together). The input's own `name`/`id` is the first one, `llDetectedKey(0)`. `touch_start`, `touch` and `touch_end` then get `num_detected` equal to the count and `llDetectedName/Key/Owner/Pos(i)` for each. A name left out is the name of the avatar of the `avatars` list with that key, else the key. They all hold for the same `hold`. For avatars that touch at different times or hold for different times, send separate touch inputs: they work as before (one avatar per event) and may overlap. Dialog buttons from each avatar are separate `dialog` inputs with that avatar's `name` and `id`. Example: `examples/scriptlab/team_station.lsl` with `team_station.pinglytest.json`. Tests: `tests/tst_lsltouch.cpp` and the scenario `example_team_station`.
- Not done: where on the face a click lands (the touch data is canned, see "Leftover reads and media"), and the Live
  page's Touch button holding a touch (it sends a click).

#### Reads and state of the object itself (Script Lab, second gap list, step 2)

Seventeen functions that read or change the script's own object. Where Second Life's behaviour is not documented the
sandbox chooses, and [SCRIPT_LAB.md](SCRIPT_LAB.md) lists those doubts.

- **`llDie()`** stops the calling script at once with a `die` entry; then the object is deleted: its other scripts stop
  (a `die` entry each), sitting avatars stand up, and the answer's `objects` entry has `deleted: true`. A deleted object
  is not heard, not found by sensors, unknown to `llKey2Name`, `llGetOwnerKey` and `llGetObjectDetails`, and no target for
  `llGiveInventory`; an input sent to it is an `input` entry with `error` "The object was deleted with llDie.".
  In a worn object `llDie` does nothing (as in Second Life).
- **`llGetVel()`** is always `ZERO_VECTOR`: nothing moves in the sandbox (later changed: the `step` motion model, and a worn object answers its wearer's `velocity`; see "A simple motion model" above). **`llGetMass()`** adds up the prims as boxes of 10
  lindograms per cubic metre (Second Life's default density, 1000 kg/m3, in units of 100 kg): the root prim with the
  object's scale, each child with its own size (a 0.5 m cube is 1.25). A worn object gives its own mass (Second Life:
  the avatar's).
- **`llSetScale(size)`** sets the script's prim size, each part clamped to 0.01..64 (as the wiki says); in the root it is
  `llGetScale`. It does nothing while `STATUS_PHYSICS` is set. A `prim` entry with `op` `size`, as `PRIM_SIZE`.
  **`llSetLocalRot(rot)`** sets a child prim's rotation relative to the root; in the root prim it sets the object's
  rotation, as `llSetRot`. A `prim` entry with `op` `rotation`. The forced delays are simulated (see "Forced delays").
- **`llGetLinkName(link)`** and **`llGetLinkKey(link)`**: `LINK_THIS` and link numbers; `0` only in a single prim nobody sits
  on. The root has the object's name and key; a child its name (`PRIM_NAME`, default `Object`) and a key made from the
  object's key and its link number (the MD5 of `<object key>/link/<n>`, written as a key, the same in every run); avatars
  sitting on the object are the links after the prims, in the order they sat, with their name and key. Any other
  number (also `LINK_SET` and the like) gives `NULL_KEY`, for `llGetLinkName` too (Second Life wiki).
- **`llDetectedLinkNumber(i)`**: in `touch_start`, `touch` and `touch_end`, the prim touched (a touch input's `link`; 0 in a single prim). A touch on
  a prim without a touch script goes to the root's scripts with the number of the prim touched. Out of range, or in
  an event that is not a touch (such as `sensor`), it is 0.
- **Permission masks:** every object and item counts as made by its owner: `llGetObjectPermMask` and
  `llGetInventoryPermMask` give `PERM_ALL` (2147483647) for `MASK_BASE` and `MASK_OWNER`, 0 for `MASK_GROUP` and
  `MASK_EVERYONE`, `PERM_MOVE | PERM_TRANSFER` (532480) for `MASK_NEXT`; `MASK_COMBINED` changes nothing; another mask
  gives 0. `llGetInventoryPermMask` on a missing item gives 0 and a `debug` line `No item named '<name>'`.
- **`llGetCreator()`** is the owner's key. **`llGetUsername(id)`** is the legacy name of an avatar the sandbox knows (the
  owner, the `avatars` of the request, sitters) in lower case with a dot, without the last name `Resident` (`Ann Smith`
  gives `ann.smith`, `Bob Resident` gives `bob`, the owner `owner`); any other key gives `""`.
- **`llSameGroup(id)`**: every object of the sandbox is set to one group, key `9a0c0000-0000-4000-8000-000000000001`.
  `TRUE` for that key, for any object of the world, and for an avatar with `in_group`; `FALSE` for the owner and other
  avatars, `NULL_KEY` and any other key.
- **`llSetScriptState(name, running)`**, **`llGetScriptState(name)`** and **`llResetOtherScript(name)`** reach the scripts
  in the same prim (Second Life wiki). A name that is not a script of the prim gives a `debug` line `Could not find
  script '<name>'.` (Second Life's text, the owner's chat log of 19 Dec 2026) and, for `llGetScriptState`, `FALSE`. A script that
  is not running keeps its variables, state, listens and timer but gets no events (waiting and new ones are dropped)
  and its timer and sensor wait; running again, they count their interval from then. A script can stop itself (the
  rest of the event still runs; `llGetScriptState` on itself then answers `FALSE`) but not start itself. A stopped script
  (error or limit) counts as not running and is not changed. `llResetOtherScript` resets a running script (a `reset_other`
  entry, then the script's `reset`, `state` and `state_entry`); a script that is not running is not reset; on the
  calling script itself it is `llResetScript`. A change writes a `script_state` entry; the answer's script entries (or a
  single script's object entry) have `running: false` while a script is not running.
- **`llGetObjectDetails(id, params)`** knows the objects of the world (their root prim; not child prim keys and not deleted
  objects) and the avatars (the owner, the `avatars` of the request, sitters). An unknown key gives an empty list.
  Entries of `params` that are not integers are skipped; each unknown flag gives `OBJECT_UNKNOWN_DETAIL` (-1); the flags 50 to 56 give canned values, see "Leftover reads and media". For an object: name, description,
  position, rotation (the root's), velocity and omega zero, owner, group (the sandbox group), creator and rezzer (the
  owner; WP-09: the rezzing object for an object a script rezzed), running and total script counts, script memory (each running Mono script's limit, 65536 unless `llSetMemoryLimit` set less, and an SLua script's used memory rounded up to 4096; the wiki's page OBJECT_SCRIPT_MEMORY), script and character time 0.0,
  prim equivalence and prim count the prims, server, streaming and physics cost 1.0 per prim (canned), root (its own
  key), attachment point, pathfinding type `OPT_LEGACY_LINKSET` (`OPT_OTHER` when worn, `OPT_CHARACTER` after `llCreateCharacter`), physics and phantom (from
  `llSetStatus`; 0 when worn), temp on rez, render weight 0, hover height 0.0, body shape -1.0, last owner `NULL_KEY`,
  click action 0, inventory count (the scripts too), group tag `""`, temp attached 0, attached slots 0, creation and
  rez time the start of the run (`2026-01-01T00:00:00.000000Z` unless `region` gives another `unix_start`), select count 0, sit count, animated count 0, animated slots 0, account level
  -1, material `PRIM_MATERIAL_WOOD`, mass (as `llGetMass`), hover text, its colour and alpha, link number (0 for a single
  prim nobody sits on, else 1), scale. For an avatar (per the wiki where it says): its name, `""` description, where it
  stands, its own key as owner and as root (or the object it sits on), `NULL_KEY` group, creator, last owner and rezzer,
  the scripts in the objects it wears, attachment point 0, `OPT_AVATAR`, render weight -1 (unknown), body shape 0.0,
  attached slots 38 minus the objects it wears, animated slots 1, account level 0, scale, mass, text colour and text alpha zero, and 0 or empty
  for the object-only flags (all canned).

#### The region and the avatars in it (Script Lab, second gap list, step 3)

Twelve functions that read the region and the avatars in it: `llGetRegionName`, `llGetRegionCorner`, `llGround`,
`llWater`, `llGetAgentSize`, `llGetAgentList`, `llRequestAgentData`, `llGetSunDirection`, `llGetTimeOfDay`,
`llGetTimestamp`, `llGetWallclock` and `llGetDate`. Every value is canned: the same in every run, from the region's
settings and the sandbox's simulated clock (seconds since the start of the run), never the computer's clock.

`lsl_run` takes `region` (optional), the settings of the one region every object stands in; each field is optional:

| Field | Default | Meaning |
|---|---|---|
| `name` | `Sandbox` | `llGetRegionName`; 1 to 35 characters |
| `corner` | `[256000, 256000, 0]` | `llGetRegionCorner`: the region's south-west corner in whole metres on the grid (z is 0) |
| `ground` | `20` | `llGround`: the ground is flat, so every offset gives this height (0 to 4096 m) |
| `water` | `20` | `llWater` at every offset (0 to 4096 m; 20 is Second Life's usual water height) |
| `day_length` | `14400` | seconds of one day of the region's sun (60 to 2592000; 14400 is Second Life's default 4 hours) |
| `time_of_day` | `7200` | `llGetTimeOfDay` at the start: seconds since the region's midnight (0 up to `day_length`; 7200 is noon) |
| `unix_start` | `1767225600` | `llGetUnixTime` at the start: UTC seconds since 1970 (2026-01-01 00:00:00 UTC; at most 2000000000) |
| `channel` | `Second Life Server` | `llGetEnv` `sim_channel` and `sim_version` (18 Dec 2026): `Second Life Server`, `RC Magnum`, `RC Ferrari`, `RC LeTigre` or `RC BlueSteel` (version `2026-11-24.45447161591`) or `Luau`, the channel where SLua runs (version `2026-12-10.48634407012`) |
| `land` | none | `mainland`: `agent_limit` 44, `region_product_name` `Mainland / Full Region`, `region_max_prims` and the parcel's prims 22500 (since 29 Dec 2026); `estate`: `agent_limit` and `agent_limit_max` 110, `region_product_name` `Estate / Full Region 30k`, `region_max_prims` and the parcel's prims 30000, `estate_name` `Sandbox Estate`, `estate_id` 1000. Without it `agent_limit` is 40, `Estate / Full Region`, 20000 prims ([SCRIPT_LAB.md](SCRIPT_LAB.md), "Log out and in again") |
| `agent_limit` | none | `llGetEnv` `agent_limit`: the avatars the estate lets in, 1 up to `agent_limit_max` (19 Dec 2026: estates set 110, 50, 40 and 12; mainland stays 44). Read after `land` |
| `product` | `full` | 19 Dec 2026: `full` (`region_product_name` `Estate / Full Region`, `region_max_prims` and the parcel's prims 20000) or `full30k` (`Estate / Full Region 30k`, 30000); 29 Dec 2026: `homestead` (5000) or `openspace` (1000, `agent_limit` 12). Read after `land` and before `agent_limit` |
| `parcels` | none | 19 Dec 2026: 1 to 4096 parcels, each `{"areas": [[x0, y0, x1, y1], ...], "name", "description", "owner", "flags"}`: rectangles in whole metres, multiples of 4 from 0 to 256 (land is 4 by 4 m blocks), that no other parcel holds; `owner` defaults to the objects' owner, `name` to `Parcel N`, `flags` to 134217803; the ID is `5a7d0000-0000-4000-8000-00000000000N` |

The world is kept for `lsl_event`, the region too. An avatar in `avatars` can also give `height` (0.5 to 3 m, default 1.8).

- **`llGetTimestamp()`** is the UTC time `unix_start` plus the simulated seconds, `YYYY-MM-DDThh:mm:ss.ffffffZ` with
  microseconds (`2026-01-01T00:00:01.250000Z` after 1.25 s). **`llGetDate()`** is its date, `YYYY-MM-DD`.
  **`llGetUnixTime()`** is `unix_start` plus the whole simulated seconds.
- **`llGetWallclock()`** is the seconds since midnight in Second Life time, US Pacific time: UTC-8, and UTC-7 in summer
  time from the second Sunday of March at 2:00 to the first Sunday of November at 2:00 (the US rule since 2007). The
  default start is 16:00 on 31 December, so it gives 57600.0.
- **`llGetTimeOfDay()`** is `time_of_day` plus the simulated seconds, modulo `day_length`. **`llGetSunDirection()`** is
  the unit vector `<sin a, 0, -cos a>` with `a = 2 PI * time of day / day_length`: straight down at midnight, east
  (`<1, 0, 0>`) at a quarter of the day, straight up at noon, west at three quarters. A part within 0.000001 of a whole
  number is made whole. Second Life's sun also leans to one side and its sky can be set per parcel; the sandbox's
  sun does not.
- **`llGetAgentSize(id)`** is `<0.45, 0.6, height>` for an avatar in the region (the owner, the `avatars` of the request,
  avatars sitting on an object), and `ZERO_VECTOR` for any other key (objects too). Width and depth are the sandbox's
  choice; Second Life works the size out from the avatar's shape.
- **`llGetAgentList(scope, options)`**: `AGENT_LIST_PARCEL` gives the avatars on the parcel under the script's
  object, `AGENT_LIST_PARCEL_OWNER` those on every parcel with the same owner, `AGENT_LIST_REGION` all, at most 100 (since
  29 Dec 2026; without the `parcels` layout the region is one parcel and all three are the same): the owner first (unless `avatars` lists the
  owner, then in that place), the `avatars` of the request in their order, then avatars sitting on an object that are
  not listed, in the order they sat. Any other scope gives `["INVALID_SCOPE"]`. `options` is not used.
- **`llRequestAgentData(id, data)`** returns a query key and writes a `dataserver_request` entry
  (`{"function": "llRequestAgentData", "avatar", "data", "query"}`); for an avatar in the region the `dataserver` event
  comes at once with: `DATA_ONLINE` `"1"` (`"0"` for an avatar of the `avatars` list that is offline now, which is
  answered too; see "Answers that are slow, refused or lost"), `DATA_NAME` the avatar's name,
  `DATA_BORN` the date of the start of the run (`2026-01-01`) or the avatar's `born`, `DATA_RATING` `"0,0,0,0,0,0"`, `DATA_PAYINFO` `"0"`. Any
  other key, or another `data` number, gets no `dataserver` event. The forced delay (0.1 s) is simulated (see "Forced delays").

#### Money, web server and mail (Script Lab, second gap list, step 4)

Nine functions and three events, all simulated: no L$ moves, nothing goes on the network (no socket is opened), and no
mail is sent. Every value is the same in every run.

- **`llGiveMoney(destination, amount)`** always returns 0, as in Second Life. It writes a `give_money` entry with
  `result`: `ok`; `MISSING_PERMISSION_DEBIT` without `PERMISSION_DEBIT` (also a `debug` line "Script trying to pay L$
  but PERMISSION_DEBIT permission not set", the sandbox's wording); `INVALID_DESTINATION` (not a key);
  `INVALID_AMOUNT` (0 or less); `LINDENDOLLAR_ENTITYDOESNOTEXIST` (an object of the world, not an avatar). The same
  checks as `llTransferLindenDollars`; the sandbox owner always has enough L$.
- **`llEmail(address, subject, message)`** writes an `email_sent` entry and makes the script sleep 20 simulated seconds,
  as Second Life does. Second Life puts a header in front of the message (`Object-Name: <name>`, `Region: <region>
  (<corner x>, <corner y>)`, `Local-Position: (<x>, <y>, <z>)` and an empty line); address, subject, header and
  message together may be at most 4096 bytes. Longer: `result: too_long` and a `debug` line, nothing would be sent
  (the sleep still happens). `bytes` is the count with the header.
- **`llGetNextEmail(address, subject)`** takes the first email in the object's mailbox whose sender and subject match
  (an empty filter matches anything; upper and lower case alike) and raises `email(string time, string address, string
  subject, string message, integer num_left)` in the calling script: `time` is the UTC time the email arrived as text
  (`unix_start` plus the whole simulated seconds, "The region" above), `num_left` the emails still waiting. No match:
  no event. Each call writes an `email_check` entry. Emails come only from `email` inputs; the mailbox holds at most
  100.
- **`llRequestURL()`** and **`llRequestSecureURL()`** return a request key and raise `http_request(request, method,
  body)` in the calling script with `method` `URL_REQUEST_GRANTED` and the URL as `body`: `http://sandbox.invalid:12046/cap/<key>`
  (`https://...:12043/...` for a secure one), without a trailing slash. `.invalid` never resolves (RFC 2606), so the
  URL cannot reach anything. `<key>` is the MD5 of `<object key>/<script name>/url <n>` written as a key, `n` counting
  the URLs that script was given, so a URL is never given twice and is the same in every run. The whole world has 38
  URLs (Second Life's cap per resident; Second Life also counts them per parcel); when they are used the method is
  `URL_REQUEST_DENIED` and the body empty. A `url_request` entry is written.
- **`llReleaseURL(url)`** frees a URL of the calling script (`url_release` entry, `result` `released` or
  `not_found`). **`llGetFreeURLs()`** is 38 minus the URLs held in the whole world. A script reset (`reset` entry with
  `urls_released`), `llDie`, and a `changed` input with `region`, `teleport` or `region_start` (its `input` entry has
  `urls_released`) free the URLs too, as Second Life does on a reset, a region change and a region restart.
- **`llHTTPResponse(request, status, body)`** answers a request from outside: an `http_server_response` entry with
  `result` `sent`, `timed_out` (more than 25 simulated seconds after the request came; Second Life has then answered
  the caller itself) or `unknown_request` (not a waiting request of this script, or already answered). Nothing is sent.
- **`llGetHTTPHeader(request, name)`** reads a header of a waiting request, up to 30 seconds after it came and until it
  is answered; `""` otherwise. Names are lower case (a name with upper case letters finds nothing, as in Second Life):
  `x-script-url` (the URL), `x-path-info` (the path after the URL, before `?`), `x-query-string` (after the first
  `?`), `x-remote-ip` (always `192.0.2.10`, a documentation address, RFC 5737) and the input's `headers` (names made
  lower case; `user-agent` only when the input gives one). Values are cut to 255 bytes.

New input types, in `inputs` of `lsl_run` and in `lsl_event`:

| type | Fields | What happens |
|---|---|---|
| `money` | `amount` (needed: the L$ paid, 1 to 2147483647), `id` and `name` (the payer; default the owner), `object`, `link` (the prim paid, default the root) | the scripts of that prim that have a `money` event get `money(id, amount)`; when none has one, the root's scripts that have one; when no script of the object has one, the `input` entry has `error` (the object cannot be paid). The `input` entry has `id`, `amount`, `name` and `note` |
| `http_request` | `url` (a URL a script got, with any path and query; default the newest URL of `object`), `method` (`GET`, `POST`, `PUT` or `DELETE`, any case; default `GET`), `body` (only for `POST` and `PUT`; cut to 2048 bytes), `headers` (an object of at most 32 names, letters, digits and `-`, with text values) | the script that holds the URL gets `http_request(request, method, body)`; `request` is `c0de0000-0000-4000-8000-<n>`, counted in the world. The `input` entry has `method`, `url`, `body`, `body_truncated_at` (when cut), `request`, and `object` and `script` when the world names them. No script holds the URL: `status` 404 and `error`; a query without a slash after the URL (`<url>?a=1` instead of `<url>/?a=1`): `status` 500, as in Second Life; the script already has 64 requests waiting for `llHTTPResponse`: `status` 503, no event |
| `email` | `address` (the sender, default `sender@sandbox`), `subject`, `body` (the message, at most 4096 characters), `object` | the email waits in the object's mailbox for `llGetNextEmail`; the sandbox raises no event when it arrives. The `input` entry has `address`, `subject` and `waiting` (emails in the mailbox), or `error` when the mailbox is full |

```
{"command": "lsl_run", "source": "...", "inputs": [
   {"at": 1, "type": "http_request", "method": "POST", "url": "http://sandbox.invalid:12046/cap/<key>/items?x=1", "body": "hello"},
   {"at": 2, "type": "money", "amount": 50},
   {"at": 3, "type": "email", "address": "mail1@sandbox", "subject": "Order", "body": "two apples"}]}
{"command": "lsl_event", "type": "http_request"}
```

- Doubts, written down instead of guessed (the sandbox chose): the wording of the `debug` lines, the order of an
  email's header lines, the 100 emails a mailbox holds, that every script of the prim with a `money` event gets a
  payment, and that an email arrives without an event (the `email` event comes only from `llGetNextEmail`).
- Not done: the content type of the answer (`llSetContentType` is only recorded), emails between objects of the world (an `llEmail`
  to `<object key>@lsl.secondlife.com` is only recorded), the pay price dialog (`llSetPayPrice` stays recorded only),
  the URLs lost when an object is taken and rezzed again,.

#### Prim media (Script Lab, second gap list, step 5)

`llSetPrimMediaParams`, `llGetPrimMediaParams` and `llClearPrimMedia` are record only: nothing is fetched or played
and no connection is opened. The media of each face (0 to 5) of the prim the script is in is kept, so a script reads
back what it set. Every call writes a `prim_media` entry. The forced delay is simulated (see "Forced delays").

- **`llSetPrimMediaParams(face, rules)`** returns a `STATUS_*` number. `rules` is `[PRIM_MEDIA_..., value, ...]`. A face
  with no media starts from these defaults: `ALT_IMAGE_ENABLE` 0, `CONTROLS` 0 (standard), `CURRENT_URL` and `HOME_URL`
  empty, `AUTO_LOOP` 0, `AUTO_PLAY` 0, `AUTO_SCALE` 1, `AUTO_ZOOM` 0, `FIRST_CLICK_INTERACT` 0, `WIDTH_PIXELS` and
  `HEIGHT_PIXELS` 0, `WHITELIST_ENABLE` 0, `WHITELIST` empty, `PERMS_INTERACT` 7 and `PERMS_CONTROL` 0. Rules given
  later change only their own values; the yes/no rules store 0 or 1. Answers: `STATUS_OK` (0);
  `STATUS_BOUNDS_ERROR` (1002) for a face outside 0 to 5 (`ALL_SIDES` too), `CONTROLS` other than 0 or 1, a width or
  height outside 0 to 2048, `PERMS_*` outside 0 to 7, a URL over 1024 bytes, a whitelist over 1024 bytes or 64
  entries; `STATUS_MALFORMED_PARAMS` (1000) for an odd number of list elements or an unknown rule number;
  `STATUS_TYPE_MISMATCH` (1001) for a rule number that is not an integer or a value of the wrong type;
  `STATUS_WHITELIST_FAILED` (2001) when `WHITELIST_ENABLE` is on and the host of `CURRENT_URL` is not a listed host or
  a sub-domain of one (the sandbox compares the host only, ignores scheme, port and path, and takes `*.` as the
  host itself). The first problem found (in list order) is answered, and nothing is stored when there is one.
- **`llGetPrimMediaParams(face, rules)`** returns the values in the order asked: integers (yes/no rules 0 or 1) and
  strings. An empty list when the face has no media (also for a wrong list of rules). When the face is wrong or the
  list holds a rule number that is not an integer or not known, the list holds one element, the `STATUS_*` number
  (1002, 1001, 1000). The `get` entry has `result` `ok`, `no_media` or the `STATUS_*` name.
- **`llClearPrimMedia(face)`** removes the media of a face (the next `llSetPrimMediaParams` starts from the defaults)
  and returns `STATUS_OK`, also when the face had none; `STATUS_BOUNDS_ERROR` for a face outside 0 to 5.
- Doubts, written down instead of guessed (the sandbox chose): the defaults (`AUTO_SCALE` 1, `PERMS_INTERACT` 7), that
  the answers for a wrong `llGetPrimMediaParams` call are a one-element list, that clearing a face without media is
  `STATUS_OK`, that the whitelist compares hosts only, and that a prim has exactly 6 faces.
- Not done: permission
  checks of the media (who may set it), and the 1 second sleep.

#### Leftover reads and media (Script Lab, second gap list)
Canned answers and record-only functions; nothing is fetched, played or shown. Where the Second Life wiki is unclear the function gives its documented return type with a harmless value.
- **Display names:** `llGetDisplayName(id)` gives the avatar's name without the last name `Resident` (`Guest Resident` gives `Guest`, `Ann Smith` stays); `""` for a key that is no avatar of the sandbox. `llRequestDisplayName(id)` and `llRequestUsername(id)` return a query key, write a `dataserver_request` entry (`function`, `avatar`, `query`) and, for an avatar of the sandbox, raise `dataserver` at once with the display name or the user name (as `llGetUsername`); any other key gets no event.
- **`llRequestSimulatorData(region, data)`** returns a query key and writes a `dataserver_request` entry (`function`, `region`, `data`, `query`). Only the sandbox's own region is known (name compared without regard to case): `DATA_SIM_POS` gives its corner as a vector text, `DATA_SIM_STATUS` `up`, `DATA_SIM_RATING` `PG`. For another region the status is `unknown` and the rating `UNKNOWN` (the wiki), and `DATA_SIM_POS` gets no event. Any other number gets no event.
- **`llGetGMTclock()`** gives whole seconds since midnight UTC of the simulated clock (the region's start time plus the simulated seconds). **`llGetEnv(key)`** gives the wiki's keys with canned values (for example `sim_channel` `Second Life Server`, `sim_version` `2026-11-24.45447161591`, both from `region` `channel`, `dynamic_pathfinding` `enabled`, `agent_limit` `40` or what `region` `land` gives, `region_start_time` the region's `unix_start`, `frame_number` 1 plus 45 per simulated second); `""` for any other key (`region_name` is not on the wiki's list). **`llSetContentType`** writes a `recorded_only` entry.
- **Link media:** `llSetLinkMedia(link, face, params)`, `llGetLinkMedia(link, face, params)` and `llClearLinkMedia(link, face)` use the storage and the rules of `llSetPrimMediaParams`, `llGetPrimMediaParams` and `llClearPrimMedia`, so media set with one family reads back with the other. `llSetLinkMedia` and `llClearLinkMedia` take a link number, `LINK_THIS` or a set of links, and `ALL_SIDES`; no such link gives `STATUS_NOT_FOUND` (1003), a face outside 0 to 5 `STATUS_BOUNDS_ERROR`. A whitelist that refuses the address changes no face. `llGetLinkMedia` takes one link and one face (`ALL_SIDES` is `STATUS_BOUNDS_ERROR`); a set of links gives the empty list, a missing link `[STATUS_NOT_FOUND]`. A `prim_media` entry with `op` `set`, `get` or `clear` and the `link` as given.
- **Touch data:** inside `touch_start`, `touch` and `touch_end`, `llDetectedTouchFace`, `llDetectedTouchST`, `llDetectedTouchUV`, `llDetectedTouchNormal`, `llDetectedTouchBinormal` and `llDetectedTouchPos` answer where the touch input says it hit: `face` (0 to 8, or -1 for `TOUCH_INVALID_FACE`), `st` and `uv` (`[x, y]` or `[x, y, z]`; ST from 0 to 1), `normal` and `binormal` (`[x, y, z]`, each -1 to 1) and `touch_pos` (the region position). What the input leaves out is the middle of face 0: face 0, UV and ST `<0.5, 0.5, 0>`, normal `<0, 0, 1>`, binormal `<1, 0, 0>`, position the touched prim's position (a sandbox choice). A touch with `face` -1 gives `TOUCH_INVALID_TEXCOORD` and `TOUCH_INVALID_VECTOR` too, as Second Life does when the viewer sends no face. Anywhere else, and for an index with nobody, they give `TOUCH_INVALID_FACE`, `TOUCH_INVALID_TEXCOORD` or `TOUCH_INVALID_VECTOR`. A touch with any of these fields has `face` and `st` in its `input` log entry (7 Dec 2026, the project owner's script checker gap 1; test `tests/pinglyscript/touch_face.json`).
- **`llGetObjectDetails` flags 50 to 56:** `OBJECT_HEALTH` and `OBJECT_DAMAGE` 0.0, `OBJECT_DAMAGE_TYPE` 0 (`DAMAGE_TYPE_GENERIC`), `OBJECT_LOCKED` and `OBJECT_VOLUME_DETECT` 0 (`llVolumeDetect` is record only). `OBJECT_PERMS` and `OBJECT_PERMS_COMBINED` give five integers each (base, owner, group, everyone, next owner), the same as `llGetObjectPermMask` (`2147483647, 2147483647, 0, 0, 532480`), five zeros for an avatar.
- Not done: a display name that differs from the user name, `DATA_SIM_RELEASE`, other regions in `llRequestSimulatorData`.

#### Limits, targets and region reads (Script Lab, third gap-list run, steps 1 to 3)
Canned-answer and small state functions; nothing changes on screen. Where the Second Life wiki is unclear the function gives its documented return type with a harmless value.
- **Limits:** `llGetMemoryLimit()` is 65536 (a Mono script) and goes back to it when the script resets. `llSetMemoryLimit(limit)` stores the limit and answers TRUE when it is from the memory the script uses now (`llGetUsedMemory`, the code included) up to 65536; otherwise FALSE and nothing changes (the wiki gives no exact rule for the low end). Nothing is enforced: a script may use more than its limit. `llMinEventDelay(delay)` writes a `recorded_only` entry. `llGetEnergy()` is 1.0.
- **Sides:** `llGetNumberOfSides()` is 6 and `llGetLinkNumberOfSides(link)` is 6 for a link number the object has (0 and 1 for a single prim) and for `LINK_THIS`, else 0: every simulated prim is a box.
- **Other objects:** `llGetObjectPrimCount(id)` is the prim count of the object with that key (avatars sitting on it are not counted), 0 for an avatar or an unknown key. `llGetObjectMass(id)` is the object's mass, worked out as `llGetMass` does (the two agree for the own object), 50.0 for an avatar (canned: the sandbox has no avatar body) and 0.0 for an unknown key. `llGetBoundingBox(id)` is `[min, max]`: the smallest box along the region's axes round all prims (each a box turned by its rotation; a child's place and rotation are turned by the root's), relative to the root prim's position; for an avatar the sandbox's avatar box (0.45 by 0.6 by the height) round the avatar's position; `[]` for an unknown key.
- **`llTarget(position, range)`** gives a handle: 1 for the first, then 2, 3 and so on (the wiki does not say where handles start); every script has its own targets and handles, and a script reset clears them. At most 64 targets are kept per script (the oldest goes). **`llTargetRemove(handle)`** removes it (an unknown handle does nothing). A target stays until it is removed, as in Second Life.
- **Pathfinding characters and `path_update` (WP-08, last 15 functions):** after `llCreateCharacter` the object is a simulated pathfinding character, and the `step` input moves it with the character model instead of gravity: in a straight line at `min(CHARACTER_DESIRED_SPEED, CHARACTER_MAX_SPEED)` metres a second (6 and 20 by default), for `llNavigateTo`, `llPatrolPoints`, `llWanderWithin`, `llPursue`, `llEvade` and `llFleeFrom`, on flat ground with no obstacles and no navmesh. The `step` entry then also has `character` (the mode) and, when events were raised, `path_update` (the type numbers); every script of the object gets `path_update(type, [])` after the entry is logged, and `llGetVel` answers the character's speed. Nothing moves without a `step`. A pathfinding call writes a `pathfinding` entry (`function`, `note`), the three god-mode functions a `god_mode` entry (they do nothing: the owner has no god bit), a bad option list a `debug` line. Everything here is simulated and the guesses are listed in [LSL_GAP_FUNCTIONS.md](LSL_GAP_FUNCTIONS.md), groups 5 and 6. Tests: `tests/tst_lslpathfinding.cpp`.
- **`at_target` and `not_at_target` from targets:** the `step` input is the only thing that moves an object in the sandbox, so after each `step` of an object (not a worn one) every script's targets are checked against the new position: each target within `range` metres queues `at_target(handle, targetpos, ourpos)`, and when the script has targets but none is reached `not_at_target()` is queued once. `llSetPos` and the other ways a position changes raise nothing. The manual `at_target` and `not_at_target` inputs work as before.
- **Region:** `llGetRegionTimeDilation()` is 1.0, `llGetRegionFPS()` is 45.0, `llGetSimulatorHostname()` is `sim-sandbox.invalid` (a name that never resolves), and `llGetRegionAgentCount()` is the number of agents in the world, as `llGetAgentList(AGENT_LIST_REGION)` lists them: the owner plus every other avatar of the `avatars` option (an avatar given with the owner's key is the owner). The canned values are fields of `RegionSettings` (C++ only; no `lsl_run` option sets them yet).
- Not done: enforcing the memory limit, a physics-based mass for avatars.

#### Region position, pure maths and force records (Script Lab, third gap-list run, steps 4 to 6)
Technical functions; nothing changes on screen. Where the Second Life wiki is unclear the function gives its documented return type with a harmless value.
- **`llSetRegionPos(position)`** moves the whole object to a region position and answers TRUE; it logs a `prim` entry (`op` `position`) like `llSetPos`. There is no 10 m limit (the wiki documents none). It answers FALSE, logs the same entry with a `note` and does not move for an attachment, for a physical object (`STATUS_PHYSICS`) and for a target outside x and y -10 to 266 and z 0 to 4096. The ground snap for a target below the terrain is not modelled. `llWarp2Pos` is no LSL function (neither the viewer's keyword list nor Second Life's definitions know it) and stays unknown: "not supported yet".
- **`llListStatistics(mode, list)`** with every `LIST_STAT_*` mode. Only integers and floats count; an empty list, or one without numbers, gives 0.0. Where the wiki is silent: the median of an even count is the mean of the two middle values; `STD_DEV` is the sample deviation (n - 1, which matches the wiki's example, 0.0 for one value); `GEOMETRIC_MEAN` is 0.0 when a value is 0 or the product is negative (the wiki contradicts itself there); an unknown mode gives 0.0.
- **`llRot2Angle(rot)`** is the unsigned angle of the rotation, 0 to PI, by the wiki's formula (the same one `llAngleBetween` uses); the rotation need not be normalised.
- **`llXorBase64(text, key)`**, **`llXorBase64Strings`** and **`llXorBase64StringsCorrect`** decode both Base64 strings, xor the text with the repeating key and encode the result; an empty key returns the text unchanged. The wiki does not describe the old bug of `llXorBase64Strings`, so it behaves like `llXorBase64`; `llXorBase64StringsCorrect` also ends the key at its first NUL byte, as the wiki says. The two old names are deprecated (the lint warns; they still run).
- **`llModPow(a, b, c)`** is a to the power b modulo c with all three read as unsigned 32-bit values and the answer given as a signed integer (the wiki's two examples are in the tests); a modulus of 0 gives 0.
- **Force and velocity (record only, no physics):** `llSetForce(force, local)` stores the force on the object (turned by the object's rotation when `local`) and logs a `velocity` entry (`op` `force`); `llGetForce()` reads it back (`<0,0,0>` before any call). The motion model does not use the force. `llSetVelocity(velocity, local)` sets the velocity `llGetVel` and the motion model use (`velocity` entry, `op` `set`), with no physics check, as `llApplyImpulse` makes none. `llApplyRotationalImpulse` and `llGroundRepel` (obsolete) write a `recorded_only` entry.

#### Damage, keyframed motion and linking objects (Script Lab, third gap-list run, steps 7 to 9)
Technical functions; nothing changes on screen. Where the Second Life wiki is unclear the choice is written here and in `tests/tst_lslsteps789.cpp`.
- **`llSetDamage(damage)`** stores the damage and logs a `damage` entry. The wiki's range is -100.0 (full heal) to 100.0 (instant kill); a value outside it (or NaN) is cut to that range and the entry says so. Nothing is damaged in the sandbox, so nothing reads the value. `llGetDamage` is no LSL function (the wiki and the viewer's keyword list do not know it) and stays unknown.
- **`llSetKeyframedMotion(keyframes, options)`** checks and stores the motion; the `step` input plays it. A frame is a position (a move in region axes), a rotation (a turn in the object's own axes) and a time in seconds, relative to the transform before it; `KFM_DATA` with only `KFM_TRANSLATION` or only `KFM_ROTATION` leaves the other out of every frame. Options are integer flag and value pairs: `KFM_MODE` (`KFM_FORWARD`, `KFM_LOOP`, `KFM_PING_PONG`, `KFM_REVERSE`), `KFM_DATA`, and `KFM_COMMAND` (`KFM_CMD_PLAY`, `KFM_CMD_STOP`, `KFM_CMD_PAUSE`), which must be the only option and cannot be in the call that sets keyframes. An empty list with `KFM_COMMAND` controls the motion; an empty list without it ends the motion. Errors, each a `debug` line on `DEBUG_CHANNEL` (`llSetKeyframedMotion: ...`; the wording is the sandbox's own) plus a `keyframed` entry with `applied` false, and nothing changes: an unknown flag or value, an odd option list, a list that does not fit the frame size, a wrong type in a frame, a time under 0.1 s (the wiki's documented minimum), a move faster than 250 m/s, a rotation without length, and a call from an attachment, from a physical object (`STATUS_PHYSICS`) or from a script that is not in the root prim. Choices where the wiki is silent: `KFM_MODE` and `KFM_DATA` may be left out with a keyframe list (forward, both kinds of data; the wiki says they "must" be given); a time may be an integer or a float; `KFM_REVERSE` plays the frames last to first, each undone (the wiki only says "in reverse"); `KFM_PING_PONG` plays forward and then undoes the frames last to first; `KFM_LOOP` starts at the first frame again and the frames stay relative, so the object does not jump back. In the `step` model a frame moves the object in a straight line and spreads its turn evenly, the shortest way; `llGetVel` answers the speed of the frame in progress (0 when paused or ended); a keyframed object does not fall (the model's gravity is skipped while a motion is stored, even after `KFM_FORWARD` ended); a finished forward or reverse motion goes back to its first frame for `KFM_CMD_PLAY`. Not modelled: collisions, the motion pausing while the object is selected, the ban on moving prims with `llSetPos` while it plays, and keeping the motion after the script is removed.
- **`llCreateLink(target, parent)`** and **`llBreakAllLinks()`** need `PERMISSION_CHANGE_LINKS` granted by the owner (the sandbox grants the owner's request at once); without it a `debug` line `Script trying to change links but PERMISSION_CHANGE_LINKS permission not set!` (the wording is a guess) is written and nothing else happens. The sandbox links the objects of its world, by key: the target must be an object of the world, not attached, with the same owner, with every object of the set within 64 m (the wiki's linkability page says 54 m and has a banner for 64 m since 27 June 2023; the sandbox takes the largest distance between two objects, which is a little less strict than the prims' bounding sphere), not in the same linkset already, and the whole linkset at most 256 prims. A script in an attachment fails silently (a `link` entry with `note`). With `parent` TRUE the script's object is the root, otherwise the target is. The new children join at link 2, the newest first, as in the wiki's example (A1, B1, B2, B3, A2 for A with two prims and B with three). Every object keeps its scripts and their own `link`; `llGetNumberOfPrims`, `llGetLinkNumber` and the prims the scripts read and change follow the linkset, and every script of the objects involved gets `changed(CHANGED_LINK)` (the wiki does not say it does; Second Life does). `llBreakAllLinks` separates every object linked with `llCreateLink` and gives each its prims back; a linkset an object has from the start (`prims`) never separates (a `link` entry with a `note`). Limits of the model: an object that is linked can only be the root of the next link (joining two linksets, or linking a child to another root, is refused with a `note`); link messages and `llSetLinkPrimitiveParams` still use each object's own link numbers; positions and rotations of the prims are not recomputed; every sandbox object counts as modifiable (so the wiki's "Delink failed because you do not have edit permission" never happens); the energy cost is not played (the 0.1 s forced delay is, see "Forced delays").

#### Ray casts, land, landmark data, texture reads, scale factor and object animations (Script Lab, third gap-list run, steps 13 to 15)
Technical functions; nothing changes on screen. Where the Second Life wiki is unclear the choice is written here and in `tests/tst_lslsteps131415.cpp`. The forced delays are simulated (see "Forced delays").
- **`llCastRay(start, end, options)`:** an object is one box (the smallest box along the region's axes round all its prims, the same as `llGetBoundingBox`), an avatar a box of 0.45 by 0.6 metres and its height, the ground the flat plane at `llGround` inside the region (256 by 256 m). A ray that starts inside a box does not hit it (the wiki says this for the script's own prim). Options are integer pairs: `RC_REJECT_TYPES` (`RC_REJECT_AGENTS` 1, `RC_REJECT_PHYSICAL` 2, `RC_REJECT_NONPHYSICAL` 4, `RC_REJECT_LAND` 8), `RC_DETECT_PHANTOM`, `RC_DATA_FLAGS` (`RC_GET_NORMAL` 1, `RC_GET_ROOT_KEY` 2, `RC_GET_LINK_NUM` 4) and `RC_MAX_HITS` (default 1; 0 and less count as 1, more than 256 as 256). The answer is, for each hit, the key, the link number (with `RC_GET_LINK_NUM`), the place and the normal (with `RC_GET_NORMAL`), then the number of hits; no hit is `[0]`. Phantom objects are hit only with `RC_DETECT_PHANTOM` (also when `RC_REJECT_NONPHYSICAL` would reject them); worn objects are never hit.
  Guesses: hits come nearest first (the wiki gives no order); a hit gives the root key also without `RC_GET_ROOT_KEY` (a hit is on a whole object); the link number is 0 for an object of one prim, an avatar and the ground, and 1 (the root) for a linkset; the ground gives `NULL_KEY`; the normal is that of the face the ray enters; a list of options that is not pairs of integers, or that names an unknown option, gives `[RCERR_UNKNOWN]` (-1); rejecting every type (`RC_REJECT_TYPES` 15) stops the script with an `error` entry (the wiki says runtime error); the wiki's warning about ends far outside the region is not modelled.
- **`llModifyLand(action, brush)`** is record only: one `land_edit` entry with `action`, `brush`, `name` (`level`, `raise`, `lower`, `smooth`, `noise` or `revert`), `size_m` (2, 4 or 8), the object's `position` and `result`: `ok`, `bad_value` (an action not 0 to 5 or a brush not 0 to 2) or `not_owner` (the parcel belongs to somebody else than the object's owner, see `RegionSettings::parcelOwner`). The ground stays flat and `llGround` does not change.
- **`llRequestInventoryData(name)`** works for a landmark (the wiki: other item types are not supported). An inventory item of type `landmark` may have `position`, a list of three numbers (the place as an offset from the region's origin, default `<0,0,0>`, a guess; other types refuse the field). The call returns a query key, writes a `dataserver_request` entry (`function`, `item`, `query`) and raises `dataserver` with the place as vector text. A missing item, a notecard or any other type gives `NULL_KEY` and a `debug` line (`Couldn't find item '<name>'`, or `llRequestInventoryData: only landmarks are supported, '<name>' is not one`; both texts are guesses).
- **Texture reads:** `llGetTextureOffset(face)` and `llGetTextureScale(face)` give a vector (u, v, 0), `llGetTextureRot(face)` the angle in radians, of the script's own prim. `ALL_SIDES` gives face 0 (the wiki says so for `llGetTextureOffset`; a guess for the other two); a face the prim does not have gives `<0,0,0>` or 0.0. The values come from `PRIM_TEXTURE` and from `llOffsetTexture(u, v, face)`, `llScaleTexture(u, v, face)` and `llRotateTexture(radians, face)`, which keep them on the faces now (`ALL_SIDES` sets every face) and still write their `recorded_only` entry as before.
- **Scale factor:** `llGetMinScaleFactor()` is 0.01 over the smallest side of any prim; `llGetMaxScaleFactor()` is the smaller of 64 over the largest side and 54 over the distance of the farthest child from the root (the wiki gives only these limits, so the formulas are a guess). `llScaleByFactor(factor)` multiplies the size of every prim and the offset of every child, writes a `prim` entry (`op` `size`, with `factor`) for each prim and gives TRUE. It gives FALSE and changes nothing when the factor is not above 0, a prim side would leave 0.01 to 64 m, a child would be more than 54 m from the root, the object is physical or it is in keyframed motion. A limit is reached with a tolerance of 1e-5 (relative), so a factor read from the two functions above works (the wiki warns that Second Life may refuse it).
- **Object animations:** `llStartObjectAnimation(name)` starts an animation of the object's inventory (type `animation`; a name that is not there gives a `debug` line `Couldn't find animation '<name>'`, a guess), `llStopObjectAnimation(name)` stops it (the name or the animation's key; a name that is not playing does nothing) and `llGetObjectAnimationNames()` gives the names in the order they were started. A name is started once. Each start and stop writes an `object_animation` entry (`op`, `animation`). Guess: the list is kept per script (the wiki says per prim).
- Not done: a changing ground, the region-edge behaviour of `llCastRay`, hits on single prims of a linkset, the real list of animations of an animated object.

#### Parcel media, the continuous collision event and llReleaseCamera (Script Lab, third gap-list run, steps 10 to 12)
Technical functions; nothing changes on screen. Where the Second Life wiki is unclear the choice is written here and in `tests/tst_lslsteps101112.cpp`.
- **Parcel media (record only, nothing is fetched or played):** the one parcel of the sandbox has one media state: URL, TEXTURE (a key, the null key at the start), TYPE and DESC (strings, empty at the start), SIZE (two integers, 0 and 0), AUTO_ALIGN (0), LOOP_SET, TIME, AGENT and a status. Every call writes a `parcel_media` log entry (`op` `command` or `query`, `allowed`, the `status`: `stop`, `pause`, `play` or `loop`; `stopped` says why a list ended early; `note` when not allowed).
- **`llParcelMediaCommandList(commands)`** takes the wiki's forms: `PARCEL_MEDIA_COMMAND_STOP`, `PAUSE`, `PLAY`, `LOOP` and `UNLOAD` alone; `URL`, `TYPE` and `DESC` followed by a string, `TEXTURE` and `AGENT` by a key, `SIZE` by two integers, `AUTO_ALIGN` by an integer (any non-zero value is 1) and `TIME` and `LOOP_SET` by a float. Guesses: an entry that is no command number, no known command, or a command whose value is missing or of the wrong type (an integer for a float, say) ends the list there, what came before stays done and the entry says why in `stopped`; `UNLOAD` stops the media and clears URL and TEXTURE; `STOP` also sets the time back to 0.
- **`llParcelMediaQuery(query)`** answers in the order asked: `URL`, `DESC` and `TYPE` as strings, `TEXTURE` as a key, `SIZE` as two integers (width, then height) and `AUTO_ALIGN` as an integer. Every other command number is skipped (a guess); an empty list gives `[]`.
- Both functions only work for a script whose owner owns the parcel (the sandbox's parcel belongs to the objects' owner unless C++ code gives it another, see `RegionSettings::parcelOwner`); otherwise nothing happens and a query gives `[]`. The forced delay of 2 seconds is simulated (see "Forced delays").
- **The continuous `collision` event:** a `collision` input without `phase` raises `collision(num_detected)` (always 1), with the same llDetected* data as `collision_start`, in the scripts of the prim hit that have a `collision` handler (the root's when none does). The wiki says it repeats while the objects touch; the sandbox has no motion model, so one input is one call, and a test sends one input for each call. `lsl_check` no longer warns that the sandbox never raises `collision`. A `phase` that is not `"start"` or `"end"` now answers `"phase" must be "start" or "end" (leave it out for the continuous collision).`; a `collision` input without `phase` is no longer an error.
- **`llReleaseCamera(avatar)`** (deprecated in Second Life, the wiki points to `llClearCameraParams`) needs `PERMISSION_CONTROL_CAMERA` (2048), granted by the avatar given; without it a `debug` line `Script trying to control camera but PERMISSION_CONTROL_CAMERA permission not set` (the text is the sandbox's guess) and nothing happens. An avatar that did not grant it, or that is not in the world, is ignored with a `camera` entry (`released` false, a guess). Otherwise the call is recorded (`recorded_only`); the sandbox has no camera to give back. `llTakeCamera` is still not supported.

#### Key-value store, experiences, simulator statistics, profiler and estate access (Script Lab, third gap-list run, step 19)
Technical. The wiki is the source; where it is silent the sandbox chose, and every choice is listed here.
- **The experience.** `lsl_run` takes `experience` (optional): `key`, `name`, `owner` (default: the owner of the world), `group` (default NULL_KEY), `state` (`enabled`, `disabled` or `suspended`), `members` (avatars that allowed it) and `blocked` (at most 64 keys each, not both), `store` (an object of key and text value pairs, at most 1000), `store_enabled` (default true) and `quota` (bytes, 1 to 134217728, the default and the wiki's 128 MiB). Giving it puts every script of the world into that one experience; without it no script is in an experience. The answer of `lsl_run` and `lsl_event` then has `experience` (`key`, `name`, `state`, `members`, `blocked`, `store`, `store_bytes`, `quota`).
- **Inputs.** `{"type": "experience", "kind": "allow"}` or `"deny"` (the avatar in `id`, default the owner, answers; the answer is kept: allow makes a member, deny a blocked avatar) and `"kind": "set"` (`key`, `value`) or `"delete"` (`key`) change the store from outside. Without an experience the `input` entry has an `error`. A request that waits for the avatar gets its event; with nothing waiting only the membership changes.
- **Key-value calls** return a handle key and queue `dataserver(handle, result)` at once (no delay model); a `dataserver_request` entry has `function`, `query` and `result`. The checks, in this order: no experience `0,5`; state `disabled` `0,8`, `suspended` `0,9` (a guess that the store follows the state); store off `0,12`; an empty key, a key over 1011 bytes or a value over 4095 bytes (UTF-8) `0,3`. The wiki gives the limits per byte and the errors per function; where its pages disagree the sandbox follows the page of the function.
- **Create:** a key that exists `0,13` (the wiki); else `1,<value>`. **Read:** `1,<value>` or `0,14`. **Update:** a missing key is created (the wiki); `checked` TRUE with another stored value `0,15`, and with a missing key also `0,15` (a guess); else `1,<value>`. **Delete:** `1,<the deleted value>`; a missing key `0,13` (the wiki's page for llDeleteKeyValue; the others use 14). **Size:** `1,<used>,<quota>`, used being the UTF-8 bytes of all keys and values. **Count:** `1,<pairs>`. **Keys(first, count):** `1,<key>,<key>...` alphabetically (the wiki: stable, not defined), cut before the 4096th character; a first below 0 or a count below 1 `0,3` (a guess); a first at or past the end `0,14`. A write that would pass the quota `0,11` (a guess).
- **`llGetExperienceDetails(key)`:** `[name, owner, key, state, state message, group]`; NULL_KEY or the experience's key; no experience or another key gives the empty list (a guess). The state is 0, 8 or 9 and the message `llGetExperienceErrorMessage` of it. **`llGetExperienceErrorMessage(code)`:** the wiki's text for 0 to 18 (10 and unknown numbers: `unknown error`).
- **`llAgentInExperience(avatar)`:** TRUE for an avatar of the region in `members` while the experience is enabled.
- **`llRequestExperiencePermissions(agent, "")`:** no experience: `experience_permissions_denied(agent, 5)`; disabled or suspended: denied with 8 or 9 (a guess); an agent with no avatar in the sandbox: nobody is asked (`experience` entry with `result` `nobody`, as `llRequestPermissions`); blocked: denied with 4; member: `experience_permissions(agent)` at once; otherwise the request waits (`result` `asked`) for an `experience` input. There is no time-out (the wiki: at least 5 minutes), and a reset forgets waiting requests (the wiki).
- **`llGetSimStats(stat)`:** the numbers of a quiet, healthy region (see `simStat` in `builtins_internal.h`; the wiki gives no values); `SIM_STAT_AGENT_COUNT` is the number of avatars (as `llGetRegionAgentCount`), `SIM_STAT_ACTIVE_SCRIPT_COUNT` the number of scripts of the world, `SIM_STAT_PHYSICS_FPS` the region's FPS (45); a number that is no `SIM_STAT_*` gives 0.0 (a guess).
- **`llScriptProfiler(flags)`:** `PROFILE_SCRIPT_MEMORY` (bit 0) starts, any other value stops (the wiki lists only 0 and 1). `llGetSPMaxMemory()` is the most memory the script used since the start, checked at every statement and at the call (so a peak inside one statement is missed), kept after `PROFILE_NONE`; starting again starts from the memory in use. A reset clears it (the wiki).
- **`llManageEstateAccess(action, id)`:** `estate` of `lsl_run` (optional): `owner` (default: the owner of the world), `managers`, `allowed_agents`, `allowed_groups`, `banned_agents` (keys) and `mainland` (true: the call does not work). Checks in this order (the wiki lists them unordered): throttle (30 calls in 30 simulated seconds for the whole estate, a call the throttle refuses is not counted, any other call is, even one refused later), action (exactly one of the six `ESTATE_ACCESS_*` values), key (a UUID and not NULL_KEY), mainland (`debug` line `llManageEstateAccess does not work on mainland` on DEBUG_CHANNEL), estate rights (the object's owner must be the estate owner or a manager; `debug` line `llManageEstateAccess object owner must manage estate.`). All refusals return FALSE. A success returns TRUE, changes the list (adding what is there or removing what is not changes nothing) and writes an `estate_access` entry (`action`, `id`, `changed`, `owner_notified`: false only when the owner granted `PERMISSION_SILENT_ESTATE_MANAGEMENT`). The lists have no size limit (the wiki gives none). The answer has `estate` once one is given or a list is not empty.
- Not done: energy costs, the throttle of the key-value store, region-wide switches (`XP_ERROR_EXPERIENCES_DISABLED`, maturity and land errors), several experiences, `llGetExperienceList`, `llSetExperienceKey`, `llClearExperiencePermissions` and the other experience functions that stay unsupported.

#### Physics reads, rotation targets and ground reads (Script Lab, third gap-list run, step 18)
Technical; nothing is shown. The wiki is the source; where it is silent the sandbox chose, and every choice is listed here.
- **`llGetAccel()`:** the wiki gives `ZERO_VECTOR` for an attachment and for a child prim, and no units. For a root prim the sandbox answers how much the last `step` input (with `dt` above 0) changed the velocity, divided by `dt`; a step of no time keeps the last answer, `llApplyImpulse` and `llSetVelocity` do not count, and before any step it is `<0,0,0>`. A default falling object answers `<0,0,-9.8>`.
- **`llSetAngularVelocity(vel, local)`, `llSetTorque(torque, local)`, `llSetForceAndTorque(force, torque, local)`:** stored as records; `local` turns the vector by the object's rotation, as `llSetForce` does. They log a `velocity` entry (`op` `angular_velocity` with `omega`, `torque` with `torque`, or `force_torque` with `force` and `torque`). `llGetOmega()` and `llGetTorque()` read them back (`<0,0,0>` before). The motion model neither turns the object nor uses the torque, and there is no physics check (as `llSetForce`). `llTargetOmega` stays record only and does not change `llGetOmega`.
- **`llGetMassMKS()`:** `llGetMass()` times 100 (the wiki: the kilogram value seems to be the lindogram value times 100).
- **`llGetCenterOfMass()`:** for a physical (`STATUS_PHYSICS`) root prim the centre of mass of the linkset, every prim a box of the same density (the mass rule of `llGetMass`); for everything else the prim's own position (the wiki: `llGetPos()` for a non-physical object, a child prim's own centre). The wiki's caching of the value is not modelled. **`llGetGeometricCenter()`:** the average of the prim centres relative to the root prim (the wiki), in the root's axes, from any prim.
- **`llGetPhysicsMaterial()`** gives `[gravity multiplier, restitution, friction, density]`; at the start `[1.0, 0.3, 0.5, 1000.0]` (the wiki gives only the density default and ranges for the others). **`llSetPhysicsMaterial(mask, gravity, restitution, friction, density)`** sets the values whose flag is in `mask` (`DENSITY` 1, `FRICTION` 2, `RESTITUTION` 4, `GRAVITY_MULTIPLIER` 8); each is cut to its range (gravity -1 to 28, restitution 0 to 1, friction 0 to 255, density 1 to 22587; the wiki gives the ranges and not what happens outside), a value that is not a number is left out, and a call in an attachment does nothing (the wiki). The material belongs to the whole object, and the density does not change `llGetMass`. A `physics` entry (`op` `material`).
- **`llSetHoverHeight`, `llStopHover`, `llCollisionSprite`:** a `recorded_only` entry each; the model has no hover.
- **`llRotTarget(rot, error)`** gives a handle (1, 2, 3, ...; each script has its own, as `llTarget`; the wiki does not number them), at most 64 per script (the oldest goes); the error is the angle in radians between the target and the object's root rotation, `2 * acos(|dot|)`. **`llRotTargetRemove(handle)`** removes one (an unknown handle does nothing). After each `step` input of an object (not a worn one) every script's rotation targets are checked: `at_rot_target(handle, targetrot, ourrot)` for each one within its error, and `not_at_rot_target()` once when the script has targets and none is reached. A target stays until it is removed. Nothing else raises these events (no manual input), and `llSetRot` raises nothing on its own. A keyframed object's turning counts, since the `step` plays it.
- **`llBreakLink(link)`** needs `PERMISSION_CHANGE_LINKS` granted by the owner (the same `debug` lines as `llCreateLink`) and does nothing in an attachment (the wiki). The sandbox joins and separates whole objects, so the link number of any prim of an object that `llCreateLink` joined separates that whole object (its scripts and the root's get `changed(CHANGED_LINK)`); `link` 1, a prim the root object had from the start, a number out of range and the `LINK_*` constants write a `link` entry (`op` `break`, `released` false) with a note. The wiki's seated avatars are not modelled.
- **`llDetectedGrab(index)`** is always `<0,0,0>`: a touch is no grab, and the sandbox has no grabbing. **`llEdgeOfWorld(pos, dir)`** is TRUE: the sandbox's region has no neighbour on any side (the wiki: TRUE when there is none; also TRUE for a `dir` with x and y both 0).
- **Ground:** flat everywhere, as `llGround`. `llGroundSlope(offset)` is `<0,0,0>`; `llGroundContour` is `<-slope.y, slope.x, 0>` and `llGroundNormal` is `<slope.x, slope.y, 1>` (both from the wiki), so `<0,0,0>` and `<0,0,1>`; the offset is not used (the wiki ignores z), also not when it points off the region.
- **`llGetRegionFlags()`:** 0x100000 (`REGION_FLAG_ALLOW_DIRECT_TELEPORT`) only: a typical region without damage, sandbox or other restrictions (a guess). **`llWind(offset)`:** `<0,0,0>`, the same at every offset. Both come from the region's settings (C++ only, `RegionSettings::regionFlags` and `wind`; no `lsl_run` option yet).
- **`llScriptDanger(pos)`:** FALSE for a position off the region (a guess; no land there). On the region: TRUE when the parcel's script danger (`PARCEL_DETAILS_SCRIPT_DANGER`) is not 0, the region has `REGION_FLAG_SANDBOX`, or the parcel flags lack `PARCEL_FLAG_ALLOW_SCRIPTS` or `PARCEL_FLAG_ALLOW_CREATE_OBJECTS` (the wiki: sandbox land, land where not everyone can build or run outside scripts; public land is not modelled: the parcel always belongs to somebody). With the canned parcel it is FALSE.
- **`llGetSPMaxMemory()`:** 0 until `llScriptProfiler` profiled the script (the wiki: only meaningful after the profiler ran); see step 19.
- Not done: energy costs, physics that uses the torque, the angular velocity, the hover or the material, and the grid's other regions.

#### Obsolete functions and remote data (Script Lab, third gap-list run, steps 16 and 17)
Technical; nothing is shown or played. The wiki is the source; where it is silent the sandbox chose, and every choice is listed here.
- **Step 16.** `llSound(sound, volume, queue, loop)` and `llTakeCamera(avatar)` write a `recorded_only` entry; the wiki says `llTakeCamera` was never implemented and it has no permission check. `llCloud(offset)` gives 0.0 (the wiki: since 13.02.08.270166 it only returns 0.0). The deprecated warning of `lsl_check` comes from the viewer's keyword list, which marks `llSound` and `llTakeCamera` and the remote data functions but not `llCloud`. The others that the wiki lists as deprecated (`llMakeExplosion`, `llMakeFire`, `llMakeFountain`, `llMakeSmoke`, `llPointAt`, `llStopPointAt`, `llSetPrimURL`, `llRefreshPrimURL`, `llSoundPreload`, `llReleaseCamera`, `llXorBase64Strings`) already ran.
- **`llOpenRemoteDataChannel()`** gives the script one channel (a key made like `llGenerateKey`) and queues `remote_data(REMOTE_DATA_CHANNEL, channel, NULL_KEY, "", 0, "")`; an `open` entry says `new`. A second call keeps the channel (the wiki: the same ID is kept) and announces it again (a guess). **`llCloseRemoteDataChannel(channel)`** closes the script's channel (`closed`); any other key gives `not_found`. **`llRemoteDataSetRegion()`** writes a `set_region` entry. A reset forgets the channel and the messages.
- **A request** is an input `{"type": "remote_data"}` (`kind` `request`, the default): the first script of `object` with an open channel gets `remote_data(REMOTE_DATA_REQUEST, channel, message, sender, idata, sdata)`. Fields: `id` (the message key; default made up), `address` (the sender; default `192.0.2.10`), `idata` (a whole number, default 0), `text` (sdata), `channel_key` (default: the open channel). Without an open channel (or with another `channel_key`) there is no event and the `input` entry has `error`. The wiki lists the parameters of the event but not what each one holds; the order above is the sandbox's reading.
- **`llRemoteDataReply(channel, message_id, sdata, idata)`** is recorded as `reply` with `result`: `sent` when the channel is the script's and the message was asked and not yet answered; else `unknown_channel` or `unknown_message` (a guess). Nothing is sent.
- **`llSendRemoteData(channel, dest, idata, sdata)`** is recorded as `send` and gives the message key; nothing is sent. The answer is an input `{"type": "remote_data", "kind": "reply"}` with `id` (the message; default the newest message sent), `address` (the sender), `idata` and `text`: the script that sent the message gets `remote_data(REMOTE_DATA_REPLY, channel given to llSendRemoteData, message, sender, idata, sdata)`. A message is answered once (the oldest 64 are forgotten); an unknown one gives `error` in the `input` entry.
- Not done: the 14-day clean-up of channels, timeouts of requests and the "may or may not fire" of the wiki, and a channel that follows an object to another region.

#### Avatar and camera (Script Lab, second gap list)
Record-only and canned-answer functions; nothing is attached, moved or shown. Where the Second Life wiki is unclear the function gives its documented return type with a harmless value.
- **Attach and detach:** `llAttachToAvatar(point)`, `llAttachToAvatarTemp(point)` and `llDetachFromAvatar()` need `PERMISSION_ATTACH`; without it a `debug` line `Script trying to attach but PERMISSION_ATTACH permission not set` is written and nothing else happens. With it a `recorded_only` entry is written. The object's attachment point does not change, so `llGetAttached` and the `attach` event stay as they are (the `attach` and `detach` inputs still do that).
- **`llGetAttachedList(id)`** gives the keys of the objects of the world that the avatar wears, in the order of the objects, HUD points (31 to 38) left out; `["NOT FOUND"]` for a key that is no avatar of the sandbox (the wiki). **`llGetAgentLanguage(id)`** gives `en` for an avatar of the sandbox and `""` for any other key.
- **Camera reads:** `llGetCameraPos`, `llGetCameraRot`, `llGetCameraAspect` and `llGetCameraFOV` need `PERMISSION_TRACK_CAMERA`; without it a `debug` line `Script trying to track camera but PERMISSION_TRACK_CAMERA permission not set` is written and the answer is `ZERO_VECTOR`, `ZERO_ROTATION` or 0.0. With it the sandbox has no camera and answers its canned view: the owner's place `<128, 128, 20>`, `ZERO_ROTATION`, aspect 1.777778 and field of view 1.047198 radians (60 degrees).
- **Record only:** `llForceMouselook`, `llSetCameraParams`, `llClearCameraParams`, `llSetCameraEyeOffset` and `llSetCameraAtOffset` write `recorded_only` entries (the camera calls do not check `PERMISSION_CONTROL_CAMERA` yet).
- **Teleports:** `llTeleportAgentHome` asks for no permission and works on any avatar that stands on land of the script's owner (Linden Lab's function definitions; since 29 Dec 2026); elsewhere a `debug` line says so. `llTeleportAgent` and `llTeleportAgentGlobalCoords` need `PERMISSION_TELEPORT` (`debug` line `Script trying to teleport but PERMISSION_TELEPORT permission not set` without it) and only teleport the owner (any other key: `debug` line `<function>: only the owner can be teleported`); otherwise a `recorded_only` entry is written and nobody moves.
- Not done: attachment state that changes, a camera that moves, the teleport throttle, Experiences.

#### Pure functions and object state (Script Lab step 9b-1, issue 310)

These run without any world: rotation maths (`llEuler2Rot`, `llRot2Euler`, `llRot2Fwd`, `llRot2Left`, `llRot2Up`,
`llAxisAngle2Rot`, `llRotBetween`), lists (`llListReplaceList`, `llList2ListStrided`, `llListSortStrided`), strings
(`llReplaceSubString`, `llStringToBase64`, `llBase64ToString`, `llIntegerToBase64`, `llBase64ToInteger`,
`llMD5String`, `llSHA1String`, `llEscapeURL`, `llUnescapeURL`) and a little object state (`llGetStartParameter`,
`llGetObjectDesc`, `llSetObjectDesc`, `llSetObjectName`, `llGetScale`, `llGetNumberOfPrims`). Where the sandbox has
to choose:

- Rotations are computed in 32-bit floats, as the Second Life servers do; `llRot2Fwd` and its two siblings turn the unit vector by the
  normalised rotation. `llRotBetween` of two opposite vectors turns half a turn about an axis perpendicular to the first one (Second Life's
  axis for that case is not documented).
- `llListSortStrided` sorts by the element at `stride_index` (negative counts from the end; out of range gives an empty list; a list whose
  length is not a multiple of the stride comes back unchanged; only `TRUE` (1) sorts ascending). The sort is stable here; Second Life's is
  not. Lists that mix types keep their order across types (as `llListSort` does here).
- `llList2ListStrided` counts the stride from the start of the list, not from `start` (`[0,1,2,3,4,5,6]` with start 1, end -1, stride 2 gives
  `[2,4,6]`, as on the Second Life wiki). A **start after the end** (a range that wraps) in `llList2ListStrided` and `llListReplaceList` stops the script with
  "not supported yet": the Second Life wiki contradicts itself about that case.
- `llReplaceSubString` replaces plain text (no pattern language), left to right without overlaps; a negative count looks from the end; an empty
  pattern changes nothing (sandbox choice).
- `llEscapeURL` leaves only ASCII letters and digits and writes the others as upper-case `%XX` of their UTF-8 bytes; `llUnescapeURL` keeps a
  `%` that is not followed by two hex digits. `llBase64ToString` gives `?` for bytes that are no valid text and for control characters
  other than tab and line breaks (an approximation of Second Life's "unprintable characters"); text that is not Base64 gives an empty string.
  `llMD5String` hashes `text + ":" + nonce` as UTF-8, and both hashes are lower-case hex.
- Object state: `llSetObjectName` (at most 63 characters) changes the name that `llGetObjectName`, `llKey2Name` and chat from the object use;
  the object stays addressable by the name it was given in `lsl_run` (`inputs`, log entries). `llSetObjectDesc` keeps at most 127 characters.
  The values at the start come from the object's entry in `lsl_run`: `description` (text, at most 127 characters), `scale` (`[x, y, z]` metres,
  each 0.001 to 64; default `[0.5, 0.5, 0.5]`; one size for the whole object), `start_parameter` (a whole number, default 0), and (step 9b-4) `inventory`.
  For a single script (`source`) the same three options go at the top of the request; with `objects`, inside each object (at the top they are refused).
- Who made the object (item 6 of the 6 Dec script checker list): `creator`, a key, at the top with `source` or in each object of `objects`
  (at the top next to `objects` it is refused). `llGetCreator` and `llGetObjectDetails(..., [OBJECT_CREATOR])` answer it, so a copy guard
  or a serial number tied to its maker can be tested without a stand-in. Without it the object's owner made it, as before. An object rezzed
  from an `object` item is made by the item's `creator`; an object keeps its maker when it is taken, given or sold to someone else (the new
  owner did not make it), and the item it becomes in an inventory names that maker to `llGetInventoryCreator`. Not compared with Second Life.
  `llGetNumberOfPrims` answers the object's `prims`.
- Mesh prims (WP-10 B2): `meshes` in an object of `objects` names the prims that are meshes, `[{"link": 2, "faces": 3}]` (link 1 to
  `prims`, faces 1 to 8: one per material of the mesh, as Second Life makes them; each link once). Such a prim answers
  `llGetPrimitiveParams([PRIM_TYPE])` with `[PRIM_TYPE_SCULPT, NULL_KEY, PRIM_SCULPT_TYPE_MESH]` (7, the map, 5; Second Life gives the
  mesh asset's key only to an owner with full permissions, and the sandbox has no asset), `llGetNumberOfSides` and
  `llGetLinkNumberOfSides` answer its faces, a face number from its faces up reaches nothing, and `PRIM_TYPE` in
  `llSetPrimitiveParams` is skipped without a word (the wiki: it fails silently on a mesh), with a `prim` entry `type_ignored`;
  the rules after it still apply. On a box prim `PRIM_TYPE` still stops the script. Script Lab folders send `meshes` by themselves
  for every prim with a mesh file (`docs/SCRIPT_LAB.md`, "Mesh shape").

What runs: the types `integer`, `float`, `string`, `key`, `vector`, `rotation` and `list`; global variables
and functions; states with `state_entry` and `state_exit`; `if`, `while`, `do`, `for`, `jump`, `return`;
the events `state_entry`, `state_exit`, `timer`, `listen`, `touch_start`, `touch`, `touch_end`, `run_time_permissions`, `attach`,
`link_message`, `linkset_data`, `on_rez`, `changed`, `dataserver`, `object_rez`, `control`, `sensor`, `no_sensor`, `http_response` and `transaction_result`; 234 built-in functions (chat, listen, timer, time, owner and object keys,
permissions, animations, dialogs, position, link messages, Linkset Data, list, string and maths functions, rotation
maths, Base64, MD5 and SHA-1, URL escaping, object-state getters and setters, simulated prim state, a simulated inventory with notecards and rezzing, sitting and pose balls, controls, sensors, HTTP requests with canned replies, reads and state of the object itself (`llGetObjectDetails`, `llDie`, `llSetScriptState` and others), and functions that are only recorded). All 526
function names and signatures, 43 events and 1 082 constants are known: those of the viewer's LSL keyword list
(`src/scriptlab/lslbuiltins_data.inc`, made by `tools/gen_lsl_builtins.py`) plus what that list lacks (Linkset Data,
`llReplaceSubString`, `llListSortStrided`, `llName2Key`, `llSetLinkGLTFOverrides` and others; the events
`linkset_data`, `on_damage`, `on_death`, `final_damage`, `game_control`), taken from Second Life's own
lsl-definitions (`src/scriptlab/lslbuiltins_extra.inc`, made by `tools/gen_lsl_extra.py`; MIT licence, see
[CREDITS.md](../CREDITS.md)), so the checker knows every LSL function. LSL quirks are kept: the right side of an operator is evaluated
first, `&&` and `||` do not short-circuit and have the same precedence, integers wrap around, `(string)`
of a float has 6 decimals and of a vector 5, and `NULL_KEY` (a string) is true in an `if`.

Limits (the input is untrusted, an AI tool writes it): the script at most 262 144 characters and 100 000
tokens, nesting at most 100 levels, and one expression at most 200 levels deep (each operator, call, cast,
list or vector adds a level, brackets alone do not, so a chain `a + b + c + ...` may have 200 terms; one
more gives the error "This expression is too long or nested too deeply (more than 200 levels); split it
into several statements." at the operator's line and column); while running at most 500 000 steps in one event, 64
nested function calls, 600 levels of nesting (statements, expressions and calls together), 100 000
events in a run, 65 open listens, 64 waiting events, strings of 65 536 characters, lists of 4 096 entries, about
256 KB for all variables together per script (Second Life gives a script 64 KB, code included; the sandbox's
count is rough, 16 bytes per value plus 2 per character, so it keeps the larger limit; `llGetUsedMemory` answers the
estimated code plus the values now, and `llGetFreeMemory` the script's memory limit minus the code and the most memory
the values took since the last reset or change of state, the lowest free memory it has had), 2 seconds of real time for one event and 60 seconds for the whole run (the step and real-time
limits count per event since the OpenCollar stress test of 6 Dec 2026, so a script that does a little work every
second runs as long as the test asks; they are limits of the sandbox, not of Second Life, and their messages say so); the log
keeps 2 000 entries, each text at most 1 023 UTF-8 bytes (cut between whole characters, Aurora's limit for one chat
line, still to be confirmed in Second Life; the avatar's chat and dialog answers in `inputs` are cut the same way). A limit stops the script; the last log entry and
`stop_reason` say which.

How an AI assistant uses it: write the script, `lsl_check` it, fix the errors at their line and column,
`lsl_run` it with inputs, read the log (what it said, which listens and animations), fix and run again.
Examples: `examples/scriptlab/` (also in the Windows zip).

### Script Lab Live: lab_watch, lab_unwatch and lab_result

Three commands for the write, run, fix loop with scripts on disk (Script Lab step 6, issue 292): the
assistant edits a `.lsl` file in the user's folder (a cloned repository, for example) with its own file
tools, PinglyMotion notices the save, checks and runs the script, and the assistant reads the outcome.
The Script Lab panel's Live page shows the same watch and the same results, so the user sees what the
assistant sees. The code is `src/scriptlab/labwatcher.*`.

Which folders (WP-03): `lab_watch` only watches the PinglyMotion folder (the work folder, see `folder` in
`state`) and the folders the user added in the AI Assistant window under "Folders an AI may read scripts
from" (**Add folder...**, **Remove**), with their subfolders. Any other folder, also one reached through `..`
or a link, gets exactly: `This folder is not on your list. Add it in the AI Assistant window, under "Folders an
AI may read scripts from", and try again.` Only the user changes the list; no command can read or change it
(`ControlApi::setAiReadFolders`, saved by `AiAssistant::setReadFolders`). The panel's own folder is not limited.
After that sentence the answer says which path was compared (cleaned, with `/`), with how many folders on the
list, and the rules (`\` read as `/`, `..` resolved, links followed, letter case ignored on Windows), but never the
folders themselves. While the AI Assistant window (or any other dialog) is open, the busy answer names the open window
in `open_dialog` and at the end of `error`.

- `expect` (lab_watch, also lsl_run): a list of expectations in the shape of a pinglyscript test file
  ([SCRIPT_CLI.md](SCRIPT_CLI.md), "Test files"): `said`, `not_said`, `exact`, `log`, `no_log`, `state`, `stopped`,
  `timer`, `listens`, `restriction`, `no_restriction`, `linkset_data`, `object`, `dialog_buttons`, `no_errors` (also fails when a test input was rejected, unless a `log` expectation with `"type": "input"` and `error` asks for it, issue 648; and when a `debug` entry, an error Second Life shows on the debug channel, is in the log, unless a `log` expectation with `"type": "debug"` asks for it; such a `debug` entry has the `line` and `column` of the call), `max_memory` (a whole number of bytes: no script's `memory_peak` is higher), `no_memory_warning`
  (`true`: no script has a `memory_warning`), `note`.
  The answer of `lsl_run`, and every `lab_watch` and `lab_result` answer after a `lab_watch` with `expect` (checked
  against the newest run, the whole folder with `linkset: true`), has `expects` (each `{expect, ok, why}`),
  `expects_passed` and `expects_total`, or `expects_note` when there is no run yet. The same code checks pinglyscript's
  test files (`src/scriptlab/lsl/expect.cpp`). `lab_watch` without `expect` and `lab_unwatch` clear them.
- `lab_watch {path, seconds, inputs, keep_rlv}` watches the folder `path` (the whole path; a relative path,
  a file, a missing folder or a network folder is refused). Watching another folder stops the one before.
  `seconds`, `inputs` and `keep_rlv` are given to every run, as in `lsl_run`, and are checked the same way; so are
  `avatars`, `transfers`, `order`, `seed`, `permissions`, `replies` (Anafin HUD test), `relay` (job 23) and `rlv_folders` (Kokua findings), also with `linkset: true`:
  `llOwnerSay("@...")` goes to the sandbox's RLV state (the one `rlv_state` and the panel show), which is
  emptied before each run unless `keep_rlv` is `true`. The
  newest script in the folder is run once at once. The answer has `folder` (the path without links),
  `scripts` (the `.lsl` files found, relative to the folder, sorted), `truncated` (true when the scan
  stopped at a limit), `runs` and `result` (as in `lab_result`; `null` when the folder has no script).
- `lab_unwatch` stops watching; `was_watching` says whether a folder was watched.
- `lab_result {file}` answers `watching`, `folder`, `scripts`, `runs` and `result`, the newest result
  (with `file`, a script path relative to the folder: that script's latest result). `runs` counts up by
  one with every run, so after a save the assistant calls `lab_result` until `runs` has gone up.

A result has `file`, `run` (the value of `runs` after it), `valid`, `errors` and `warnings` (each
`{line, column, message}`, as in `lsl_check`), `read_error` when the file could not be read (too large,
no permission), and `result`, the whole `lsl_run` answer (log, final state, `stopped`, `stop_reason`,
the RLV state at the end and the rest), only when the script compiled.

When a run happens: about 0.3 seconds after the last write to a `.lsl` file in the folder or its
subfolders (several writes in a row count as one change), also when an editor saves by writing a new
file and renaming it over the old one.

#### Saving a new script: `save_script` (WP-07)

For an assistant without file tools, or a user who starts with nothing: `save_script {path, text, replace}`
writes `text` (the whole script, UTF-8, exactly as given, so Windows line breaks stay) as a `.lsl` file in
the folder that is watched now. The folder watch then checks and runs it as after any save; the assistant
calls `lab_result` until `runs` goes up. With `linkset: true` a subfolder is one prim, so a whole object can be
built one script at a time.

- Only while a folder is watched, and only when that folder is on the same list as `lab_watch` (the
  PinglyMotion folder and the folders the user added, with their subfolders). The panel may watch any folder;
  `save_script` then gets the same answer as `lab_watch`: `This folder is not on your list. ...`. Without a
  watched folder: `save_script: no folder is watched, so nothing was written. Start with lab_watch and the
  folder's path.`
- `path` is the file name or a path under the watched folder with `/` between folders, at most 4 folder levels
  (missing folders are made) and 255 characters, ending in `.lsl` (any case). Refused: a whole path, `..` or
  `.`, names that start with a dot, an empty folder name, a name that ends in a space or a dot, `\ : * ? " < > |`
  and control characters, names Windows keeps for itself (`CON`, `NUL`, `COM1` and the like), and any folder
  or file on the way that is a link.
- Never replaces a file: an existing file is refused. `replace: true` replaces a script only when
  `save_script` itself made it since the program started (written to a new file and renamed into place, so a
  half-written script never runs); a file the user made is never replaced.
- At most 262 144 bytes per script (the watch's limit) and 100 new files since the program started.
- The answer has `file` (relative to the folder), `folder`, `bytes`, `replaced`, `runs` (before the run of
  this save) and `note`. Every refusal writes nothing. Tests: `pinglymotion_control_tests` `saveScript`.

Limits and safety (the folder may hold anything):

- The folder is only read, never written, except the two files of record and replay at its top (`recipe.rlvtest` while
  the user records in the panel, `recipe.rlvresult` after a replay; below), never through a link. Only `.lsl` files
  are read as scripts (any upper or lower case).
- At most 200 scripts of at most 262 144 bytes each; the scan stops after 5 000 entries and 4 folder
  levels below the watched folder. Names that start with a dot (`.git` and the like, folders and files) are
  skipped on every system.
- Links are never followed out of the folder: a linked folder is not entered at all, and a linked file
  counts only when its target is inside the watched folder.
- Each run has every limit of `lsl_run`, including its 2 seconds of real time per event, so a script that loops
  forever is stopped and the program keeps answering. When several scripts change at once, at most 4
  are run in a row before the program draws and answers again; the rest follow.

#### The folder is one object: `"linkset": true` (Script Lab lane 1, job B)

`lab_watch {path, linkset: true}` watches the folder as one Second Life object (one linkset) and runs all
its scripts together, so `llMessageLinked` and `link_message` reach the scripts of the other prims. The
code is `src/scriptlab/labfolder.*` (the folder model) and the linkset mode of `labwatcher.*`; the layout
and the maker guide are in [SCRIPT_LAB.md](SCRIPT_LAB.md), "The folder model". Without `linkset` (or with
`false`) every script runs on its own, as above. Since lane 1 job D the Script Lab panel's **Watch folder...**
watches with `linkset: true`, and its tree shows the object; **Try the example scripts** still watches without
it, because the examples are separate scripts. The panel follows whichever mode the last watch used.

`lab_watch` also takes `script_memory` (as in `lsl_run`), given to every run of the folder.

Time of a folder run: with no `seconds` in the options the object runs for 10 simulated seconds plus 2 for each
script, at most 60 (a big collar needs more than the flat 10 that `lsl_run` gives). `seconds` given to
`lab_watch` always wins (0 to 3600). The folder's answer has `seconds` (what was used) and `time_note` (one
plain sentence; at 60 it says that this is the longest automatic time and to give `seconds` for more). Nothing
waits in real time, and the real-time and step limits of every script are unchanged, so a runaway script still
stops with its own `limit` line.

- The object is named after the folder. Scripts and notecards right in the folder, and in a subfolder named
  `Root` (any case), are in the root prim, link 1. Every other subfolder is one child prim, links 2, 3, ...
  in name order (upper and lower case alike). A folder inside a prim's folder is not read (prims are not
  nested); this is a note, not a problem. A script's name (`llGetScriptName`) is its file name without
  `.lsl`; a notecard is a `.txt` or `.notecard` file, named without the extension, one line per text line.
- Every saved script or notecard runs the whole folder again, once (also when files are added or removed).
  `runs` counts these folder runs.
- All scripts are checked at once. The folder runs only when every script compiles and no limit is broken:
  at most 32 scripts (the sandbox's limit for one object) and 256 prims, at most 262 144 bytes per file and
  1 048 576 bytes for all scripts and notecards together, notecards as in `lsl_run`'s `inventory`, paths
  inside the folder up to 255 characters, object, prim, script and notecard names up to 63 characters, and
  every script and notecard name used once in the object (the sandbox keeps one inventory per object).
  The 5 000-entry and link rules above apply too.
- Every log entry names its source: an entry of a script has `script`, `prim` (the prim's folder name; the
  root prim without a `Root` folder has the object's name) and `file`; an entry no script made (an input,
  the sandbox itself) has `prim` (the prim an input went to, else the root) and `source: "sandbox"`. The
  scripts in the answer's `objects` have `file` and `prim` too.
- Endless loops: every script has `lsl_run`'s limits. An endless loop stops after 500 000 steps or 2 seconds of
  real time in its event, so a folder full of endless loops stops after about 2 seconds per script at most (60 seconds
  for the whole run), each stop in the log with its script and prim.
- In `lab_result`, `linkset` is `true` and every script's result has `script`, `prim`, `link`, its own
  `valid`, `errors` and `warnings` (each with `file`, `script`, `prim` and `link` as well), and either
  `result` (the run of the whole folder, the same for every script) or `not_run` (why the folder did not
  run) with `problems`. A script that is not part of the object (below a prim's folder, or a file that
  breaks a limit) has `read_error` with the reason. `folder_result` is the whole folder's answer: `linkset`
  (`object`, `folder`, `prims` with their `scripts` and `notecards`, `problems`, `notes`), `check` (every
  script's errors and warnings), `result` or `error`, `run` and `file` (the file whose change started it).

#### Record and replay: `lab_replay` (job A3)

The user's clicks on props, menu answers and typed RLV lines can be saved as a recipe in the object folder
(**Record what I do** in the Script Lab panel). After every save of a script the program replays the recipe and
says in plain words what changed since last time. `lab_replay` does the same replay on request, so an assistant
can use the same recipe; it may also write the file itself. The code is `src/scriptlab/labrecipe.*` and the
recording and replay part of `labwatcher.*`; the panel part is in [SCRIPT_LAB.md](SCRIPT_LAB.md), "Record and replay".

- The recipe is `recipe.rlvtest` at the top of the folder watched with `linkset: true`, plain text, one step per
  line (the scenario format proposed in [RLV_TOOLS_REPO.md](RLV_TOOLS_REPO.md)): `touch <prim name>` (a click on
  that prim), `menu <button text>` (presses that button in the newest open `llDialog`, or sends the text to an
  `llTextBox`), `send <RLV line>` (from the object named by the last `object <name>` line, `panel` at first),
  `say <channel> <text>` (the avatar's own chat line on that channel, as `lsl_event` with type `chat`),
  `wait <seconds>` (0.1 to 60). Lines that start with `#` are notes. At most 200 steps, lines of at most 1 024
  characters, files of at most 65 536 bytes.
- Test lines: `expect [not] <fact key> [text]` is checked right after the step before it (at the start when it comes
  first). The fact with that key must be true (with `not`: must not be true) and, when text is given, its state
  must contain it, in any case. Keys: `lock:<name>`, `colour:<prim>`, `said:<prim>`, `blocked:<action>`, `step:<n>`,
  `menu`, `run`, `stopped` (the `key` of `frames` facts). At most 200 expect lines. An unknown key refuses the
  recipe with its line number. The command line runner for files is described in [SCRIPT_LAB.md](SCRIPT_LAB.md),
  "Tests with pass or fail".
- `lab_replay` takes no options. It runs the whole folder from the start in a world of its own with an RLV state
  of its own (the panel, `rlv_state` and the world `lsl_event` talks to are not touched), with the `seconds` and
  `inputs` of `lab_watch`, then each step one simulated second after the one before (a wait adds its seconds).
  A step that cannot be done (no prim of that name, no menu open, every script stopped, an RLV line refused) is
  skipped and listed as a fact.
- The answer has `ran` (`false` with `error` when the folder did not run), `steps`, `done`, `passed` (`true` when
  the folder ran and no expect line failed; also `true` with no expect line), `expects` (how many expect lines),
  `failures` (one object for each unmet expect line, in file order: `line`, `step` (the moment, 0 for the start) and
  `text`, such as `Line 7: expected blocked:sendim, but it is not true here.`), `facts` (plain
  sentences of what is true at the end: an object that holds `@detach` is locked, every blocked action, the colour
  of each prim a script coloured, the last line each prim said to the owner or on channel 0, a menu still open,
  every script stopped), `changes` (one sentence each, for example `Before: Cuffs was locked. Now: it is not
  locked.`; empty when nothing changed), `first` (`true` when there was nothing to compare with), `run`,
  `recipe`, `steps_text` and `log` (the replay's event log, with a `step` line before each step).
- For the Script Lab player (job B3): `frames`, one moment right after the start and one right after every step,
  each with `step` (0 for the start), `t` (simulated seconds), `log_end` (the entries of `log` before it had
  happened by then), `done`, `text` (the step in plain words, `Start.` for the start) and `facts` (objects with
  `key`, such as `lock:Cuffs`, and `text`, the sentence true at that moment); and `first_difference`, the first
  moment whose facts differ from the replay before, or `null` (nothing differs, or nothing to compare with).
- For Improve a setup (queue 1, item 5, part b): `weight` (`valid`, `scripts`, `reserved` bytes kept in Second
  Life, `limited`, `sent`, `received`, `unused` and `rows`, one per script still in the object: `name`, `prim`,
  `limit`, `used`, `sent`, `received`, `unused`, `ignored`, `stopped`), `weight_changes` (one sentence each, for
  example `Before: 9 messages got, 6 not used. Now: 3 got, 0 not used.`) and `weight_compared` (`false` when the
  replay before kept no weight). The weight is written to `recipe.rlvresult` too (`=weight <count>` and one
  `=script <limit> <used> <sent> <received> <unused> <ignored> <stopped> <name>` line per script).
- The facts, a fingerprint of every moment (`@<moment> <16 hex digits>` lines, job B3) and the changes are
  written to `recipe.rlvresult` next to the recipe (`[key] sentence` lines and `#` notes); that file is the
  "before" of the next replay. The sandbox is deterministic, so the same scripts and the
  same recipe give the same facts.
- Refused: no folder watched as one object, no recipe, a recipe with no steps, and a recipe with a mistake (the
  line and the reason).
- `lab_result` (with `linkset: true`) also answers `recording` (`true` while the user records), `recipe`
  (`recipe.rlvtest` when the folder has one, else `null`) and `replay` (the newest replay, as `lab_replay`
  answers it, or `null`).
- **Improve a setup through the API (job 23):** `lab_result` (with `linkset: true`) also answers `improve`, what the
  Script Lab page Improve a setup shows, made by the same functions: `ran` (`false` with `not_run` when the folder did
  not run), `weight` (as above: `valid`, `scripts`, `reserved`, `limited`, `sent`, `received`, `unused` and `rows`),
  `replayed`, `compared` and `weight_changes` (what changed since the replay before), `suggestions` (what can be
  better: `kind`, `script`, `file`, `line`, `text`), `can_run` (one per script: `script`, `file`, `prim`, `verdict`
  (`runs`, `runs_with_notes`, `stops`, `does_not_compile` or `not_run`), `works`, `missing`) and `log_full`. The page's
  two buttons need no command of their own: Import a setup is `lab_watch` with the folder and `linkset: true`, and
  Record today's behaviour makes `recipe.rlvtest`, which an assistant may write itself and then run with `lab_replay`.
  An assistant improves a setup by editing the scripts with its own file tools; the watcher runs the folder again, and
  `improve` shows the new weight and suggestions.

## Set up an AI assistant

There is one MCP server, `tools/mcp/pinglymotion_mcp.js` (Node, built-in modules only). The Windows zip and
each release have a folder `mcp` next to the program (made by `tools/ci/package_mcp.sh`):

- `PinglyMotion.mcpb`: the extension for the Claude app (the server packed with its manifest);
- `pinglymotion_mcp.js`, with `commands.json` and `ASSISTANT_GUIDE.md` next to it: the server for ChatGPT and
  other AI tools;
- `README.txt`: the three guides below in plain text, so they work offline, and "How it's kept safe".

In the program, the **AI Assistant** button opens the same guides (dialog **Connect an AI**, `src/aiconnectdialog.*`).
It never shows a path of the user's account: it names the files, opens the folder with the file selected (**Show
the file**) or copies the command (**Copy the command**). Tell us what worked with another AI in
[issue 414, "Connect another AI: tell us what worked"](https://github.com/pingledingle-tech/PinglyMotion/issues/414).

### Claude: the extension

No file editing and no typed paths:

1. Unzip the download first (do not open the `.mcpb` from inside the zip). Nothing else has to be
   installed: the extension runs on the Node that the Claude app brings.
2. In PinglyMotion click the **AI Assistant** button, pick **Claude** and click **Show the file**: the `mcp` folder
   opens with `PinglyMotion.mcpb` selected.
3. In the Claude app open **Settings > Desktop app** and click **Manage** next to **Extensions**. Click
   **Advanced settings**, then **Install Extension...** (section **Extension Developer**), and pick
   `PinglyMotion.mcpb`. Follow the prompts to finish. Older layout of the Claude app: **Settings > Extensions >
   Advanced settings > Install Extension...**. In some versions the installed extension is listed under
   **Settings > Plugins**. Companies and teams can block own extensions in the Claude app; then an administrator
   has to allow it. Anthropic's help page:
   [Getting started with local MCP servers on Claude Desktop](https://support.claude.com/en/articles/10949351-getting-started-with-local-mcp-servers-on-claude-desktop).
4. In PinglyMotion click **Turn on AI Assistant** (it is off at every start).
5. In a new chat in the Claude app, ask: "Raise the avatar's right arm and show me a picture." If
   Claude asks for permission to use PinglyMotion, allow it; if it does not ask, that is fine.

Update: install the `PinglyMotion.mcpb` from the new download the same way (step 3). The extension holds no
settings and no key; it talks only to `127.0.0.1` and checks that it really is PinglyMotion
before it sends the key. The extension is
built from this repository by `tools/mcp/build_mcpb.py` and is not signed. Claude Desktop ships its own
Node, so nothing else has to be installed.

### ChatGPT: the desktop app's config.toml (not yet tested)

ChatGPT's "Add a custom MCP server" form only takes a web address or a tunnel, so it cannot be used for a server
that runs only on the user's PC. The ChatGPT desktop app, the Codex CLI and the IDE extension share one settings
file, `config.toml` in `CODEX_HOME` (by default `.codex` in the user's home folder); see OpenAI's page
[Model Context Protocol](https://developers.openai.com/codex/mcp), "Configure with config.toml". A local server is
a table with a command and its arguments.

**Connect ChatGPT** in the dialog (`CodexConfig` in `src/aiassistant.*`):

- copies the file first to `config.toml.backup-<yyyyMMdd-HHmmss>` (a new name every time, never over an
  older backup), then writes the new file in one step;
- adds this at the end, or, when the table is there, changes only its `command` and `args` lines (every other
  byte stays as it was; the line endings of the file are kept):

  ```toml
  [mcp_servers.pinglymotion]
  command = "node"
  args = ['C:\path\to\PinglyMotion\mcp\pinglymotion_mcp.js']
  ```

  (the path is a TOML literal string in single quotes, so its backslashes stay as they are);
- changes nothing when the entry is already right, and refuses (changing nothing) when the file names
  PinglyMotion or `mcp_servers` in a form it cannot change safely: an inline table, a dotted key, two tables, an
  array of tables, a sub-table without the table, or a `url` entry;
- says whether Node is installed (the app starts `node`), and says so plainly when it is not.

Then restart the ChatGPT app and turn the AI Assistant on.

### Other or local AI tools (not tested by us)

Most AI tools that can start a local MCP server (stdio) need the command `node` and the argument: the full
path of `pinglymotion_mcp.js` in the `mcp` folder. **Copy the command** puts `node "<path>"` on the clipboard.
Anything that does not speak MCP can use the plain HTTP commands described above.

### How it's kept safe

- It only works on your own PC: it listens on `127.0.0.1` only.
- It is off each time PinglyMotion starts, and never turns on by itself.
- There is a new secret key each time it is turned on.
- Requests from web pages are refused (the `Origin` and `Host` checks).
- Turn off locks every AI out and deletes the key.

It has been through a security review and is tested automatically on every change: see the
[security report](SECURITY_AUDIT_21NOV.md).

### Use it

Start PinglyMotion and turn on the AI Assistant (the button in the status bar, or start it with `--control`).
Then ask the assistant to pose the figure. The tools are listed even when PinglyMotion is not running,
and say what to do if one is called then. Restart the assistant after updating PinglyMotion: a new MCP
server refuses to talk to an old PinglyMotion.

## Good to know when posing

- Read `docs/ASSISTANT_GUIDE.md` first: the MCP tool `read_guide`, or the resource
  `pinglymotion://guide`, gives an AI assistant the same text (Second Life's rules, the skeleton,
  typical poses, the work rhythm and known mistakes) before it starts posing.
- Frame numbers start at 1, like the counter in the program. Frame 1 holds the reference pose
  that Second Life compares the others with, so it is protected: pose from frame 2.
- Angles are degrees, as in the rotation fields. Each joint bends around its own axes, for
  example the elbow (`lForeArm`) around Y and the knee (`lShin`) around X. `joints` shows the
  allowed range per axis; angles outside it are reduced and the answer says so.
- The classic joints keep their old names (`hip`, `abdomen`, `chest`, `neck`, `head`, `lShldr`,
  `lForeArm`, `lHand`, `lThigh`, `lShin`, `lFoot` and the `r` ones). Bento joints start with `m`.
- `screenshot` draws the current frame, 4:3, whatever the size of the window. With `views`, `frames`,
  `labels`, `trail` and `markers` it draws several pictures in one image (see above).
- `set_camera` turns the camera around the figure (`view`: front, back, left, right, three_quarter, or an
  `angle`; also `height` and `distance`; `reset: true` for the start view). Left and right are the figure's
  own sides. It never changes the animation, so use it instead of turning the hip to see the side.
  `joint` (a name from `joints`, for example `rHand`) makes the camera look at where that joint is now
  instead of at the middle of the figure, for example a hand over the head (phase 2c-a). The distance is
  the one the 3D view's Picked joint view (F key) uses, 20 for a hand, 18 for the head and the face
  bones, 60 for other joints, unless `distance` is given (10 to 500 with a joint, 30 to 500 without);
  `view`, `angle` and `height` still turn it. The answer adds `joint` and `target` (x, y, z, where the
  camera looks). An unknown name gives the same error as the other commands. A later `set_camera`
  without `joint` looks at the middle of the figure again; without `joint` every call is as before.
- `set_figure` shows the female or male body. It only changes the display; the saved BVH is the same.
- `play` and `stop` do the same as the Start and Stop buttons under the timeline: `play` plays from the current frame (from the loop-in frame when it is on the last frame), repeating between the loop points while Loop is on (Options > Loop playback, or the Loop switch next to the buttons). To replay from the start, send `set_frame` with frame 1, then `play`.
- Mirroring (Tools > Mirror) applies to commands too: with it on, posing a left joint also poses the right one.

### Script Lab: `damage` and `game_control` inputs (WP-08, group 4)

Two more `inputs` types for `lsl_run`, raising the events a script cannot get on its own in the sandbox (both are simulated,
see [LSL_GAP_FUNCTIONS.md](LSL_GAP_FUNCTIONS.md)):

- `damage`: `damage` (a number above 0), `damage_type` (a whole number, default 0 = `DAMAGE_TYPE_GENERIC`); `name`/`id` say who hit. The
  object takes the damage (an attachment's wearer does): `on_damage(1)` comes first and `llAdjustDamage` can change the amount, then the health
  falls (`llGetHealth`, 100 at the start, never below 0), `final_damage(1)` follows, and an attachment whose wearer reaches 0 gets `on_death`.
- `game_control`: `buttons` (the `GAME_CONTROL_BUTTON_*` masks added together), `axes` (six numbers from -1 to 1), `mode` (0 to 4, default 0).
  Scripts in an attachment or on a seat that someone sits on get `game_control(id, buttons, axes)`; the state is kept for `llGetGameControlMode`,
  `llGetGameControlModeButtons` and `llGetGameControlModeAxes`.
