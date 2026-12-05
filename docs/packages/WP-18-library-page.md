ID: WP-18
Title: Library Page on the Website
Status: active
Owner-approved: yes
Priority: 1
Reason: Web idea «bibliotek-side med de 531 offentlige klippene». The project owner started it on 5 Dec 2026 01:28 Oslo with «Ta 1, 2 3, 4, 6 8» (item 2 is this page). Gain: anyone can look at the ready-made moves, see each one move, read its licence and download the BVH from the website, without installing the program. Because it changes the website, the pull request stays a draft until the owner has read it.

## Tasks

- [x] 1. A page `docs/library.html` on the website (script and clip list in `docs/library_page/`): every public clip as a card with its name, short text, length, a small moving stick-figure preview (plays while the mouse points at it; a click, a tap or Space keeps it playing; with "reduce motion" only a click plays it), its licence and credit line, and a BVH download link. Search box and filters for source and tag. Six languages like the other pages; clip names and texts stay in English.
- [x] 2. Only clips whose licence allows passing them on: `tools/site/build_library.py` writes the page's list from `library/index.json` with a fixed list of allowed sources and refuses any other source. The BVH files are copied to the site by `pages.yml`.
- [x] 3. Automated tests: the list matches `library/index.json`, no other source slips in, every file exists, the page has six languages and the facts it must say; a browser test (`tools/web/library/page_test.mjs`, workflow `site-library.yml`, 31 checks) that searching, filtering, the preview, the download, the languages, the dark theme and a phone-wide window work.
- [x] 4. A link to the page from the front page (the "531 ready-made moves" card and the links at the bottom, six languages).
- [ ] 5. The owner reads the page and says it may be published (the pull request stays a draft until then).

## Licences checked (5 Dec 2026)

- Mesh2Motion: CC0 1.0 (licence file of the source repository). Allowed; credit given anyway.
- CMU Graphics Lab Motion Capture Database: its FAQ says "The motion capture data may be copied, modified, or redistributed without permission" (read 5 Dec 2026). Allowed. No formal licence text: the page says so, and shows CMU's acknowledgment line.
- Not on the page: Quaternius (removed from the repository 3 Dec 2026, licence forbids passing on the assets), 100STYLE (not in the reference library), clips made with text-to-motion tools, and any private clip. None of these are in `library/`.

## Limits

- The preview is a simple stick figure, not the program's 3D view or a Second Life avatar.
- We are hobbyists. Licence readings are ours, not legal advice.
