ID: WP-05
Title: WebAssembly 3D View and SLua Direction
Status: waiting
Owner-approved: yes
Priority: 5
Reason: Waiting: no open pull request after pull request 734 (the program on the website at app/, opened from the front page's "Try it in your browser"; the project owner read the texts and said «ok» on 5 Dec 2026 08:01 Oslo). Merged before: the web 3D trial (pull request 688), the whole main window in the browser (pull request 692) and every file in and out of the browser (part 3, pull request 722). What is left needs the owner: the Script Lab on web scope; SLua level 2 runs in WP-20.

## Tasks

- [x] Web 3D test 1: render one avatar and one animation in a standalone `QOpenGLWindow` behind `PINGLYMOTION_WEB` (the web 3D trial, `docs/DEV.md`)
- [x] Web 3D test 2 (A-2): the whole window is drawn in the browser (done, pull request 692); open and save seen working in headless Chromium in part 3 (pull request 722)
- [x] Web files (part 3): every file the program opens or saves works through the browser's upload and download: open, save, import (.anim, BVH, glTF), export for Second Life (.anim), props, mesh props, the dance layer and a second figure
- [x] Desktop-only parts in the web build (part 3): the Aurora link, Script Lab Live folders, AI folders and opening folders say in a plain message that they need the desktop program
- [x] Browser test (part 3): the web test opens a file, saves it and exports it for Second Life in headless Chromium and checks the downloaded bytes
- [x] Publish the program on the website: the front page's "Try it in your browser" opens it at app/ (pull request 734; the project owner read the texts and said «ok» on 5 Dec 2026 08:01 Oslo)
- [ ] Decide scope for Script Lab on web and SLua level-2 / runtime integration (SLua not approved)
