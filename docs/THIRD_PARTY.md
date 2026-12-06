# Third-party parts: how they stay up to date

The project owner asked on 6 December 2026 for third-party parts to be kept up to date at every level. This page is the routine. It covers the parts the program and its builds take from other projects. The licences and credits are in `THIRD_PARTY_NOTICES.md` and `CREDITS.md`.

## Automatic, every week

- **GitHub Actions** (every `uses:` line in `.github/workflows/`): pinned by commit SHA; Dependabot proposes one grouped update a week (`.github/dependabot.yml`).
- **Pinned Python files**: `tools/ci/aqt-requirements.txt` (every part aqtinstall needs, for installing Qt), `tools/ci/aqt-web-requirements.txt` (aqtinstall from PyPI, for the web builds) and `tools/blender/ci-requirements.txt` (uv, for the Blender test). Every line has its SHA-256, and pip installs with `--require-hashes --no-deps`, so nothing unchecked comes in. Dependabot proposes updates with new hashes. The desktop builds take aqtinstall itself from one pinned commit (`aqtsource` in `build.yml`, `release.yml` and `latest.yml`), because no PyPI release reads the Qt 6.12 download layout yet; pip builds that commit with its own build tools, which are not hashed. Switch back to the PyPI file when a release supports Qt 6.12. Before that, a pinned `actions/setup-python` gives every desktop job the same Python 3.12 (the Qt action's own Python set-up is off, so it cannot fetch anything unchecked).
- **Known security holes**: Dependabot alerts and security updates are on for the repository, and they cover both kinds above.

## Checked every night, updated by a job

`tools/third_party_check.py` reads the parts that are pinned in workflow or CMake text, which Dependabot cannot read, and asks each part's own source for its newest stable version. The **Weekly report** workflow runs it every night and adds the table to its summary. A part that is behind, or a pin that has two different values in the repository, gets a warning line on the run page. It never fails the run.

| Part | Pinned in | Checked against |
|---|---|---|
| Qt (with its MinGW tool on Windows) | `.github/workflows/release.yml`, the same value in `latest.yml`, `web.yml`, `scriptlab-web.yml` and `build.yml` | tags of qt/qtbase |
| ccache for the Windows build | `.github/workflows/build.yml` and `latest.yml` (version and SHA-256) | releases of ccache/ccache |
| Emscripten for the web builds | `.github/workflows/web.yml` and `scriptlab-web.yml` (version and emsdk commit) | tags of emscripten-core/emsdk |
| SLua engine | `cmake/slua.cmake` (commit and SHA-256) | the default branch of secondlife/slua |
| aqtinstall for the web builds | `tools/ci/aqt-web-requirements.txt` | PyPI |
| aqtinstall commit for the desktop builds | `aqtsource` in `.github/workflows/build.yml`, the same in `release.yml` and `latest.yml` | the default branch of miurahr/aqtinstall (and PyPI, to switch back) |
| Blender module bpy (test only) | `.github/workflows/blender.yml` | PyPI |

## When something is behind

1. The job chat queues a small job for it (a technical job: it merges when the required checks are green).
2. The job changes the pin in every file the table names, with its new SHA-256 where there is one, and says in the pull request what changed upstream (a security fix is said first).
3. For a new Qt or a new SLua commit, the job runs the whole build and test set, and the fuzz workflow for SLua.
4. To make the two aqt files again by hand: write each part's version with every SHA-256 PyPI lists for it (`https://pypi.org/pypi/<name>/<version>/json`), keep `; python_version < "3.14"` on `backports-zstd` (the web runners use Python 3.14), and pick versions that still support Python 3.12 (the desktop builds, also on Ubuntu 22.04, set up Python 3.12 with `actions/setup-python`; PyPI shows `requires_python` for each version), and check with `pip install --require-hashes --no-deps -r tools/ci/aqt-requirements.txt -r tools/ci/aqt-web-requirements.txt` and `pip check` in a fresh virtual environment. Change `py7zrversion` in the desktop workflows to the same py7zr version (`tests/test_third_party.py` checks this). The dependency review check fails a pull request that pins a part with a known hole, so pick a fixed version.

`tests/test_third_party.py` checks that every pin is found, that a pin has one value everywhere, that every part aqtinstall needs comes only from the hashed files (in every workflow that installs Qt; a new one must be added to its list), and that the nightly report runs the check.
