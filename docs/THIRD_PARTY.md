# Third-party parts: how they stay up to date

The project owner asked on 6 December 2026 for third-party parts to be kept up to date at every level. This page is the routine. It covers the parts the program and its builds take from other projects. The licences and credits are in `THIRD_PARTY_NOTICES.md` and `CREDITS.md`.

## Automatic, every week

- **GitHub Actions** (every `uses:` line in `.github/workflows/`): pinned by commit SHA; Dependabot proposes one grouped update a week (`.github/dependabot.yml`).
- **Pinned Python files**: `tools/ci/aqt-requirements.txt` (aqtinstall and every part it needs, for installing Qt) and `tools/blender/ci-requirements.txt` (uv, for the Blender test). Every line has its SHA-256, and pip installs with `--require-hashes --no-deps`, so nothing unchecked comes in. Dependabot proposes updates with new hashes.
- **Known security holes**: Dependabot alerts and security updates are on for the repository, and they cover both kinds above.

## Checked every night, updated by a job

`tools/third_party_check.py` reads the parts that are pinned in workflow or CMake text, which Dependabot cannot read, and asks each part's own source for its newest stable version. The **Weekly report** workflow runs it every night and adds the table to its summary. A part that is behind, or a pin that has two different values in the repository, gets a warning line on the run page. It never fails the run.

| Part | Pinned in | Checked against |
|---|---|---|
| Qt (with its MinGW tool on Windows) | `.github/workflows/release.yml`, the same value in `latest.yml`, `web.yml`, `scriptlab-web.yml` and `build.yml` | tags of qt/qtbase |
| ccache for the Windows build | `.github/workflows/build.yml` and `latest.yml` (version and SHA-256) | releases of ccache/ccache |
| Emscripten for the web builds | `.github/workflows/web.yml` and `scriptlab-web.yml` (version and emsdk commit) | tags of emscripten-core/emsdk |
| SLua engine | `cmake/slua.cmake` (commit and SHA-256) | the default branch of secondlife/slua |
| aqtinstall | `tools/ci/aqt-requirements.txt` | PyPI |
| Blender module bpy (test only) | `.github/workflows/blender.yml` | PyPI |

## When something is behind

1. The job chat queues a small job for it (a technical job: it merges when the required checks are green).
2. The job changes the pin in every file the table names, with its new SHA-256 where there is one, and says in the pull request what changed upstream (a security fix is said first).
3. For a new Qt or a new SLua commit, the job runs the whole build and test set, and the fuzz workflow for SLua.
4. To make `tools/ci/aqt-requirements.txt` again by hand: download aqtinstall and py7zr for Linux and Windows (`pip download "aqtinstall==X" "py7zr==Y" --only-binary=:all: --platform manylinux_2_28_x86_64 --platform win_amd64 --python-version 3.12`), then write each part's version with every SHA-256 PyPI lists for it, and check with `pip install --require-hashes --no-deps -r tools/ci/aqt-requirements.txt` in a fresh virtual environment. Change `aqtversion` and `py7zrversion` in the workflows to the same versions (`tests/test_third_party.py` checks this).

`tests/test_third_party.py` checks that every pin is found, that a pin has one value everywhere, that aqtinstall comes only from the hashed file (in every workflow that installs Qt; a new one must be added to its list), and that the nightly report runs the check.
