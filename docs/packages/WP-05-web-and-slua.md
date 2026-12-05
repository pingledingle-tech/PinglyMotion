ID: WP-05
Title: WebAssembly 3D View and SLua Direction
Status: waiting
Owner-approved: yes
Priority: 5
Reason: Waiting: no open pull request. The web 3D trial (pull request 688), the whole main window in the browser (pull request 692) and every file in and out of the browser (part 3, pull request 722, approved by the project owner on 5 Dec 2026 01:28 Oslo, «Ta 1, 2 3, 4, 6 8») are merged: in headless Chromium the program opens a file, saves it, exports it for Second Life and imports that .anim again. What is left needs the owner: publishing the page on the website (the owner reads it first) and the SLua choice (the owner said on 4 Dec 2026 00:17 Oslo «ikke gjør noe med lua»; not approved).

## Tasks

- [x] Web 3D test 1: render one avatar and one animation in a standalone `QOpenGLWindow` behind `PINGLYMOTION_WEB` (the web 3D trial, `docs/DEV.md`)
- [x] Web 3D test 2 (A-2): the whole window is drawn in the browser (done, pull request 692); open and save seen working in headless Chromium in part 3 (pull request 722)
- [x] Web files (part 3): every file the program opens or saves works through the browser's upload and download: open, save, import (.anim, BVH, glTF), export for Second Life (.anim), props, mesh props, the dance layer and a second figure
- [x] Desktop-only parts in the web build (part 3): the Aurora link, Script Lab Live folders, AI folders and opening folders say in a plain message that they need the desktop program
- [x] Browser test (part 3): the web test opens a file, saves it and exports it for Second Life in headless Chromium and checks the downloaded bytes
- [ ] Decide scope for Script Lab on web and SLua level-2 / runtime integration (SLua not approved)
