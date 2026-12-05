ID: WP-05
Title: WebAssembly 3D View and SLua Direction
Status: running
Owner-approved: yes
Priority: 5
Reason: Running: the rest of the program in the browser is being built (files in and out of the browser, desktop-only parts, a browser test). The project owner approved it on 5 Dec 2026 01:28 Oslo («Ta 1, 2 3, 4, 6 8», item 1 = the program in the browser, the rest). Earlier: the web 3D trial (pull request 688) and the whole main window in the browser (pull request 692) are merged; on 4 Dec 2026 00:17 Oslo «ikke gjør noe med lua. Men kjør web in natt». SLua stays not approved. Publishing the page on the website is not part of this: the owner reads that first.

## Tasks

- [x] Web 3D test 1: render one avatar and one animation in a standalone `QOpenGLWindow` behind `PINGLYMOTION_WEB` (the web 3D trial, `docs/DEV.md`)
- [ ] Web 3D test 2 (A-2): the whole window is drawn in the browser (done, pull request 692); open and save working is not yet seen in a browser (optional test in `docs/testing/next-beta.md`)
- [ ] Web files (part 3): every file the program opens or saves works through the browser's upload and download: open, save, import (.anim, BVH, glTF), export for Second Life (.anim), props, mesh props, the dance layer and a second figure
- [ ] Desktop-only parts in the web build (part 3): the Aurora link, Script Lab Live folders, AI folders and opening folders say in a plain message that they need the desktop program
- [ ] Browser test (part 3): the web test opens a file, saves it and exports it for Second Life in headless Chromium and checks the downloaded bytes
- [ ] Decide scope for Script Lab on web and SLua level-2 / runtime integration (SLua not approved)
