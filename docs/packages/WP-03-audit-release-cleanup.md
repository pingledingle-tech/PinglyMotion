ID: WP-03
Title: Audit Follow-ups, Release Polish, and Code Cleanup
Status: running
Owner-approved: yes
Priority: 3
Reason: The project owner approved the start on 28 Nov 2026 16:46 Oslo: «Du kan kjøre wp 2 og wp 3». Signed update and AI folder reading still wait for a separate owner word; the build filter was started on «start byggefilte» (28 Nov 2026).

## Tasks

- [x] Bundle third-party licence notices in Windows zip and AppImage, unify GPL-2.0-or-later statement, add unsigned-binary notice on download page, and fix minor README/NEWS wording (audit J03-J08). Already done on main before this job: `THIRD_PARTY_NOTICES.md` and `licenses/` ship in every package (`tools/ci/package_notices.sh`, checked by `tests/test_site_licence_notices.py`), README and site say GPL version 2 or later, the download page and README say the build is not code-signed; there is no NEWS file.
- [x] Update privacy page with GitHub-based contact/controller wording (decided 25 Nov: GitHub contact is sufficient). Already done on main: `docs/privacy.html` (all five languages) names the GitHub account as responsible and gives a private GitHub message as contact.
- [ ] Implement signed automatic client update (`ed25519` + SHA-256 verification before file swap). Approved on 28 Nov 2026 17:12 Oslo («1 ja»). Four parts: (1) the check (signature, checksum, no downgrade) with tests, done in this part; (2) the update check finds pre-releases; (3) download and install after asking the user; (4) signing in the release workflow, merged by the project owner, who also makes the key ([RELEASE_SIGNING.md](../RELEASE_SIGNING.md))
- [ ] Standardize error-reporting convention across new and old code (issue #207). Parts 1 and 2 merged: `JointInfo::load`, the Script Lab example and folder functions, `Animation::saveBVH`, the BVH writers and `ControlServer::start`/`writeConnectionFile` return result structs. Left: the `QString& error` virtuals and helpers in `controlapi.h` (the control command interface, many implementations and tests)
- [x] Remove temporary QAvimator scene-refactor scaffolding (issue #200). Steps 1 to 3 were merged earlier (pull requests 259 and 279 and the first step); the last two leftovers (the "Temporary fix" FIXME in `setLoopInPoint` and the "Temporary pointer" TODO in `pinglymotionwindow.h`) are now plain comments that say what the code does. The other FIXMEs in `animationview.cpp` are about multi-avatar behaviour, not scaffolding, and stay
- [x] Deeper nightly fuzzing (persistent corpus, per-input timeouts, near-limit files, `.anim` conversion). Done: the corpus is minimized and kept in the Actions cache between runs, every input has a 30 second and 2 GB limit, `fuzz_anim` now also checks the conversion onto the skeleton; near-limit start files were already in the corpora
- [ ] Tighten AI assistant folder reading and add AI-window external-data notice (with owner-approved wording). Notice part done (owner approved AI-01 to AI-08 on 28 Nov 2026 17:13 Oslo; window, README and tests). Folder reading is not tightened: the audit notes name no limit for `lab_watch`, so it needs its own decision; this item stays open for that
- [x] Improve the build filter so jobs build and test only what a change touches (was in no package; see Background, a filter already exists in `tools/ci/changes.py`). Started on the project owner's word on 28 Nov 2026 17:50 Oslo: «start byggefilte». Text-only and website-only changes already skipped the builds; now a mockup change runs the builds (the C++ tests read it) and the website job, `docs/CONTROL.md` (read by a C++ test) runs the builds, and the Pages workflow and the auto-merge script run only the website job and CodeQL. `tests/test_ci_changes.py` now also scans the C++ tests for the `docs/` files they read. Required checks unchanged

## Background

### Build filter

The builds (`linux`, `windows`, `asan-ubsan`) should be skipped for pure website and document changes but run when tools or tests that can be affected change. The tests that read the mockup (`guidance`, `scriptlabdesign` and the other C++ tests that read `docs/mockup/index.html`) must always run when the mockup changes.

Why: on 25 Nov a mockup job (pull request 507) was merged with the builds skipped because only `docs/mockup/index.html` had changed; two C++ tests read the mockup and failed, so main was red from 11:28Z to 12:49Z (fixed in pull request 509). Also the project owner finds it silly that a website change (the mare front page, pull request 508) must wait 15–25 minutes for the full build because it touches Python site tools (`tools/ci/auto_merge.py`, `tools/site/build_status.py`) and the Pages setup, which the filter counts as code.

How (a proposal, not assessed): look at the filter in the `changes` job in `.github/workflows/` and `tools/ci/changes.py` (see "What runs where" in `docs/DEV.md`) to see which paths trigger the builds. Own rule: changes in `docs/mockup/**` run the C++ tests that read the mockup; pure page files (`docs/index.html`, `home.html`, `download.html`, `site.*`) and `tests/test_site_*.py` run only the Python tests and the site job. A change in `.github/workflows/` is a job of its own, gets no `auto-merge` label and is merged by hand. Do not change required checks without the project owner's word (`CLAUDE.md` "Never"). Test: a small test that shows which files trigger which jobs (`tests/test_ci_changes.py`). Open: the project owner must say yes before anything touches the build setup. Some of this may already be done (`ci-narrow-path-filter`): read `tools/ci/changes.py` before starting.

