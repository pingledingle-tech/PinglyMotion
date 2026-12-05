ID: WP-28
Title: A Moving Figure on the Script Lab Web Page
Status: done
Owner-approved: yes
Priority: 28
Reason: Web idea 4 of 4 ("Script Lab on the web with the figure", FUNN_web_muligheter idea 6 in the owner's notes). The project owner approved the four web ideas on 5 Dec 2026 02:08 Oslo («Bpm kjør 4 web kjør»); this is the last of them. Gain: someone writing a pose ball, a dance ball or an AO script sees the figure move when the script starts an animation, and stand still when it stops it, right in the browser, without installing PinglyMotion or logging in to Second Life. The owner read the page text (what is read where, nothing is sent) and said «ja» (5 Dec 2026 08:52 Oslo).

## Tasks

- [x] 1. The stand-in motions (`tools/site/build_scriptlab_figure.py` writes `docs/scriptlab/figureclips.js`): a few public clips of the reference library (Mesh2Motion, CC0 1.0), each answering the animation names a script usually uses (for example `stand`, `wave`, `dance1` to `dance8`, `sit`, `sit_ground`, `walk`, `kneel`, `clap`). The builder refuses every source but Mesh2Motion, so private and training clips cannot reach the website through it.
- [x] 2. The figure on the Script Lab page (`docs/scriptlab/figure.js`): after Run, the run log's `animation_start` and `animation_stop` lines are replayed on a stick figure that can be turned; Play run, Pause and a time slider over the simulated seconds; the newest animation that still plays drives the figure, and it stands when none plays. Each animation name in the run gets a stand-in chosen by its name, which the visitor can change, or the visitor's own .bvh file, read only in this browser and never sent or stored. Starts stopped when the system asks for less motion.
- [x] 3. Tests: `tests/test_site_scriptlab_figure.py` (the clip file is up to date, only Mesh2Motion, no address outside the site) and the browser test `tools/web/scriptlab/figure_test.mjs` (a run that starts and stops animations moves and stops the figure, name matching, own .bvh file, keyboard, both themes, phone width, less motion) with a stand-in program, and once more with the real Script Lab program in the workflow `scriptlab-web.yml`.
- [x] 4. The owner reads the page text and says yes; then the pull request is marked ready and merged. The owner read the text and said «ja» on 5 Dec 2026 08:52 Oslo.

## Limits

- A stick figure, not the program's Second Life body; one figure for the run (the owner's avatar), also when several objects start animations.
- Animation priorities are not blended: the newest animation that still plays moves the whole figure.
- Stand-in motions only look like what a name suggests; the real animation in Second Life is the one in the object.
- The page is English only, like the rest of the Script Lab page.
