Branch: feat/update-verify
Status: active
Pull request: #555
Files:
- src/updateverify.*
- src/CMakeLists.txt
- thirdparty/monocypher/**
- tests/updateverify/**
- CMakeLists.txt
- fuzz/CMakeLists.txt
- fuzz/fuzz_updatemanifest.cpp
- fuzz/updatemanifest.dict
- fuzz/corpus/updatemanifest/**
- THIRD_PARTY_NOTICES.md
- CREDITS.md
- licenses/**
- tests/test_site_licence_notices.py
- docs/SECURITY_PRIVACY.md
- docs/RELEASE_SIGNING.md
- docs/packages/WP-03-audit-release-cleanup.md
- docs/STATUS.md
- translations/pinglymotion_en.ts
- fuzz/README.md

## What

WP-03, signed automatic update, part 1 of 4: the verification code (ed25519 signature over the release manifest, SHA-256 and size of the downloaded file, no downgrade) with tests that make their own test keys. Nothing is downloaded or installed yet.
