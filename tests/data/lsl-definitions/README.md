# Copy of Linden Lab's lsl-definitions

Source: https://github.com/secondlife/lsl-definitions, commit
`eb8354a3984ea31123ea3f69259ed99b9edb3f05` (17 November 2026).
Licence: MIT, Linden Research, Inc. (the file `LICENSE` next to this one).
Files, unchanged: `lsl_definitions.yaml`, `slua_definitions.yaml`,
`generated/secondlife.d.luau`.

Used by `tools/lsl_definition_check.py` and its test (`docs/LSL_DEFINITION_CHECK.md`).
To update the copy: copy the three files from a newer commit and change the
commit line above. Do not edit the files by hand. Then run the generators
(`tools/gen_lsl_delays.py`, `tools/gen_lsl_help.py`, `tools/gen_lsl_extra.py`)
and the tests, in a normal pull request.

Is there a newer commit? `python3 tools/lsl_definitions_watch.py` asks GitHub
and lists new, gone and changed functions, events, constants and forced delays
(`--fetch DIR` saves the newer `lsl_definitions.yaml`). The nightly report
(`.github/workflows/weekly-report.yml`) prints the same lines under "Linden's
LSL definitions". It only reports; it never changes the copy.
