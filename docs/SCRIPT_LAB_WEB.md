# Script Lab on the web

Work package: [WP-15](packages/WP-15-script-lab-web.md). A web page where anyone can write, check and try an LSL script in the browser, without installing anything. It runs the same Script Lab code as PinglyMotion and `pinglyscript`, so a script gets the same answers in all three. Everything runs in the visitor's own browser: the script is never sent anywhere, except when the visitor uses AI help with their own key and agrees (below).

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

- **Script names** from the page are made safe (`ScriptWeb::safeName`: letters, digits, `_`, `-` and `.`, ending in `.lsl`, or in `.luau` or `.slua` for an SLua script, at most 64 characters). A request over 4 MB is refused.
- **SLua (WP-20 part 3):** the web program is built with the SLua engine (`-DPINGLYMOTION_LUA=ON` in `scriptlab-web.yml`), so a script whose name ends in `.luau` or `.slua` is checked and run as SLua, with the same answers as `pinglyscript`. The page says so in one line under the introduction (`#slua-note`). The colours, suggestions and AI help stay LSL.
- **A run is a simulation** with a simulated clock, not Second Life; every `run` answer carries that sentence (`simulation`), and the page shows it.

## The page

`docs/scriptlab/index.html` with `scriptlab.js` (the buttons) and `scriptlab.css` (only tokens from `site.css` and the `syntax` colours of `design_tokens.json`), one folder below the homepage so it shares `site.css`, `site.js` and the theme switch.

- **Editor:** CodeMirror 6 in `docs/scriptlab/editor.js`, bundled from `tools/web/scriptlab/editor/editor-src.js` (`npm install && npm run build` in that folder; never edited by hand). The LSL colours take their word lists from the program (`names`), the suggestions come from `suggest`, help on hover from `help`, and errors and warnings are marked in the text as you write (a wavy line and a mark by the line number, from `check`).
- **Buttons:** Check, Run (simulated seconds, RLVa or RLV, an optional test file in the same JSON as `pinglyscript run --test`) and Check RLV lines. The findings list jumps to the line when clicked. Ctrl+Enter runs, Ctrl+Shift+Enter checks.
- **Run log:** the whole log (up to 200000 lines, as `pinglyscript run`), with a line that says how many lines and whether the log was cut; simulated L$ balances above the log when the test file gives balances.
- **The script stays in the browser:** kept in this browser's `localStorage` (`pinglymotion-scriptlab`: name, text, seconds, viewer, test file) after every change; Download saves a file, Copy puts it on the clipboard, Open script reads a file from disk (`.lsl`, `.luau`, `.slua` or text, at most 1 MB). The file name is cleaned to letters, digits, space, `-`, `_` and `.`, ending in `.lsl`, `.luau` or `.slua`.
- **Simulation note:** the page says above the editor and after every run that a run is a simulation, not Second Life.

## AI help

Work package: [WP-22](packages/WP-22-script-lab-ai-help.md). A closed section **AI help (optional)** under the run log, in `docs/scriptlab/aihelp.js` (the logic, no page code) and `scriptlab.js` (the buttons).

- **Tasks:** explain the errors, fix the script, explain what the script does, write a script from a description. The question for the AI is one text (`buildPrompt`): short rules (plain words, LSL only, no secrets, a pass is a simulation), the script in a code fence longer than any backticks inside it, and Script Lab's findings.
- **With your own AI chat:** *Copy question for your AI* puts that question on the clipboard; the visitor pastes the AI's answer back and presses *Check the pasted answer*. The page sends nothing.
- **With your own Anthropic key:** *Ask* is off until the visitor ticks that they agree and pastes a key. The request goes from the browser straight to `https://api.anthropic.com/v1/messages` (API version `2026-10-21`, the header `anthropic-dangerous-direct-browser-access`, no cookies, no referrer). Models: Claude Opus 5.5 (default), Sonnet 5.5, Haiku 5.5; Opus and Sonnet ask with Anthropic's refusal fallback (`fallbacks: "default"`). A script over 64 KB is not sent.
- **Every script is checked:** the script in the answer (the first ```` ```lsl ```` block, `extractCode`) is checked by Script Lab; with errors the AI gets the findings back (`askAndCheck`), at most three tries in all. Only a script without errors is offered with *Use this script*, which puts it in the editor as one step that Ctrl+Z takes back. Answers are always shown as plain text, with the note "Made by an AI. Checked in Script Lab, a simulation: test it in Second Life too."
- **The key:** kept in `sessionStorage` (`pinglymotion-scriptlab-ai`, gone when the tab closes), or in `localStorage` with *Remember the key on this device*; never in `pinglymotion-scriptlab` with the script. *Forget the key* removes it from both.
- **Content-Security-Policy** (a meta tag in `index.html`): `script-src 'self'` plus the theme script's hash, `'wasm-unsafe-eval'` and `'unsafe-eval'` (the Qt for WebAssembly program builds its JavaScript glue with `new Function` when it starts; without it the page does not load; the page's own code never evaluates text); `connect-src 'self' https://api.anthropic.com`; no objects, workers, forms or `<base>`. So the page can reach no other address, and an injected inline script does not run. When the theme script changes, its hash in the policy must change too (`tests/test_site_scriptlab_aihelp.py` says so).
- **Errors:** plain sentences for a refused key, a model the key may not use, no credit, too many questions, a busy service, a refusal and no connection; the key and any HTML are taken out of an error text.

## Build and test

- **Workflow:** **Script Lab web** (`.github/workflows/scriptlab-web.yml`), on pull requests that change the Script Lab code, `src/scriptweb/`, `src/cli/pinglyscript.*`, the page or `tools/web/scriptlab/`, and by hand. Never a required check. It installs the same Qt for WebAssembly and Emscripten as the web trial build (`docs/DEV.md`, "The web trial build"), configures with `-DPINGLYMOTION_WEB=ON` and builds only the target `pinglyscript_web`. The artifact `scriptlab-web` holds the three files, the test summary and the build log.
- **Browser test:** `tools/web/scriptlab/bridge_test.mjs` serves the build and `docs/scriptlab/` (`tools/web/scriptlab/serve.mjs`), loads the program in headless Chromium through `bridge.js`, and asks the same questions as the desktop test: version, check (good and bad script, with the line of the error), run (what the script said, a run-time error as a finding, a test file), RLV check, suggestions with help, names, example scripts and a wrong request. It prints the load time and the file sizes.
- **Page test:** `tools/web/scriptlab/page_test.mjs` serves the page with the built program next to it and clicks through it in headless Chromium: Check, a finding that jumps to its line and its mark in the text, Run with the whole log of a 3000-line run, simulated L$, a broken and a working test file, Check RLV lines, Ctrl+Enter, suggestions, examples, keeping the script after a reload, Download, Open, the cleaned name, Copy, New, help on hover, both themes and a phone-wide window. It saves screenshots of both themes and the phone width in the artifact.
- **AI help tests:** `tools/web/scriptlab/aihelp_test.mjs` (Node, no browser: the question, finding the script, the request and its headers against a fake `fetch`, error texts without the key, the retry loop); `tools/web/scriptlab/aihelp_page_test.mjs` (headless Chromium, in `scriptlab-web.yml`; every request to `api.anthropic.com` is answered by a fake that records it: nothing is sent without the yes and the key, the copied question, a pasted answer, the retry loop, Use and Ctrl+Z, where the key is kept and forgotten, errors and refusals, HTML shown as text, the policy blocking another address and an inline script, both themes and a phone-wide window); `tests/test_site_scriptlab_aihelp.py` (the policy and its hash, one address in the AI code, the key not kept with the script, the privacy page in six languages; runs the Node test when Node is there).
- **Desktop test:** `tests/scriptweb` (`ctest -R scriptweb`) checks the same entry built for the desktop (the library `pinglyscript_webapi`), without a browser.
- **Link settings:** the program is a plain `ADD_EXECUTABLE`, not `QT_ADD_EXECUTABLE`, because the page is our own. Its Emscripten settings (`-sMODULARIZE=1 -sEXPORT_NAME=createPinglyScript`, the exported functions) are given after the libraries on the link line, because Emscripten keeps the last value of a setting and Qt's own libraries bring settings for Qt's loader.

## Licence

Qt for WebAssembly is linked statically; PinglyMotion is GPL 2 or later and Qt is also GPL 3, so the web program is shipped under the GPL 3 with its source (as the web trial build, `docs/DEV.md`).
