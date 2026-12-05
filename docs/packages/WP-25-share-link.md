ID: WP-25
Title: Share an Animation as a Link
Status: done
Owner-approved: yes
Priority: 25
Reason: Web idea 5 ("Share an animation by link", WISHES.md). The project owner approved the four web ideas on 5 Dec 2026 02:08 Oslo («Bpm kjør 4 web kjør»); this is the second of them. Gain: show a draft to a friend or an SL group by sending one link, without sending files. The animation lives inside the link, so no server stores anyone's animation. The owner read the page text and approved it («Ja», 5 Dec 2026 07:02 Oslo).

## Tasks

- [x] 1. The share page `docs/share.html` (site path `/share.html`, script and style in `docs/sharelink/`): reads an animation packed into the link after `#`, checks it, and plays it as a figure that can be turned; Play/Pause, a time slider, and "Download as .bvh". Nothing is uploaded, nothing is stored, nothing is fetched from another site.
- [x] 2. "Make a link" on the same page: choose a .bvh file, get the link, copy it. The page says how long the link is and warns when it is too long for many chat programs.
- [x] 3. Tests (58 browser checks, green locally in headless Chromium): `tests/test_site_share.py` and the browser test `tools/web/share/page_test.mjs` (workflow `site-share.yml`): a link plays, a file becomes a link that plays the same motion, a broken or oversized link gives a plain message, keyboard, both themes, phone width, no JavaScript. The Pages workflow copies the page to the website.
- [x] 4. The owner reads the page text (what is sent where) and says yes; then the pull request is marked ready and merged. The owner read the text and said «Ja» on 5 Dec 2026 07:02 Oslo.

## Limits

- A link holds the motion only: a .dingle file gives short links (key frames only; the wave example is about 1,300 characters), a BVH file gives long ones (every frame; a one-second clip is about 5,000 characters). The page warns above 1,000 characters (Second Life chat) and 8,000 characters (many chat programs), and refuses links over 1,000,000.
- The page draws a stick figure, not the program's Second Life body.
- The page is English only for now, like the Script Lab page.
- Making a link from inside the program (a menu item) is not part of this package.
