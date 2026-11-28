ID: WP-03
Title: Audit Follow-ups, Release Polish, and Code Cleanup
Status: waiting
Owner-approved: no
Priority: 3
Reason: Security audit R0-R8 completed with no critical/high findings; remaining items wait for owner approval.

## Tasks

- [ ] Bundle third-party licence notices in Windows zip and AppImage, unify GPL-2.0-or-later statement, add unsigned-binary notice on download page, and fix minor README/NEWS wording (audit J03-J08)
- [ ] Update privacy page with GitHub-based contact/controller wording (decided 25 Nov: GitHub contact is sufficient)
- [ ] Implement signed automatic client update (`ed25519` + SHA-256 verification before file swap)
- [ ] Standardize error-reporting convention across new and old code (issue #207)
- [ ] Remove temporary QAvimator scene-refactor scaffolding (issue #200)
- [ ] Deeper nightly fuzzing (persistent corpus, per-input timeouts, near-limit files, `.anim` conversion)
- [ ] Tighten AI assistant folder reading and add AI-window external-data notice (with owner-approved wording)
- [ ] Improve the build filter so jobs build and test only what a change touches (was in no package; see Background, a filter already exists in `tools/ci/changes.py`)

## Background

### Build filter

The builds (`linux`, `windows`, `asan-ubsan`) should be skipped for pure website and document changes but run when tools or tests that can be affected change. The tests that read the mockup (`guidance`, `scriptlabdesign` and the other C++ tests that read `docs/mockup/index.html`) must always run when the mockup changes.

Why: on 25 Nov a mockup job (pull request 507) was merged with the builds skipped because only `docs/mockup/index.html` had changed; two C++ tests read the mockup and failed, so main was red from 11:28Z to 12:49Z (fixed in pull request 509). Also the project owner finds it silly that a website change (the mare front page, pull request 508) must wait 15–25 minutes for the full build because it touches Python site tools (`tools/ci/auto_merge.py`, `tools/site/build_status.py`) and the Pages setup, which the filter counts as code.

How (a proposal, not assessed): look at the filter in the `changes` job in `.github/workflows/` and `tools/ci/changes.py` (see "What runs where" in `docs/DEV.md`) to see which paths trigger the builds. Own rule: changes in `docs/mockup/**` run the C++ tests that read the mockup; pure page files (`docs/index.html`, `home.html`, `download.html`, `site.*`) and `tests/test_site_*.py` run only the Python tests and the site job. A change in `.github/workflows/` is a job of its own, gets no `auto-merge` label and is merged by hand. Do not change required checks without the project owner's word (`CLAUDE.md` "Never"). Test: a small test that shows which files trigger which jobs (`tests/test_ci_changes.py`). Open: the project owner must say yes before anything touches the build setup. Some of this may already be done (`ci-narrow-path-filter`): read `tools/ci/changes.py` before starting.

