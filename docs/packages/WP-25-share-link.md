ID: WP-25
Title: Share an Animation as a Link
Status: active
Owner-approved: yes
Priority: 25
Reason: Web idea 5 ("Share an animation by link", WISHES.md). The project owner approved the four web ideas on 5 Dec 2026 02:08 Oslo («Bpm kjør 4 web kjør»); this is the second of them. Gain: show a draft to a friend or an SL group by sending one link, without sending files. The animation lives inside the link, so no server stores anyone's animation. The page text stays a draft until the owner has read it.

## Tasks

- [ ] 1. The share page `docs/share/index.html` (site path `/share/`): reads an animation packed into the link after `#`, checks it, and plays it as a figure that can be turned; Play/Pause, a time slider, and "Download as .bvh". Nothing is uploaded, nothing is stored, nothing is fetched from another site.
- [ ] 2. "Make a link" on the same page: choose a .bvh file, get the link, copy it. The page says how long the link is and warns when it is too long for many chat programs.
- [ ] 3. Tests: `tests/test_site_share.py` and the browser test `tools/web/share/page_test.mjs` (workflow `site-share.yml`): a link plays, a file becomes a link that plays the same motion, a broken or oversized link gives a plain message, keyboard, both themes, phone width, no JavaScript. The Pages workflow copies the page to the website.
- [ ] 4. The owner reads the page text (what is sent where) and says yes; then the pull request is marked ready and merged.
