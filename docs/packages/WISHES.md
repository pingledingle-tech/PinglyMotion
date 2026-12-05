# Wishes

One list of every wish for PinglyMotion, so no wish is forgotten. A wish that already has a work package or a line in [PARKED.md](PARKED.md) is only linked here; its details live there and are not written twice.

Rules (`CLAUDE.md`, "Wishes"): every new wish is written here at once, by the agent that hears it. Every job says in its final report which wishes it finished and which it did not. No wish lives only in a chat. Private wishes stay in the project owner's private notes and are written here only as "private wishes, kept outside the repository".

Source: "owner" is the project owner; an AI is named by its role (for example "Pingle-Works AI", "Antigravity"), never by a person's name. Status uses the six words of the project: Done (merged), Running (open pull request), Next (approved, waits for a slot), Waiting (needs the owner's answer or "start"), Parked (set aside by the owner), Dropped (the owner said no).

| Date | Source | Wish | What the user gains | Status | Where |
|---|---|---|---|---|---|
| 2026-12-04 | Pingle-Works AI | Script Lab log is not cut off in long runs | The whole log of a long test can be read | Done: merged 4 Dec (WP-15 tasks 6 to 8) | [WP-15](WP-15-script-lab-web.md) |
| 2026-12-04 | Pingle-Works AI | Script Lab loading delay (a script waits as when it is loaded in Second Life) | Tests catch scripts that break during the delay after rez or attach | Done: merged 4 Dec (WP-15 tasks 6 to 8) | [WP-15](WP-15-script-lab-web.md) |
| 2026-12-04 | Pingle-Works AI | L$ balance in Script Lab (money the avatar has) | Shops and payment scripts can be tested with a balance | Done: merged 4 Dec (WP-15 tasks 6 to 8) | [WP-15](WP-15-script-lab-web.md) |
| 2026-12-03 | Pingle-Works AI | Several RLV avatars, Linkset Data from start, scripts that sit still, `log_types` | Two locked users tested at once, smaller logs | Done: merged | [WP-14](WP-14-script-lab-four-wishes.md) |
| 2026-12-02 | Pingle-Works AI | Touch position, download fallback, empty key value (wishes 1, 2, 7) | Correct touch tests; the checker downloads even when the API refuses | Done: merged | [WP-08](WP-08-script-test-cli.md) |
| 2026-12-02 | Pingle-Works AI | Memory report per script, several avatars at one object, time jump (wishes 3, 4, 5) | Scripts near 64 KB warned; daily limits tested in seconds | Done: merged | [WP-08](WP-08-script-test-cli.md) tasks 8-10 |
| 2026-12-02 | Pingle-Works AI | Replace a script in a running object (wish 6) | Test that a script survives another one vanishing for a moment | Waiting: unsure gain, proposed Parked, no owner decision | none yet |
| 2026-12-04 | owner | Save own animations from the Aurora viewer as BVH clips, with text cards, for the text-to-motion library | Own animations become clips the assistant can find and open | Done: merged; Aurora's own Export .bvh writes the files, `library_cards --own` makes the cards | [AURORA_LINK.md](../AURORA_LINK.md) |
| 2026-12-04 | owner | Script Lab as its own web page | Anyone checks an LSL script in the browser without installing | Done: owner «1 kjør den» (4 Dec); bridge, sandbox gaps, page and publishing merged; owner read the privacy text («ok», 4 Dec 18:39) | [WP-15](WP-15-script-lab-web.md) |
| 2026-12-04 | owner | Whole program in the browser (open and save still unverified) | Try without installing | Done: A-1 and A-2 merged; part 3 (every file in and out of the browser, open, save, import and export seen working in headless Chromium) merged with pull request 722; publishing the page waits for the owner | [WP-05](WP-05-web-and-slua.md) |
| 2026-12-04 | web AI | Animation previews on the homepage | People see what the program does before downloading | Waiting: needs owner's "start" | none yet |
| 2026-12-04 | web AI | Public library page (the public clips with licence and credit) | Animators browse and download clips without the program | Waiting: needs owner's "start" | none yet |
| 2026-12-04 | web AI | Share an animation by link (data inside the link, no server) | Show a draft to a friend without files | Waiting: needs owner's "start"; the web program now opens and saves files (WP-05 part 3) | none yet |
| 2026-12-04 | web AI | "Try in your browser" points to the real web program, not the mockup | An honest demo instead of a drawing | Waiting: the web program now works (WP-05 part 3); publishing it needs the owner to read the page first | none yet |
| 2026-12-04 | Kimodo recipe AI | Turn a whole folder of Kimodo BVH files into Second Life BVH from the command line (today one file at a time with File > Import BVH from another skeleton) | Many Kimodo drafts become library clips with text cards (`library_cards --own`) in one step | Done: owner said "Ja, start" (4 Dec); `tools/motion2sl_bvh.cpp` turns a whole folder into Second Life BVH | `tools/kimodo/README.md` |
| 2026-12-04 | owner | Text to motion (sentence to a draft from the library) | Describe a motion in words and get a first draft | Done: merged (combine clips, search from a sentence, recipe tested on 20 sentences). Kimodo on a rented machine: the owner said «Ja» (4 Dec) to a step-by-step recipe only, kept in the owner's private notes; nothing more is approved | [WP-16](WP-16-text-to-motion.md) |
| 2026-12-03 | owner | SLua level 2 / runtime | Newer Second Life scripts checked too | Running: owner «Kjør slua også» (5 Dec 02:05); part 1 (check and run SLua in pinglyscript) in a pull request | [WP-20](WP-20-slua-checker.md) |
| 2026-12-03 | owner | Layered animations, foot lock, two-way Aurora link | Small motion on a dance; feet stay put; pose back from Aurora | Done: merged | [WP-11](WP-11-layered-animations.md), [WP-12](WP-12-foot-lock.md), [WP-13](WP-13-aurora-two-way.md) |
| 2026-12-03 | owner | Two figures anchored together | Couple poses fit different body shapes | Done: owner «Ta 1, 2 3, 4, 6 8» (5 Dec); the hold and Edit > Hold a hand on the other figure... merged 5 Dec | [WP-19](WP-19-two-figures-held.md) |
| 2026-12-03 | owner | LSL templates for furniture and poseballs | An exported animation becomes a working sit object | Done: owner «A» («Start nå», 4 Dec 20:13); pose ball and furniture templates in `examples/sit/`, checked with pinglyscript | [WP-17](WP-17-sit-templates.md) |
| 2026-12-03 | owner | Joints on and off | Work on one arm while the rest plays | Done: merged 5 Dec (WP-21) | [WP-21](WP-21-joints-on-off.md) |
| 2026-12-03 | owner | BPM help for dances | Keys on the beat without counting frames | Parked: carried over from IDEAS | [PARKED.md](PARKED.md) |
| 2026-12-03 | owner | Posing Animesh | Animesh makers pose creatures in the editor | Parked: carried over from IDEAS | [PARKED.md](PARKED.md) |
| 2026-12-03 | owner | Bring body shape and outfit from Aurora | The figure looks like the user's avatar | Parked: no decision to start | [PARKED.md](PARKED.md) |
| 2026-12-01 | owner | Copy, give and owner change in the sandbox (WP-09 parts 3, 4) | Vendor and gift scripts tested | Done: approved 5 Dec, merged with the copy-and-give pull request | [WP-09](WP-09-object-lifecycle.md) |
| 2026-11-28 | owner | Other PARKED lines: easing icon, simpler body, more UI languages, code signing, homepage polish, RLV repository, Bento face, `llRegionSayTo` between prims, video to animation, shared pose library, connect another AI | See each line | Parked | [PARKED.md](PARKED.md) |
| 2026-11-28 | owner | AI and animation tools (rest), teaching texts, viewer bridge | See the package | Waiting | [WP-02](WP-02-ai-scriptlab-tools.md), [WP-06](WP-06-community-and-ideas.md) |
| ongoing | owner | Video to motion, Mesh2Motion, free bridge from Blender | Start animations without a mocap suit or paid tools | Parked: ideas only | [IDEAS.md](../IDEAS.md) |
| - | owner | Private wishes, kept outside the repository | - | - | - |
