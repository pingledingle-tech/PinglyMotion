# Script Lab on the web

Work package: [WP-15](packages/WP-15-script-lab-web.md). A web page where anyone can write, check and try an LSL script in the browser, without installing anything. It runs the same Script Lab code as PinglyMotion and `pinglyscript`, so a script gets the same answers in all three. Everything runs in the visitor's own browser: the script is never sent anywhere.

Status: the bridge (part 1) and the page (parts 2 to 4, `docs/scriptlab/index.html`) are built. The Pages workflow (`pages.yml`) builds the program with `scriptlab-web.yml` and publishes the page at `/scriptlab/` of the homepage, linked from the front page and the pinglyscript page; the privacy page says what the page keeps in the browser.

## How it works

- **The program behind the page** is `pinglyscript_web` (`src/scriptweb/scriptwebmain.cpp`), built with Qt for WebAssembly (QtCore only, no window). It makes three files: `pinglyscript.js`, `pinglyscript.wasm` and `pinglyscript.data` (the example scripts of `examples/scriptlab`, at `/examples` in the browser).
- **One entry:** the page calls the C function `pinglyscript_call` with one JSON request and gets one JSON answer (`src/scriptweb/scriptwebapi.h` lists the requests). `check`, `rlv` and `run` are `pinglyscript`'s own commands with `--json` (`pinglyscriptRun` in `src/cli/pinglyscript.cpp`): the command-line tool and the page share every line of that code. `suggest`, `help` and `names` come from the editor's suggestion engine (`src/scriptlab/labsuggest.*`, `rlvsuggest.*`), and `examples` lists the example scripts.
- **In the page:** `docs/scriptlab/bridge.js` loads the program and gives `ask(request)`.

  ```js
  import { loadPinglyScript } from './bridge.js';
  const lab = await loadPinglyScript('.');
  lab.ask({ op: 'check', name: 'door.lsl', source: 'default { state_entry() { llOwnerSay("Hi"); } }' });
  // { ok: true, exit: 0, result: { command: 'check', passed: true, level: 'syntax-checked', files: [...] } }
  ```

- **Script names** from the page are made safe (`ScriptWeb::safeName`: letters, digits, `_`, `-` and `.`, ending in `.lsl`, at most 64 characters). A request over 4 MB is refused.
- **A run is a simulation** with a simulated clock, not Second Life; every `run` answer carries that sentence (`simulation`), and the page shows it.

## The page

`docs/scriptlab/index.html` with `scriptlab.js` (the buttons) and `scriptlab.css` (only tokens from `site.css` and the `syntax` colours of `design_tokens.json`), one folder below the homepage so it shares `site.css`, `site.js` and the theme switch.

- **Editor:** CodeMirror 6 in `docs/scriptlab/editor.js`, bundled from `tools/web/scriptlab/editor/editor-src.js` (`npm install && npm run build` in that folder; never edited by hand). The LSL colours take their word lists from the program (`names`), the suggestions come from `suggest`, help on hover from `help`, and errors and warnings are marked in the text as you write (a wavy line and a mark by the line number, from `check`).
- **Buttons:** Check, Run (simulated seconds, RLVa or RLV, an optional test file in the same JSON as `pinglyscript run --test`) and Check RLV lines. The findings list jumps to the line when clicked. Ctrl+Enter runs, Ctrl+Shift+Enter checks.
- **Run log:** the whole log (up to 200000 lines, as `pinglyscript run`), with a line that says how many lines and whether the log was cut; simulated L$ balances above the log when the test file gives balances.
- **The script stays in the browser:** kept in this browser's `localStorage` (`pinglymotion-scriptlab`: name, text, seconds, viewer, test file) after every change; Download .lsl saves a file, Copy puts it on the clipboard, Open .lsl reads a file from disk (at most 1 MB). The file name is cleaned to letters, digits, space, `-`, `_` and `.`, ending in `.lsl`.
- **Simulation note:** the page says above the editor and after every run that a run is a simulation, not Second Life.
- **The figure (WP-28):** `docs/scriptlab/figure.js` (with `figure.css`) replays the run's `animation_start` and `animation_stop` log lines on a stick figure that can be turned (buttons, arrow keys, drag): Play run, Pause and a slider over the simulated seconds; the newest animation that still plays moves the figure, it stands when none plays, and after the end the last animation keeps playing. `scriptlab.js` sends each run's answer as the event `scriptlab:run` and New or a new file as `scriptlab:reset`. Each animation name gets a stand-in motion from `figureclips.js` (built by `tools/site/build_scriptlab_figure.py` from public Mesh2Motion clips only, CC0 1.0): a clip that answers the name (`stand`, `wave`, `dance1` to `dance8`, `sit`, `sit_ground`, `walk`, `kneel`, `clap` and more), else one that answers a word of it, else a dance. The visitor can choose another stand-in or one of their own .bvh files (at most 5 MB, read with the BVH reader of the share page `docs/sharelink/share.js`, kept only while the tab is open, never sent or saved). It starts stopped when the system asks for less motion. One figure for the whole run, and priorities are not blended.

## Build and test

- **Workflow:** **Script Lab web** (`.github/workflows/scriptlab-web.yml`), on pull requests that change the Script Lab code, `src/scriptweb/`, `src/cli/pinglyscript.*`, the page or `tools/web/scriptlab/`, and by hand. Never a required check. It installs the same Qt for WebAssembly and Emscripten as the web trial build (`docs/DEV.md`, "The web trial build"), configures with `-DPINGLYMOTION_WEB=ON` and builds only the target `pinglyscript_web`. The artifact `scriptlab-web` holds the three files, the test summary and the build log.
- **Browser test:** `tools/web/scriptlab/bridge_test.mjs` serves the build and `docs/scriptlab/` (`tools/web/scriptlab/serve.mjs`), loads the program in headless Chromium through `bridge.js`, and asks the same questions as the desktop test: version, check (good and bad script, with the line of the error), run (what the script said, a run-time error as a finding, a test file), RLV check, suggestions with help, names, example scripts and a wrong request. It prints the load time and the file sizes.
- **Page test:** `tools/web/scriptlab/page_test.mjs` serves the page with the built program next to it and clicks through it in headless Chromium: Check, a finding that jumps to its line and its mark in the text, Run with the whole log of a 3000-line run, simulated L$, a broken and a working test file, Check RLV lines, Ctrl+Enter, suggestions, examples, keeping the script after a reload, Download, Open, the cleaned name, Copy, New, help on hover, both themes and a phone-wide window. It saves screenshots of both themes and the phone width in the artifact.
- **Figure test:** `tools/web/scriptlab/figure_test.mjs` clicks through the figure: a run that starts `wave`, starts `dance1`, stops both (`tools/web/scriptlab/figure_stub/four_steps.lsl`) moves and stops the figure at the right seconds, name matching, another stand-in, an own .bvh file and a broken one, Play/Pause, the slider with the keyboard, turning, New, a run without animations, both themes, a phone-wide window, less motion and no request outside the page. With `--stub` it uses a stand-in program (`figure_stub/pinglyscript.js`, never published) and needs no WebAssembly build; the workflow runs it that way and once more with the real program, where the example `anim_wave.lsl` waves after one second and a touch stops it. `tests/test_site_scriptlab_figure.py` checks the clip file and the page without a browser.
- **Desktop test:** `tests/scriptweb` (`ctest -R scriptweb`) checks the same entry built for the desktop (the library `pinglyscript_webapi`), without a browser.
- **Link settings:** the program is a plain `ADD_EXECUTABLE`, not `QT_ADD_EXECUTABLE`, because the page is our own. Its Emscripten settings (`-sMODULARIZE=1 -sEXPORT_NAME=createPinglyScript`, the exported functions) are given after the libraries on the link line, because Emscripten keeps the last value of a setting and Qt's own libraries bring settings for Qt's loader.

## Licence

Qt for WebAssembly is linked statically; PinglyMotion is GPL 2 or later and Qt is also GPL 3, so the web program is shipped under the GPL 3 with its source (as the web trial build, `docs/DEV.md`).
