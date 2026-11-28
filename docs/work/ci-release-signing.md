Branch: ci/release-signing
Status: active
Pull request: pending
Files:
- .github/workflows/release.yml
- .github/workflows/fuzz.yml
- .github/workflows/build.yml
- tools/ci/make_update_manifest.py
- tests/test_update_manifest_tool.py
- fuzz/README.md
- docs/RELEASE_SIGNING.md
- docs/packages/WP-03-audit-release-cleanup.md
- docs/STATUS.md

## What

WP-03, signed automatic update, part 4 of 4: the release workflow writes the update manifest and signs it with the secret UPDATE_SIGNING_KEY in its own job (skipped with a warning while the secret is missing), the builds get their full release version, and fuzz.yml runs the manifest fuzz target. A workflow change: merged by the project owner.
