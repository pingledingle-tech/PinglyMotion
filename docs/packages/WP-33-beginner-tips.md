ID: WP-33
Title: A Plain Tip on Every Button, Tab and Slider
Status: done
Owner-approved: yes
Priority: 33
Reason: The project owner, 5 Dec 2026 16:19 Oslo, answered «2 ja» to the job chat's list of waiting items, where item 2 was "Texts for beginners: every button gets a simple explanation". Gain: a beginner can rest the mouse on any control and read in plain words what it does, without short forms or Second Life words left unexplained.

## Tasks

- [x] 1. An automatic test (`tests/tooltips`) that walks the real main window, at the start and again with a joint picked, and fails for every button, slider, field, choice list and tab without a tip, with an empty tip, with a tip that only repeats a short name, with a tip longer than the voice guide allows (`docs/TEACHING_TEXTS.md`, rule 9), or with a short form left unexplained (BVH, `.anim`, RLV, LSL, SLua, Bento, BPM, IK and others go with their explanation in the same tip). The check of the rules is tested too.
- [x] 2. The Animate side: every control of the top bar, the start card, the Joints and Selected joint panels, the Hands and Face tabs, the props, the timeline and the Library has a plain tip (62 new or clearer tips; for example Set key, the loop points, frames per second, Pull the limb with what IK means, the four joint tabs and every prop field). A working button now says what it does, not only why it is greyed when it is.
- [x] 3. Script Lab: shorter tips, and RLV, SLua and HUD are said in plain words where they stand (for example "RLV lines tell the viewer what to block"); the mockup and the register in `docs/TEACHING.md` changed with them.
- [x] 4. The dialogs: the same test walks all 21 dialogs (the list of `tests/keyboardfocus`); about 45 new tips, for example every choice in Setup and the welcome card, the beat grid, the AI connection, the export and the updates. OK, Cancel, Close, Done and Apply need no tip.
