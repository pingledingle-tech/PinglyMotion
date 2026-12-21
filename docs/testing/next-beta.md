# Beta Test Checklist (`v0.9.0-beta.1`, the next build after `v0.3.0-beta.10`)

Short, disposable checklist for features that need human eyes in the Windows build. Archive this file under `docs/testing/archive/` when a beta cycle is completed.

## Untested areas from `v0.3.0-beta.2`

- [ ] **3D view & theme:** Floor and bone/ring lines follow light/dark theme (`T`), keyboard focus ring, fog off at start, View menu entries, old menus removed.
- [ ] **Beginner view & helper mode:** Helper switch and hint cards, text scaling (`Ctrl+0`), beginner animation view and Reset layout.
- [ ] **Props & saving:** Edit props like Second Life (arrows, `Ctrl`, `Ctrl+Shift`, `Esc`, `Ctrl+Z`) and save/reopen props in `.dingle` and `.prp`.
- [ ] **Script Lab:** Pop out / Put back tabs, props from prims, channel map and player, *Improve a setup* memory estimate (PR #521), and cuff set with chains and hanging (PR #526).

## New in the next build

- [ ] **Solo HUD on Windows:** Wear one updated measurement HUD, enable Aurora MCP and start Solo.cmd (5 minutes). Check that the row counter increases and a private report appears after the end marker.

- [ ] **Script Lab sub-tabs (WP-01 Part B):** Watch the example folder. Does the list of parts on the left of Live scripts and Type commands feel easier than the long page?
- [ ] **Parts in windows of their own:** Pop out Object, then Script, then the whole Object and Script group, and close the windows. Is it clear where each one went and how to get it back?
- [ ] **Script Lab 3D controls (WP-01 Part C):** On the Script side, look around with Alt + drag, orbit with Ctrl + Alt + drag and focus with Alt + click, also with Maya or Blender chosen in Setup. Does it feel like Firestorm?
- [ ] **Prop blink:** Click a prop. Is the short blink easy to see without being annoying?
- [ ] **Leash to something outside (WP-07):** Watch the cuff set example, turn on Show effects in 3D view, then touch the cuffs and choose Leash and a cuff. A line goes from the cuff's leash point to a small square in front of the figure. Does it read as a leash held outside the cuffs?
- [ ] **Dragging Script Lab (WP-01 AZ2):** Float Script Lab, pop out a tab or a part, then drag the Script Lab window by its title bar. Do the other windows follow it, and does a part window you drag alone stay alone?
- [ ] **Unsaved work after a crash:** Change an animation, wait two minutes, then end PinglyMotion in Task Manager. Start it again. Does it offer the work back, and does Open it show your change as unsaved?
- [ ] **Program icon in the taskbar:** Start PinglyMotion (from the zip and from the installer). Is the stick-figure icon on the taskbar button, in the title bar and in Alt+Tab, not Windows' plain one?


## WP-32 (the pose on your Animesh, optional)

- [ ] **Live pose on an Animesh:** Needs the Aurora build from the fork branch `build/livemesh-pose-target` (source `feat/livemesh-shape-read`). In Aurora, rez one of your own Animesh objects and open the Poser on it. In PinglyMotion turn on the live link and choose **Setup > Show the pose on: Selected Animesh**. Does the Animesh take the pose while you edit, and does another resident see nothing?
- [ ] **The Animesh script in Second Life:** Put `examples/animesh/animesh.lsl` and two of your animations into an Animesh object. Does it play the first, and does a touch play the next?

## Aurora fixes in our fork (optional, a separate test build)

Needs the Windows build of the fork branch `build/aurora-fixes-12dec` (the eight fixes, no live link in it). Only what a person must judge; the fork's own tests cover the rest. Nothing is sent to Aurora.

- [ ] **Keep FK after a key (5358):** In the animation editor switch a joint to FK and set a key. Does the joint stay in FK, and does picking another joint, or choosing IK, put it back as before?
- [ ] **Poser Start again (3236):** Pose, press Stop, change the animation or pose, press Start. Does Reset all go back to the pose of that moment, not the first one?
- [ ] **Ears and jaw (3972):** In the Poser use Position on an ear or the jaw. Does only that joint move, and does the head stay still? Do arms, legs and neck still bend as a chain?
- [ ] **Hover from @adjustheight (5637):** Wear something that sends `@adjustheight`. Do your feet touch the ground, with no float or sink?
- [ ] **Outfit portrait (3857):** Make an Auto Portrait in a pose. Does the face keep the expression and the eyes as they play?
- [ ] **Animation preview (6179):** Open the preview of an animation with a long name. Is it as wide as in Firestorm?
- [ ] **AO sit and turn (3266, 5767):** Sit with an AO sit set: does the base sit start first and never take the joints of the set's sit? Turn on the spot, then stop: does the turn animation end with the turn?

## Hands tab: spread and copy (optional)

- [ ] **Spread the fingers:** Open the Hands tab, pick **Flat**, then move **Spread the fingers** from Together to Wide. Do the fingers fan out in a natural way on the figure (and in Second Life after export, with a Bento or mesh hand)?

## WP-23 (BPM help for dances, optional)

- [ ] **Keys on the beat:** Open a dance or `wave.dingle`, choose **Edit > Beat grid...**, play a song you know and press **Tap the beat** with it, then **Use this grid**. Are the beat lines easy to see in both themes without hiding the keys?
- [ ] **Does it dance on the beat?** Choose **Edit > Put keys on the beat**, export the animation and play it in Second Life (or in Aurora with the live link) with the same song. Do the moves land on the beat?

## Body on the floor after an import (optional)

- [ ] **A crawl or a kneel on the floor:** Choose **File > Import BVH from another skeleton** with a text-to-motion file of a crawl, a kneel or a sit on the floor (leave **No floating or sinking** ticked). Do the knees, hands or feet touch the floor in the 3D view and in Aurora with the live link, instead of hanging in the air?

## Audit 8 Dec: tabs on top and Bodies and hover (optional)

- [ ] **Tabs on top:** Open **View > Library**. Do the tabs **Selected joint | Library** stand at the top of the right panel, where you easily see them and switch back?
- [ ] **Bodies and hover:** Open **View > Body > Bodies and hover...** with a body that has no poses. Does **Remove body** look calm next to the list (red text, not a big red block), and is the line "No poses yet. Press Add pose to start." easy to see, also in Japanese or Chinese?

## WP-01 Part A (first start and Reset layout)

- [ ] **First start window:** On a fresh start the bottom panel shows every control without a scroll bar, and the 3D view still feels big enough to work in.

## WP-29 (Play always in view, optional)

- [ ] **Timeline in a small window:** Make the main window small, then big, also at 200 percent text (Ctrl and +). Start and the other play buttons stay at the bottom of the timeline and only the tracks above them scroll. Does that feel right?

## WP-02 Part C (fingers in Second Life, optional)

- [ ] **One hand pose in Second Life (C7):** In PinglyMotion make a hand pose (for example Hands tab > Pointing on the right hand, with the arm raised), export it with **Finger priority** 4 or 5, upload it and play it on your avatar with mesh hands. Does the hand hold the pose while the body HUD or AO plays its own hands? Do the fingers stay bent the right way?

## WP-02 Part E (more library clips, optional)

- [ ] **New library clips:** Open the Library and search for crawl, sneak, chicken and get up. Play the preview of a few. Do they look like their names? Clips that look broken can be told by name and dropped later.

## WP-02 Part F (text to motion, optional, needs an NVIDIA RTX card)

- [ ] **A motion from a sentence (F1):** Make one motion with the Kimodo helper (`docs/TEXT_TO_MOTION_GUIDE.md`), for example "walk forward slowly" for 4 seconds. Then ask your AI in PinglyMotion to import it with `import_motion`, kept in one place and with the end matching the start. Does the walk look natural on the figure, and do the feet stay calm?

## WP-16 (text to motion on your own PC, optional)

- [ ] **A draft from a sentence:** Ask your AI in PinglyMotion: "make an animation from the sentence: sitter og vinker". It searches the library, puts the legs of a sitting clip together with the arms of a waving clip, and shows you two variants. Play both. Does it look like someone sitting and waving, and is one of them good enough to finish by hand?

## Private animations (optional)

- [x] **Three private test animations (BQ):** Approved by the project owner on the private test page, 3 Dec 2026; the notes stay private. The files and the steps are on your private test page only. Watch each one on your avatar in Second Life and say better or worse than what you have, with one sentence about what looks wrong.

## WP-04 (the new Pingle AO in Second Life, optional)

- [ ] **Hover slider and Save:** Make the AO as `examples/ao/README.md` says, wear it, choose Kne, press Hover and move it with `+1` and `-1`. Does the avatar move at once? Press Save, choose Lay, then Kne again. Does Kne come back at the saved height?
- [ ] **Ground sit per pose:** Choose Kne. Do you sit on the ground in the Kne pose? Choose Stand. Do you stand up? Sit on a chair and choose Kne: nothing should happen.
- [ ] **Crawl from a floor pose:** In Kne, hold the forward key. Do you stand up and crawl? Let go. Do you sit down in Kne again, and does the switch look acceptable?
- [ ] **Outfit in the AO menu:** Setup > Outfit > New outfit, type a name. Save a hover for Kne in it, then switch back to Standard. Does the height change when you switch?
- [ ] **Hover on furniture:** In Stand, sit on a chair. Does the chair decide the height (the AO does not move you)? Stand up. Does the Stand height come back within a few seconds?
- [ ] **Restraints before ground sit:** Wear Real Restraint cuffs and choose Kne. Does the AO only sit you down and say so in chat, and does the restraint's own ground sit animation and height play?
- [ ] **The Kne pose:** Upload `examples/ao/Kne.anim` and `Kne B.anim` from the zip, play each on yourself on the ground. Which one is right, and is it too high or too low (the hover fixes that, not the animation)?
- [ ] **The crawl walk:** Upload `examples/ao/Crawl walk.anim`, put it in the AO and crawl from Kne. Do the hands and knees look planted while they carry you, or do they slide?
- [ ] **The other poses (optional):** Upload the `.anim` files in `examples/ao/` (Stand, Bundle, Kneel up, TT Bow, Doggie, Belly, Lay, Crawl, Neck) with exactly those names, put them in the AO and try each. Does each look like what its name says (my reading is in `examples/ao/README.md`), and is it too high or too low (Hover fixes that, not the animation)? Say which ones are wrong.
- [ ] **The neck layer (optional):** Choose Doggie, Belly or Crawl. Does the head look forward and sway a little? Choose Lay: does the head go back to the pose's own?

## WP-17 (sit templates in Second Life, optional)

- [ ] **A pose ball from your own animation:** Export an animation with File > Export for Second Life (.anim), upload it, and put it with `examples/sit/poseball.lsl` into a small prim. Click the prim. Do you sit and play the animation, does the ball hide, and does it come back when you stand? Is the avatar too high or too low (change `SIT_OFFSET` at the top of the script)?
- [ ] **Furniture with a menu:** Put two or more animations and `examples/sit/furniture.lsl` into a chair. Sit, pick another pose from the menu, touch the chair for the menu again and press Stand. Does every step work as the menu says?

## WP-05 (the program in a browser, optional)

- [ ] **The web trial build:** On GitHub open Actions > Web trial build, run it on `main` and download the artifact `pinglymotion-web` (steps in `docs/DEV.md`, "The web trial build"). Serve the folder (`python3 -m http.server`) and open `PinglyMotion.html` in Chrome. Does the whole window appear, can you turn the figure and click a joint, and does File > Open show your computer's file picker?
- [ ] **Files in the browser (part 3):** In that page open one of your own animations with File > Open, then File > Export for Second Life. Does Chrome ask where to save the .anim, and does the file upload and play in Second Life like one from the Windows program?

## WP-08 (script questions in Second Life, optional)

- [x] **LSL questions (WP-08 part 5):** Done by the project owner in Firestorm on 4 Dec 2026, together with the RLV questions (`tools/firestorm/rlv_questions.lsl`). Every difference found is fixed; the answers are in `reference/lsl/` and `reference/rlv/`.
- [ ] **Long messages (optional, about 2 minutes):** Run `tools/firestorm/lsl_questions.lsl` once more the same way, but paste the nearby chat into Notepad and save it as a text file in your Downloads folder instead of pasting it into the chat. Then your AI can count the long `x` lines exactly (where Second Life cuts a long message).
- [ ] **Two worn objects (optional, about 3 minutes):** Make two boxes. Put `tools/firestorm/rlv_two_objects.lsl` in the first and `tools/firestorm/rlv_two_objects_helper.lsl` in the second, and wear both. Touch the first and wait until nearby chat says `RLVREF|# done`. Copy the chat from `RLVREF|# start` and give it to your AI (`tools/firestorm/chat_to_rlvref.py` makes a reference file from it). It only hides hover text for a moment and clears it after each question.
- [ ] **Pathfinding questions:** The same way as the LSL questions, with `tools/firestorm/lsl_questions_pathfinding.lsl`, in a box standing on the ground. The box may walk up to 2 metres for about 15 seconds. Wait until `LSLREF|#|done` (about 20 seconds) and copy all of nearby chat, error lines too.
- [ ] **Other questions:** The same way as the LSL questions, with `tools/firestorm/lsl_questions_misc.lsl` (god-mode functions, protected linkset data, materials, day cycle). Wait until `LSLREF|#|done`, copy nearby chat, then delete the box.
- [ ] **Limits questions (optional, about 2 minutes):** The same way as the LSL questions, with `tools/firestorm/lsl_questions_limits.lsl` (forced delays, menus, chat limits). You get one instant message, a link dialog, the map twice and about eight menus: answer none of them. The chat test sends about 500 lines; your other objects may be quiet for 10 seconds. Wait until `LSLREF|#|done`, copy all of nearby chat (error lines too), then delete the box.
- [x] **Event and time questions:** Done by the project owner in Firestorm on 10 Dec 2026 (twice, the same answers). 27 of 29 answers were the same; the two differences (a timer during `llSleep`, the fastest timer) are fixed. The answers are in `reference/lsl/firestorm_2026-12-10_events.lslref`.

## WP-09 (what an object keeps in Second Life, optional, about 4 minutes)

- [ ] **Take, rez, copy and reset a box:** Make a box (Build > Create) and paste `tools/firestorm/lsl_questions_lifecycle.lsl` into a new script in its Contents, Save. Then: (1) touch the box; (2) take it and drag "Q box" from your inventory to the ground; (3) Edit, hold Shift and drag an arrow to copy it, then touch both boxes; (4) delete one of them and say `/7 reset` in chat; (5) drag "Q box" from your inventory into the box's Contents and say `/7 rez`; (6) give "Q box" from your inventory to your second avatar, and as that avatar accept it and drag it to the ground. Copy all `LSLREF|` lines from nearby chat of both avatars and give them to your AI (`compare_lsl_chat.py --test tools/firestorm/lsl_questions_lifecycle.json`). Delete the boxes and "Q box" in both inventories afterwards.

## WP-10 (simple Blender meshes as props, optional)

- [ ] **A mesh prop:** On the Props tab press **Mesh file** and pick `examples/meshes/stool.glb`. A stool stands on the floor next to the figure. Does it look like a stool, at a size that fits the avatar, and is the light on it right from all sides?
- [ ] **Your own mesh:** Export a simple object from Blender as `.glb` (Apply all transforms, Compression off) and add it the same way. Does it stand the right way up and at the size you made it?
- [ ] **A mesh in Script Lab:** Put `stool.glb` into a prim's folder of a folder you watch, turn on Show effects in 3D view. Does the prim's prop take the stool's shape?
- [ ] **A sleeve that bends (A2):** Press **Mesh file** and pick `examples/meshes/sleeve.glb`. A blue sleeve sits on the figure's left arm. Play an animation that moves the left arm (or turn the left forearm): does the sleeve bend at the elbow and stay on the arm without gaps?
- [ ] **Your own rigged clothes (A2):** Export a rigged top or skirt from Blender (Avastar or Bento Buddy rig) as `.glb` with its armature, Compression off, and add it the same way. Does it sit on the body where it sat in Blender, and does it move with the body?

## WP-11 (a small motion on top of a dance, optional)

- [ ] **Preview on top of a dance:** New animation, then turn the head and raise one arm from frame 2 on (leave every other joint alone). File > **Preview on top of a dance...** and pick `library/mesh2motion/m2m_dance-charleston.bvh` from the zip. Press Play. Does the figure dance with your head and arm on top, and does it look like one movement?
- [ ] **In Second Life:** Export it with **Only the joints this animation moves (a layer)** ticked (priority 5), upload it, start any dance on your avatar and then your layer. Do only the head and the arm change, and does the dance go on underneath?

## WP-12 (foot lock, optional)

- [ ] **Feet that stay put on import:** File > Import BVH from another skeleton, pick a walk or a dance from video, tick **Keep the feet on the floor** and open it. Play it: does a foot that stands on the floor stay put, and do the knees still look natural?
- [ ] **Keep the feet still on a library clip:** Open a walk from the Library, choose **Edit > Keep the feet still** and play it. Do the feet slide less? Press Ctrl+Z: is the clip back as it was?

## WP-19 (two figures held together, optional, Expert mode)

- [ ] **A hand on the partner's shoulder:** View > Expert mode, open a dance from the Library, then File > Add a second figure with another dance. Make figure 1 active and turn the arm nearest figure 2 so its hand rests on figure 2's nearest shoulder on the current frame. Then **Edit > Hold a hand on the other figure...**: pick that hand, that shoulder (**Left upper arm** or **Right upper arm**) and **Where the hand is now**, and press **Hold the hand**. Play it: does the hand stay on the shoulder while both dance, and does the arm still look natural?
- [ ] **Undo:** Press Ctrl+Z. Is the arm back as it was?

## WP-13 (pose back from Aurora and whole animations in Aurora, optional, needs our Aurora fork build)

- [ ] **Whole animation in Aurora:** Build the fork's branch `feat/livemesh-shape-read`, turn on LiveMesh preview in Aurora and the Aurora link in PinglyMotion. Open a library clip and press Start. Does your avatar play the whole animation smoothly at the same speed as PinglyMotion, and does Stop leave it on the frame you stopped on?
- [ ] **Pose back from Aurora:** On a stopped frame, let the pose show on your avatar, open Aurora's Poser and move one hand away from your outfit. In PinglyMotion choose **Edit > Take the pose from Aurora**. Does the hand come back the way you set it in Aurora, and does Undo take it back?

## WP-21 (joints on and off in Aurora, optional, needs our own Aurora build)

- [ ] **One arm while a dance plays:** Turn on the live link to Aurora and play a dance or an AO pose on your avatar in Aurora. In PinglyMotion pick the right collar and press **Only this limb** at the bottom of the Selected joint panel, then turn the arm. Does only the right arm follow PinglyMotion while the rest of the body keeps dancing? (If the rest of the body freezes instead, Aurora keeps the last pose for joints that are not sent; say so, and the fix goes into our Aurora fork.)

## WP-27 (Bento face, optional)

- [ ] **Expressions on the figure:** Open an animation, go to a frame after frame 1 and open the Joints panel's **Face** tab. Pick **Smile**, then **Eyes closed**, then **Angry**, and move **Strength**. Do the faces read as what the tiles say on the figure in the 3D view?
- [ ] **Blinks and eyes in motion:** Open a library idle, press **Blink every few seconds** and **Look at the camera** on the Face tab, and play it. Do the blinks look natural (not too fast, not too often), and do the eyes stay on you while the head moves?
- [ ] **On your own head in Second Life:** Export a short animation with a smile and a blink (priority 4 or higher), upload it and play it on your avatar with your Bento head. Is the smile visible, and does the head's own expression HUD get in the way?

## WP-29 task 6 (the timeline follows the window, optional)

- [ ] **First look:** Open the program in the browser (Try in your browser) or on Windows with View > Reset layout. Is the figure with its tool buttons on the left clearly visible, and do Start and the speed tiles fit without hunting? Make the window narrower and wider: do the button rows break into two lines only when they must?

## WP-26 (body shape from Aurora, optional, needs our own Aurora build for the first step)

- [ ] **Your body on the figure:** Build the fork's test build of branch `build/livemesh-shape-read` (zip under the run's Artifacts), turn on LiveMesh preview in Aurora and the live link in PinglyMotion, then choose **View > Body > Take the body shape from Aurora**. Does the figure look about as tall as your avatar, with arms and legs of the same length, and do the feet still stand on the floor?
- [ ] **A hand on the hip:** With your body shape on the figure, put a hand on the hip in PinglyMotion and look at your avatar in Aurora. Does the hand touch the hip in both, or is one of them off?
- [ ] **It comes back:** With your body shape on the figure, close PinglyMotion and open it again. Does the figure still have your body (the status line says "from last time"), and does **View > Body > Default body shape** take it away for good?

## Living hands in the library clips (optional)

- [ ] **Hands that live:** Open the Library, pick **Slow walk**, then **Greeting**, then **Jog**, and press **Use this** on each. Do the fingers move in a natural way (soft while walking, open while waving, firmer while running), without twitching?
- [ ] **Make the fingers move:** Open one of your own animations without finger keys, go to the Hands tab and press **Make the fingers move**. Does it look better than stiff hands, and does **Undo** take it away?

## WP-35 (Japanese and Chinese, optional)

- [ ] **Another language:** Open Setup, choose **日本語** under Language, close and start PinglyMotion again. Do menus, buttons and the Setup window fit, with no cut-off text or empty boxes instead of letters? Do the same with **简体中文**, then go back to **Same as this computer**.

## New in beta.9 (optional)

- [ ] **The new program icon:** After unpacking beta.9, look at PinglyMotion on the taskbar, in the window corner and on the Start menu or desktop shortcut. Is the glowing stick figure easy to see on a light and on a dark background, also small?
- [ ] **Update from beta.4:** Start beta.4 with the update check ticked in Setup. Does it offer beta.9 (the numbers 5 to 8 were skipped on purpose) and install it?
- [ ] **The script checker on your own scripts:** Run `pinglyscript check` on an OpenCollar or restraint script you use in Second Life. Are the new warnings (an RLV line without a key, a key compared with NULL_KEY before it was set, a listen that keeps growing) useful, or do they shout about things that are fine?
- [ ] **Two prims that talk:** In Script Lab, put a script that uses `llRegionSayTo` to a child prim's key into a linked object. Does only that prim hear it, as in Second Life?

## New in beta.10 (optional)

- [ ] **Update from beta.9:** Start beta.9 with the update check ticked in Setup. Does it offer beta.10 (a signed update) and install it? (The name beta.10 is used because beta.5 is older than beta.9 and would be refused.)
- [ ] **Coverage table in Script Lab:** Open Script Lab, run *Improve a setup* on an example. Is the table of which script lines ran easy to read, and does it show which lines no test reaches?

## New in v0.9.0-beta.1 (optional)

- [ ] **Update from beta.10:** Start beta.10 with the update check ticked in Setup. Does it offer v0.9.0-beta.1 (a signed update, the version number jumps from 0.3 to 0.9 on purpose) and install it? Does the What's new window come once after the update?
- [ ] **A crawl that loops in place:** Open `examples/ao/Crawl walk.dingle`, export it as .bvh, then bring that file back with File > Import BVH from another skeleton. Does the clip keep its own start pose and height (no easing into a standing pose, no sinking), and does the loop join without a jump?
- [ ] **The sim analyser HUD:** Put `examples/simscan/` in a HUD as its README says and wear it in a busy region. Are the numbers and pages easy to read, and does it stay quiet when you do not touch it?
- [ ] **Sim analyser 1.1, parcels and heights (about 10 minutes):** Wear the four scripts of `examples/simscan/` as the README says. After about two minutes, does the Parcels page say «Areal: alt funnet (65536 m²)» and is the parcel count right for the region? Fly, then choose Tur → Høyder and type `0 300`: does it visit both heights? Then Rapport → Eksport: save the chat and give it to your AI (`slmformat.py` reads it).
- [ ] **Sim analyser 1.2, owners, worn and stopped (about 10 minutes, optional):** Put the fifth script `simscan_people` into the HUD as the README says. On a parcel you own, open page 13 (Eiere): after a minute, does it say «Teiger lest» with your own parcel answered, and on a region where you have no rights «Ingen svar»? Page 14 (Vedlegg per avatar): do the numbers look sane next to the viewer's Active Scripts? Page 16: press «Vis i chat» and read the guide; are the menu paths right in your viewer?
