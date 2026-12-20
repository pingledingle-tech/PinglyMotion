# AI agent kit for pinglyscript

Lets an AI agent on your own computer install the Pingly LSL/RLV Script Checker (`pinglyscript`), find out what it can do, write and run tests for Second Life scripts, and read the results, without the PinglyMotion window and without a person nearby (WP-08 item 32). Everything runs on the CPU, offline; nothing is sent anywhere.

| File | What it is |
|---|---|
| `pinglyscript_mcp.py` | An MCP server over stdio around the `pinglyscript` command line tool. Python 3.8 or newer, standard library only |
| `get_pinglyscript.ps1` | Installer for Windows: downloads the PinglyMotion Windows zip, checks its SHA-256 (a release with `-Release` or `-Tag` also against its signed update manifest; the test build is not signed) and installs `pinglyscript.exe` with the four files it needs; `-Kit` adds this kit |
| `schemas/pinglytest.schema.json`, `schemas/pinglycrawl.schema.json` | JSON Schemas of the test file (`<name>.pinglytest.json`) and the crawl file (`<name>.pinglycrawl.json`), made by `make_schemas.py` |
| `codes.json` | A plain explanation of every finding code and lint id (`pinglyscript_explain`) |
| `AI_START_SL.md` | One page to read first: where the Second Life answers are, how sure each is, and the mistakes AIs make most often (LSL, SLua, RLV, animation) |
| `AI_TEST_STANDARD.md` | The rules every AI agent follows with `pinglyscript` |
| `make_schemas.py` | Writes the schemas from `tools/mcp/commands.json` (`--check` only compares) |

The older helper `tools/mcp/pinglymotion_mcp.js` talks to the PinglyMotion window (poses, the 3D view, Script Lab); this kit needs no window.

## Install

**Windows** (PowerShell; nothing runs as administrator):

```
powershell -ExecutionPolicy Bypass -File get_pinglyscript.ps1 -AddToPath -Kit -ShowMcpConfig
```

It installs into `%LOCALAPPDATA%\PinglyMotion\pinglyscript` (`-Dir` for another folder), the kit into its `agent` folder, and prints the settings below with the right paths. `-Release` or `-Tag v0.4.0` takes a real release instead of the newest test build; `-FromZip <zip> -Sha256 <hash>` installs from a zip you already have. The kit files come from the same commit as the zip; builds made before the kit existed have none.

**Linux** (also a cloud AI session), in a clone of the repository:

```
bash tools/get_pinglyscript.sh --dir /tmp/pinglyscript-linux
python3 tools/agent/pinglyscript_mcp.py --pinglyscript /tmp/pinglyscript-linux/pinglyscript --self-test
```

## Connect an agent

The server takes the folders the agent may use with `--root` (repeatable; default the folder it starts in). Every path in a call must be inside one of them, links followed. `--read-only` stops all writing; `--timeout <seconds>` limits one call (default 600).

Claude Desktop, `%APPDATA%\Claude\claude_desktop_config.json` (Windows) or `~/Library/Application Support/Claude/claude_desktop_config.json`:

```json
{
  "mcpServers": {
    "pinglyscript": {
      "command": "python",
      "args": ["C:\\path\\to\\pinglyscript\\agent\\pinglyscript_mcp.py", "--root", "C:\\path\\to\\scripts"]
    }
  }
}
```

Claude Code, in the project folder: `claude mcp add pinglyscript -- python /path/to/pinglyscript_mcp.py --root .`

Codex, `~/.codex/config.toml`:

```toml
[mcp_servers.pinglyscript]
command = "python"
args = ["/path/to/pinglyscript_mcp.py", "--root", "/path/to/scripts"]
```

Any other MCP client starts the same command and talks JSON-RPC over its standard input and output.

## Tools

| Tool | What it does |
|---|---|
| `pinglyscript_version` | The full version (name it in every answer), the server's folders |
| `pinglyscript_capabilities` | Commands, codes, lint ids, expect keys, levels, SLua support of this build |
| `pinglyscript_explain` | One code or lint id in plain words, with how to fix it |
| `pinglyscript_check` | Compile and lint scripts (`check --json`) |
| `pinglyscript_rlv` | Check RLV lines (`rlv --json`) |
| `pinglyscript_run` | Run a script or a test file in the sandbox (`run --json`; the log is cut to `max_log` entries, default 400) |
| `pinglyscript_crawl` | Press every menu button, with coverage (`crawl --json`) |
| `pinglyscript_scenario` | Run `.rlvtest` scenarios |
| `pinglyscript_compare` | Two versions side by side |
| `pinglyscript_suite` | Test a whole folder; results in `<folder>/.pinglytest/` |
| `pinglyscript_cover` | Lines, branches, handlers, states the tests never reach (`cover --json`; builds with WP-08 task 31) |
| `pinglyscript_mutate` | Small changes to the script that no test noticed (`mutate --json`) |
| `pinglyscript_states` | The state graph, unreachable states (`states --json`) |
| `pinglyscript_last_results` | The newest stored suite result, without running anything |
| `pinglyscript_validate_test` | Check a test or crawl file against the schema |
| `pinglyscript_new_test` | A starter test for a script; `save` creates `<name>.pinglytest.json`, never over an existing file |

Resources: `pinglyscript://standard`, `pinglyscript://schema/pinglytest`, `pinglyscript://schema/pinglycrawl`, `pinglyscript://codes`.

Every result starts with one line (`run: PASS (exit 0)`), then a JSON object with `summary` (exit code, meaning, the simulation note) and `answer` (the tool's whole `--json` answer). A wrong call (a path outside the folders, a missing file, a bad value) comes back as a tool error the agent can read and fix.

## Safety

- `pinglyscript` is started with a fixed argument list, never through a shell, with a time limit; its output is capped at 2 MB.
- Only paths inside `--root` are accepted. The tool itself reads only the files named and, for a test file, scripts in its own folder or the one above.
- The server writes only two things: `suite`'s results in `.pinglytest/` (which has its own `.gitignore`) and a new starter test with `pinglyscript_new_test` `save`. `--read-only` turns both off.
- Nothing goes on the network; the sandbox never does either.

A pass is a result in the sandbox, not in Second Life. Test the final script in Second Life too.
