# Script Lab on the web

Work package: [WP-15](packages/WP-15-script-lab-web.md). A web page where anyone can write, check and try an LSL script in the browser, without installing anything. It runs the same Script Lab code as PinglyMotion and `pinglyscript`, so a script gets the same answers in all three. Everything runs in the visitor's own browser: the script is never sent anywhere.

Status: part 1 (the bridge from the Script Lab code to the browser) is built. The page itself comes next.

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

## Build and test

- **Workflow:** **Script Lab web** (`.github/workflows/scriptlab-web.yml`), on pull requests that change the Script Lab code, `src/scriptweb/`, `src/cli/pinglyscript.*`, the page or `tools/web/scriptlab/`, and by hand. Never a required check. It installs the same Qt for WebAssembly and Emscripten as the web trial build (`docs/DEV.md`, "The web trial build"), configures with `-DPINGLYMOTION_WEB=ON` and builds only the target `pinglyscript_web`. The artifact `scriptlab-web` holds the three files, the test summary and the build log.
- **Browser test:** `tools/web/scriptlab/bridge_test.mjs` serves the build and `docs/scriptlab/` (`tools/web/scriptlab/serve.mjs`), loads the program in headless Chromium through `bridge.js`, and asks the same questions as the desktop test: version, check (good and bad script, with the line of the error), run (what the script said, a run-time error as a finding, a test file), RLV check, suggestions with help, names, example scripts and a wrong request. It prints the load time and the file sizes.
- **Desktop test:** `tests/scriptweb` (`ctest -R scriptweb`) checks the same entry built for the desktop (the library `pinglyscript_webapi`), without a browser.
- **Link settings:** the program is a plain `ADD_EXECUTABLE`, not `QT_ADD_EXECUTABLE`, because the page is our own. Its Emscripten settings (`-sMODULARIZE=1 -sEXPORT_NAME=createPinglyScript`, the exported functions) are given after the libraries on the link line, because Emscripten keeps the last value of a setting and Qt's own libraries bring settings for Qt's loader.

## Licence

Qt for WebAssembly is linked statically; PinglyMotion is GPL 2 or later and Qt is also GPL 3, so the web program is shipped under the GPL 3 with its source (as the web trial build, `docs/DEV.md`).
