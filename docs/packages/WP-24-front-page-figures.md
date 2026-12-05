ID: WP-24
Title: Moving Figures on the Front Page
Status: done
Owner-approved: yes
Priority: 24
Reason: Web idea 2 ("Animation previews on the homepage", WISHES.md). The project owner approved the four web ideas on 5 Dec 2026 02:08 Oslo («Bpm kjør 4 web kjør»); this is the first of them. Gain: visitors see what the program does before downloading it; a moving figure explains it better than a sentence. The page text stays a draft until the owner has read it.

## Tasks

- [x] 1. The clip file (`tools/site/build_preview.py` writes `docs/preview/clips.json`): four public clips of the reference library (Mesh2Motion, CC0 1.0: Greeting, Charleston, Jumping jacks, Happy walk) turned into joint positions per frame, the reference pose left out, the hip kept in the middle, the floor at the lowest point of each clip. The builder refuses every source but Mesh2Motion, so private and training clips cannot reach the website through it. About 60 KB (13 KB packed).
- [x] 2. The section on the front page in all six languages, straight after the top: four small stick figures drawn live in the browser (`docs/preview/preview.js`), turning slowly from side to side so they read as 3D; one Pause/Play button for all; credit line with the licence. They start stopped when the system asks for less motion, stop when scrolled out of sight, and without JavaScript the section shows its text only. Nothing is fetched from another site and nothing is stored. Tests: `tests/test_site_front_preview.py` and the browser test `tools/web/preview/page_test.mjs` (workflow `site-front-preview.yml`: both themes, phone width, every language, keyboard, no JavaScript). The Pages workflow copies the figures to the website.
- [x] 3. The owner reads the new page text (English first; the other languages are AI first drafts like the rest of the front page) and says yes; then the pull request is marked ready and merged. The owner said «Ja» on 5 Dec 2026 07:02 Oslo.

## Limits

- The figures are simple stick figures, not the program's own avatar; the program draws the real Second Life body.
- Only four clips. More (or other) clips are one line in `CLIPS` in the builder, but only from Mesh2Motion unless the owner decides otherwise.
