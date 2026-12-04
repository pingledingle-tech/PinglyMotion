ID: WP-05
Title: WebAssembly 3D View and SLua Direction
Status: waiting
Owner-approved: yes
Priority: 5
Reason: Waiting: no open pull request. The web 3D trial (pull request 688) and the whole main window drawn in the browser (pull request 692) are merged; what is left needs a person in a real browser (clicking, playing, open and save) and the owner's choice about publishing. The web part only: the project owner said on 4 Dec 2026 00:17 Oslo «ikke gjør noe med lua. Men kjør web in natt. Sjekk hva annet som er mulig med web» and 00:18 «hold på med web så lenge du mener det fungerer». Approved: the web 3D trial (A-1) and, if it holds, the whole window in the browser with open and save (A-2), in separate pull requests. SLua stays not approved.

## Tasks

- [x] Web 3D test 1: render one avatar and one animation in a standalone `QOpenGLWindow` behind `PINGLYMOTION_WEB` (the web 3D trial, `docs/DEV.md`)
- [ ] Web 3D test 2 (A-2): the whole window is drawn in the browser (done, pull request 692); open and save working is not yet seen in a browser (optional test in `docs/testing/next-beta.md`)
- [ ] Decide scope for Script Lab on web and SLua level-2 / runtime integration (SLua not approved)
