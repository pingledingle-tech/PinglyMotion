ID: WP-23
Title: BPM Help for Dances (beat grid on the timeline)
Status: done
Owner-approved: yes
Priority: 23
Reason: Idea 7 of the parked list, merged on 5 Dec 2026 (pull request "BPM help for dances"). The project owner approved it on 5 Dec 2026 02:08 Oslo («Bpm kjør 4 web kjør»). Gain: a dance maker places keys on the beat without counting frames by hand.

## Tasks

- [x] 1. **Edit > Beat grid...** sets the tempo of the music (beats per minute, or by tapping the beat), the beats in a bar and the frame of the first beat (frame 1 by default: frame 0 is Second Life's reference frame). It shows how many frames one beat is at the animation's frame rate. Saved with the animation in its `.dingle` file.
- [x] 2. The timeline draws a thin line on each beat and a thicker line at the start of each bar while the beat grid is on.
- [x] 3. With **Keys snap to the beat** on, a key dragged on the timeline lands on the nearest beat.
- [x] 4. **Edit > Put keys on the beat** moves every key of the open animation to its nearest beat, as one step that Undo takes back; a key whose beat already has a key on that joint stays, and the status line says how many moved and how many stayed.
- [x] 5. Automatic tests: the beat arithmetic, saving and reading, the menu items and the mockup, the dialog (keyboard and size), snapping and Put keys on the beat. Owner test steps (how a dance feels on the beat) in `docs/testing/next-beta.md`.

## Limits

- The program does not listen to music: the tempo is typed or tapped.
- A beat that falls between two frames goes to the nearest frame, so at 30 frames a second and 128 beats a minute the beats are 14 and 15 frames apart in turn.
- A BVH file does not keep the beat grid; a `.dingle` file does.
- Nothing here is tested in Second Life.
