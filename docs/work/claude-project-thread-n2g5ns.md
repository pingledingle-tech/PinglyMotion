Branch: claude/project-thread-n2g5ns
Status: active
Pull request: pending
Files:
- tools/ci/aqt-requirements.txt
- docs/THIRD_PARTY.md

## What

Update soupsieve (used by aqtinstall through beautifulsoup4 for the Qt install) from 2.10 to 4.1.4 to close three Dependabot alerts (two high: ReDoS in selector compilation, polynomial-time descendant combinator; one medium: deep recursion in the CSS parser). soupsieve 3.x/4.x needs Python 3.11.5 or newer; every workflow that installs the file already uses Python 3.12 or newer, so the old "support Python 3.10" note is corrected.
