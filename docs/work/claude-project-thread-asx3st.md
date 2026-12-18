Branch: claude/project-thread-asx3st
Status: active
Pull request: pending
Files:
- tools/work.py
- tests/test_work.py
- docs/DEV.md
- docs/PRODUCT.md
- docs/ROADMAP.md
- docs/RLV_TOOLS_REPO.md
- docs/SCRIPT_LAB_PLAN.md
- docs/archive/README.md
- docs/archive/RELEASE_NOTES_0.4.0.md
- docs/images/mockup-joint-drag/**
- docs/images/mockup-library-two-figures/**
- docs/images/mockup-ux-revision/**
- rlv-tools-template/README.md

## What

Audit 18 Dec, documentation: make the documents match the code, shorter and without duplicates, and
remove outdated files. The links in docs/STATUS.md that came from a package's Reason line pointed at
files that do not exist (work.py now rewrites them, with a test). Outdated statements fixed in DEV.md,
ROADMAP.md, RLV_TOOLS_REPO.md and SCRIPT_LAB_PLAN.md; the old 18 November build plan in PRODUCT.md
(about 45 lines that repeated UX_DECISIONS.md, ROADMAP.md and the manual) replaced by pointers; a
paragraph that stood twice in the RLV tools template removed; 64 old mockup screenshots that no page
uses (3.5 MB) and the predecessor's draft release notes deleted. No security, privacy or GDPR text is
changed.
