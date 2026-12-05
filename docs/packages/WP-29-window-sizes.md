ID: WP-29
Title: Play Always in View, Large Text and Every Window Size
Status: done
Owner-approved: yes
Priority: 29
Reason: The project owner, 5 Dec 2026 08:39 Oslo, on fixing the text that overflows at 200 percent Windows text size: «Ja, men har du rettet tidslijevinduet også?»; 08:40: «Det henger ikke sammen hvis man lager vinduet større eller mindre. SJekk alt»; 08:41: «og dra i alle vinduer og se om det inne fl¨ølger med» and «alle kanter og str». Gain: the Start button and the other playback controls can always be reached, whatever the window size, the text size or a layout saved by an older version, and every window and dialog can be dragged bigger or smaller at any edge or corner without its content being cut.

## Tasks

- [x] 1. Timeline: the frame slider, Set key, Start / Stop / Replay from start / Frame back / Frame forward / Loop, the loop points, the frames and the speed stand under the tracks in a part that never scrolls away; only the tracks and the easing tiles scroll when the panel is low (`src/panelcontent.h`). Before, Start was below the panel's edge in most window sizes, also on a first start at 150 and 200 percent text and always with a low panel from an older saved layout. The tracks may get as low as one line of text, so the window still fits a 1366 x 768 screen at 200 percent text.
- [x] 2. The timeline's start height and its fitting while the panel settles count the controls under the tracks (`src/panelwindow.h`, `src/pinglymotionwindow.cpp`).
- [x] 3. Text at 200 percent: 23 buttons, sliders and fields with a least height in pixels (a design token) now get that height or the height their text needs, whichever is more, also after a change of text size (`src/textroom.h`). Before, the words of a 32 pixel button were cut in a low window at 200 percent (found in the Script Lab help and guide).
- [x] 4. Dialogs: a dialog whose content does not scroll sideways can no longer be dragged narrower than its content (`src/dialogfit.cpp`; the Script Lab guide was cut on the right). View > Lighting... now uses the same helper as every other dialog (content scrolls, Reset and Close stay in view, fits the screen).
- [x] 5. Tests that drag every window at each edge and corner (left, right, top, bottom and the four corners) to the smallest size, half, double and a large size, at 100 and 200 percent text, and check that the content follows (fills the window, nothing sticks out, no control below what it needs, scrolls where it is too small) and the buttons stay in view: all 21 dialogs (`tests/dialogfit`), the Lighting dialog (`tests/mainwindow`), the three panels popped out (`tests/uirender`, mainpanels), the Library popped out (`tests/librarypanel`), Script Lab on each tab and a popped tab (`tests/scriptlabwindow`). The main window from 800 x 600 to 3840 x 2100 at 100, 150 and 200 percent, with the timeline fitted and at 40, 150 and 250 pixels as from an old layout, made smaller and bigger again: Start, Set key and the controls in view, nothing cut (`tests/uirender`, mainpanels). The check itself is tested (`tests/uirender`).

## Limits

- At 200 percent text the narrow layout needs a window at least 680 pixels high (the controls under the tracks never scroll away); a 1366 x 768 screen has room for it, a smaller screen at 200 percent does not.
- The tests run without a screen (Qt offscreen); how the fixed controls feel in the real Windows program is an optional step in `docs/testing/next-beta.md`.
