Branch: feat/update-public-key
Status: done
Pull request: #608
Files:
- src/updatekey.h
- docs/work/feat-update-public-key.md

## What

WP-03, signed automatic update: the project owner made the Ed25519 key pair and put the private half in the GitHub secret UPDATE_SIGNING_KEY. This puts the public key (64 hex digits, not secret) into src/updatekey.h, so the program can check signed updates. Requested by the project owner on 29 Nov 2026 before beta.3.
