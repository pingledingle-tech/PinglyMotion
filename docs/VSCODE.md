# Check and run Second Life scripts in VS Code with the Pingly LSL/RLV Script Checker

You write LSL in VS Code (for example with Linden Lab's extension `lindenlab.sl-vscode-plugin`). With the tasks below, one key press runs the [Pingly LSL/RLV Script Checker](SCRIPT_CLI.md) (command `pinglyscript`) on the open file, and every error and warning shows up in VS Code's Problems panel and as a squiggle on the right line.

The extension is only the editor link. pinglyscript does the checking. The sandbox is a simulation, not Second Life: test the final script in Second Life too.

## 1. Get the Pingly LSL/RLV Script Checker (`pinglyscript`)

No release has it yet (beta.3 is older than the tool; the next release will hold `pinglyscript.exe` in the zip and `pinglyscript-v<version>-linux-x86_64.tar.gz` for Linux). Until then take the test build of `main`, no GitHub login needed:

- Windows: <https://github.com/pingledingle-tech/PinglyMotion/releases/download/latest/PinglyMotion-latest-windows.zip> (`pinglyscript.exe` is in it, next to `PinglyMotion.exe`).
- Linux (x86_64, glibc 2.35 or newer, so Ubuntu 22.04 and later): <https://github.com/pingledingle-tech/PinglyMotion/releases/download/latest/pinglyscript-latest-linux.tar.gz>. Unpack it with `tar -xzf pinglyscript-latest-linux.tar.gz`; you get the folder `pinglyscript-linux`, start it with `./pinglyscript`. Or, in a clone of this repository, `bash tools/get_pinglyscript.sh` downloads, checks and unpacks it in one step (this also works in a Claude session: it tries GitHub's API and the link above, so one of them answering 403 is fine).

These test builds are not signed and not a release. The SHA-256 of each file is in `latest-windows.txt` and `latest-cli.txt` next to it. The newest build of a pull request is also under **Artifacts** of its **Build** run (signed in to GitHub): `PinglyMotion-windows` and `pinglyscript-linux`.

Check which build you have: `pinglyscript --version` prints the full version, the commit and the build date ([SCRIPT_CLI.md](SCRIPT_CLI.md), "Which version is this?").

**Windows:** `pinglyscript.exe` needs four files in the same folder, or Windows stops it with a message such as "Qt6Core.dll was not found": `Qt6Core.dll`, `libgcc_s_seh-1.dll`, `libstdc++-6.dll` and `libwinpthread-1.dll`. All four are in the zip. The easiest way is to unpack the whole zip to a folder, for example `C:\PinglyMotion`, and use that folder.

## 2. Let VS Code find it

Put the folder that holds `pinglyscript.exe` on the PATH, then close and reopen VS Code.

- Windows: Start menu > "Edit environment variables for your account" > `Path` > New > the folder, for example `C:\PinglyMotion`.
- Linux: add the `pinglyscript-linux` folder to `PATH` in your shell profile.

Check it in VS Code's terminal: `pinglyscript --version` prints the version, `pinglyscript help` the help.

## 3. Add the tasks

Choose one:

- **For all your scripts, in every folder:** press `Ctrl+Shift+P`, run **Tasks: Open User Tasks**, and paste the content of [`docs/vscode/tasks.json`](vscode/tasks.json).
- **For one folder only:** copy `docs/vscode/tasks.json` to `.vscode/tasks.json` in that folder.

## 4. Use it

Open a `.lsl` file and press `Ctrl+Shift+B`: **Script Checker: check this file** runs. Errors (compile errors, as Second Life gives them) and warnings (lint) are listed in the Problems panel (`Ctrl+Shift+M`); click one to jump to the line.

`Ctrl+Shift+P` > **Tasks: Run Task** gives the others:

| Task | What it does |
|---|---|
| check this file | Compiles as Second Life does and adds lint warnings. Nothing runs. |
| check this file (strict) | The same, but warnings fail too. |
| check RLV lines in this file | Checks the `@` commands the script sends. |
| run this file with its test | Runs the script in the sandbox with the test file `NAME.pinglytest.json` next to it (`hud.lsl` and `hud.pinglytest.json`). Shows the log and which expectations were met. |
| run this file without a test file | Runs it for 10 simulated seconds with no inputs. |

A failed expectation of a test file is shown in the terminal, not as a squiggle, because it has no line in the script. The test file format is in [SCRIPT_CLI.md](SCRIPT_CLI.md), "Test files for `run`".

SLua (`.luau`) is not checked or run by pinglyscript.

## What is tested

- Tested on Linux: `tests/test_vscode_tasks.py` (ctest `vscode_tasks`) checks that `tasks.json` is valid, that every task runs `pinglyscript`, and that the problem matcher reads the real output lines of `pinglyscript check`, with Linux and Windows style paths.
- **Not tested on Windows or in a real VS Code.** The tasks were not run in VS Code, and the Windows `PATH` steps and the `.exe` were not tried by this change. If a task does not start on Windows, the first thing to look at is the PATH and the four files next to the `.exe`.
