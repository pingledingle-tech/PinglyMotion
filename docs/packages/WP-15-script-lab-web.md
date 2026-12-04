ID: WP-15
Title: Script Lab as Its Own Web Page (write, check and run LSL in the browser)
Status: running
Owner-approved: yes
Priority: 15
Reason: Running: the bridge and the sandbox gaps are merged; the page (tasks 2 to 4) has an open pull request, and publishing (task 5) waits for the owner to read the privacy text. The project owner approved the plan "Script Lab as its own product", variant A (a web page only), on 4 Dec 2026 09:12 Oslo: «1 kjør den, sjekk hva som er mulig med å koble til KI også». The second half of that sentence (AI on the page) is exploration only, kept in the owner's private notes; nothing about AI is built in this package. On 4 Dec 2026 09:23 Oslo the owner added three gaps in the Script Lab sandbox that the Pingle-Works tests found after WP-14 («Kan ikke den jobben ta det», about: the log is cut in long runs, no delay when scripts are loaded, no L$ balance); they are tasks 6 to 8, built in the sandbox so `pinglyscript` and the web page get them from the same code. Gain: anyone who writes LSL can write, check and try a script in the browser without installing anything, and nothing leaves their own browser.

The page lives on GitHub Pages next to the homepage, with no domain of its own and no server. It is built from the same Script Lab code as the program and `pinglyscript` (`src/scriptlab/`, the `pinglymotion_script` library), so nothing is kept twice. Script Lab stays in PinglyMotion as it is.

## Tasks

- [x] 1. The bridge: one JSON entry over `pinglyscript`'s own commands (check, rlv, run with a test file) plus the editor's suggestions, help texts, the LSL names and the example scripts (`src/scriptweb/`), built for the browser (Qt for WebAssembly, target `pinglyscript_web`) by the workflow `scriptlab-web.yml`, with a desktop test (`tests/scriptweb`) and a test in headless Chromium.
- [x] 2. The page: an editor (CodeMirror 6, MIT) with LSL colours, Check, Run and RLV check with the answers in a list (click a line to go there), the example scripts, and the sentence that a run is a simulation, not Second Life. Follows `docs/mockup/index.html`, `DESIGN_CHARTER.md` and `DESIGN_SYSTEM.md`, with automatic tests in a browser.
- [x] 3. Suggestions and help while writing: the names and RLV commands of the program's suggestion engine, with their plain help sentence; errors and warnings marked in the text as you write.
- [x] 4. Keeping and taking the script: the script is kept in the user's own browser (never sent anywhere), downloaded as a `.lsl` file or copied for Second Life; opening a `.lsl` file from disk.
- [ ] 5. Publishing: the page at `/scriptlab/` of the homepage, a link from the homepage and the pinglyscript page, credits (CodeMirror, Firestorm RLVa, Linden Lab's LSL definitions, Qt), and a short privacy sentence. Website text about privacy waits for the owner to read it before it is published (draft pull request).

- [x] 6. The whole log in long runs: `log_limit` of `lsl_run` (2000 to 200000), `pinglyscript run` keeps 200000 unless its test file says otherwise, and a cut log says where it stops (`log_limit`, `log_cut_after`).
- [x] 7. A script starts a moment after it is loaded: `start_delay` on a script, a one-script object or a one-script run; events before the start are dropped; a `script_start` log entry.
- [x] 8. L$ balances: `balance` for the owner and for avatars; `llGiveMoney`, `llTransferLindenDollars` and `money` inputs move simulated L$ and fail with too little; `balances` in the answer and the expectation `balance`.

## Limits

- No "Live" folder: browsers other than Chrome and Edge cannot open a folder on disk. Can come later.
- No 3D figure and no SLua.
- A run is a simulation with a simulated clock, not Second Life; the page says so next to every run.
- The host (GitHub Pages) sees the visitor's IP address when the page loads, as every web host does; the page says so.
