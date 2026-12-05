Branch: claude/project-thread-8ybu1w
Status: active
Pull request: pending
Files:
- docs/tryweb/
- tools/site/build_tryweb.py
- tools/web/tryweb/
- tools/web/files.mjs
- tests/test_site_tryweb.py
- tests/test_site_front_i18n.py
- .github/workflows/web.yml
- .github/workflows/pages.yml
- tools/ci/changes.py
- tools/ci/auto_merge.py
- docs/site/front.html
- docs/site/*.json
- docs/index*.html
- docs/privacy.html
- docs/packages/WP-05-web-and-slua.md
- docs/packages/WISHES.md
- docs/STATUS.md
- docs/README.md

## What

"Try it in your browser" on the front page opens the real program (the web build, WP-05 part 3) at app/,
on our own page in six languages with a Content-Security-Policy that keeps every request on this website.
The Pages workflow builds and tests it (web.yml as a called workflow) and publishes a short note at app/
when the web build failed. Visitor text stays draft until the project owner has read it.
