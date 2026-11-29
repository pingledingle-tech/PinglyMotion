# Security and privacy in PinglyMotion

This page says, in plain words, what PinglyMotion does with your data and how it is protected. It lists **only what is proven**. Every claim is marked:

- **tested**: an automatic test checks it on every change. The test is named.
- **not tested**: it was read in the code, but no test checks it. The file is named.

Checked against the code on 23 November 2026 (job L2-security, pull request 432). The rows about the update check, the AI Assistant's key, address and window title, the Aurora link and the Script Lab watch were checked again on 29 November 2026 (the program version of that day, with the new tests named below). If the program changes, this page must change in the same pull request (`CLAUDE.md`, "Docs in the same pull request").

How to report a security problem: [SECURITY.md](../SECURITY.md). The website's privacy page is [privacy.html](privacy.html).

## 1. What goes over the internet

| Claim | Proof |
|---|---|
| The program's only own internet use is the update check. No other part of the program opens a network connection to another computer. | **not tested.** Read in the code: the only files in `src/` that use Qt's network classes are `updatechecker.cpp` (the update check), `controlserver.cpp` (AI Assistant, this PC only) and `auroralink.cpp` (Aurora link, this PC only). No test blocks the network to prove it. |
| The update check asks GitHub's public API for the newest releases (`https://api.github.com/repos/pingledingle-tech/PinglyMotion/releases?per_page=10`). It sends the program name and version (`PinglyMotion/<version>`) and asks for JSON. GitHub also sees your IP address, as with any web request. | Address: **tested**, `pinglymotion_tests`, `BentoTest::updateCheckReadsReleaseList`. The User-Agent (only the program name and version): **tested**, `pinglymotion_tests` (`BentoTest::updateCheckRequestAndTiming`). The rest of the request (the `Accept` header): **not tested**, `src/updatechecker.cpp`. |
| It runs when the program starts, if the last successful check is more than 7 days old or there was none. After a failed check it tries again at the next start. On the first start of a new version, the What's new window is shown instead (when the `NEWS` file is next to the program, as in the downloads) and there is no check. | The 7-day rule: **tested**, `pinglymotion_tests` (`BentoTest::updateCheckRequestAndTiming`: never checked, 6 days 23 hours, 7 days 1 hour, 30 days). The rest (What's new first, a failed check): **not tested**, `UpdateChecker::onStartup` in `src/updatechecker.cpp`. |
| It is on by default. You turn it off with "Check for updates automatically" in Help > About. "Check now" in the same window checks once. | **not tested.** `src/updatersettings.cpp` (default on), `src/aboutdialog.ui`, `src/aboutdialog.cpp`. |
| GitHub's answer is read for the newest version, its release text, its page and the download addresses of its files. Only addresses of this project's own release files (`https://github.com/pingledingle-tech/PinglyMotion/releases/download/...`) are kept. Pre-releases (betas) count, because every release so far is one; drafts, odd tags and broken answers count as "no update". A version counts as new only when it is newer than this program's full release version (a beta knows its beta number when it was built from a release tag). | **tested:** `pinglymotion_tests`, `BentoTest::updateCheckReadsGitHubRelease`, `updateCheckReadsReleaseList`, `updateCheckFindsNewerRelease`. |
| Nothing is downloaded or installed without asking. When a new version is found, the update window shows its release text and an "Update now" button; only that button starts a download. The download comes only from this project's GitHub release files, never larger than the signed manifest says. | **tested:** `pinglymotion_updateinstall_tests` (`updateWindowAsksFirst`, `downloadTooLargeIsStopped`, `downloadTamperedIsRefused`, through a web server on 127.0.0.1); the address filter: `BentoTest::updateCheckReadsReleaseList`. |
| The checked update is installed when PinglyMotion closes. On Linux the AppImage file is replaced in one step after a second check of the copy. On Windows a small PowerShell script, written by PinglyMotion, waits for PinglyMotion to close, checks the zip's SHA-256 again and only then swaps the program folder; the old folder is kept beside it as `<folder>-previous`. Nothing downloaded is started before both checks. | **tested:** `pinglymotion_updateinstall_tests` (`appImageIsReplaced`, `tamperedDownloadLeavesTheAppImage`, `downloadCheckAndInstall`; on Windows `windowsHelperRunsForReal` runs the script on a test folder with a right and a wrong checksum). |
| The offer to install can be turned off: "Offer to download and install updates" in Help > About. The check itself stays under "Check for updates automatically". The public key is in the program (`src/updatekey.h`); without it the program would never install anything and only link to the download page. No signed release has been installed from GitHub yet. | **tested:** `pinglymotion_updateinstall_tests` (`aboutHasTheInstallSwitch`, `planSaysWhy`). |
| The web version has no update check. | **not tested.** `#ifdef Q_OS_WASM` in `UpdateChecker::checkUpdates` and `onStartup`. |
| An answer over 1 MB is stopped and ignored. | **not tested.** `MAX_REPLY_BYTES` in `src/updatechecker.cpp`. |
| The program sends no usage statistics, crash reports or animations anywhere. | **not tested.** Same reading of the code as the first row. |
| Links in the program's windows (for example "Download the new version from GitHub") open in your web browser only when you click them. Then the browser makes the request, not PinglyMotion. | **not tested.** Qt `<a href>` labels in `src/*.ui` and `src/aiconnectdialog.cpp`. |
| The Script Lab never goes online. `llHTTPRequest` and the other web and e-mail calls of LSL get made-up answers inside the program. | **tested** that `llHTTPRequest` gets canned answers: test `lslhttp` (`tests/tst_lslhttp.cpp`). That no socket is opened is **not tested**: read in `src/scriptlab/lsl/world.h` (no network classes in `src/scriptlab/`). |

## 2. The AI Assistant (remote control for AI apps)

The AI Assistant lets an AI app on the same PC (Claude Desktop, ChatGPT, or another) pose, play and save the animation through a small local server. The text the program will show about it is in the register, [TEACHING.md](TEACHING.md), rows `AI-01` to `AI-08` (draft).

| Claim | Proof |
|---|---|
| The AI Assistant is off when PinglyMotion starts. Only the user turns it on (the button in the status bar or the AI Assistant window). The exception is the command-line option `--control`, for scripts and tests. | Button starts off: **tested**, `pinglymotion_aiassistant_tests` (`buttonStatesAndTexts`), `pinglymotion_statusbar_tests` (`itemsSitOnPills`), `pinglymotion_control_tests` (`indicatorShowsTheState`). That the real program does not start the server without `--control`: **tested**, `tests/smoke_control.py` (the real program runs for 8 seconds: no key file, nothing listens on port 17700; run in the Linux and sanitizer jobs). That only the user's click or `--control` turns it on is read in `src/pinglymotionwindow.cpp` (`setRemoteControl(true)`). |
| It listens only on this PC (127.0.0.1). Nothing on the network can reach it. | The address it gives is `http://127.0.0.1:<port>`: **tested**, `pinglymotion_control_tests` (`serverListensOnLoopbackOnly`). That the socket is bound to loopback only: **tested**, `pinglymotion_control_tests` (`serverIsNotReachableOnOtherAddresses`: 127.0.0.1 answers, IPv6 `::1` and every other IPv4 address of the machine are refused; if the machine has no other address the test says so and tries only IPv6). |
| Every request needs a secret key of at least 64 characters. A request without the right key is refused. | **tested:** `pinglymotion_control_tests` (`serverRefusesWithoutKey`, `serverChecksKeyBeforeBody`, `serverListensOnLoopbackOnly`). |
| There is a new key each time it is turned on. Turning it off stops the server and deletes the key file. | **tested** for the server: `pinglymotion_control_tests` (`everyStartMakesANewKeyAndStopRemovesIt`: three starts give three different keys of at least 64 characters, the key file holds the current one; after "remove file, stop" the file is gone and the port is closed). That the button calls exactly these two steps is **not tested**, read in `src/pinglymotionwindow.cpp` (`setRemoteControl`). |
| Requests from web pages and requests with a wrong host name are refused. | **tested:** `pinglymotion_control_tests` (`serverRefusesWebPages`, `serverRefusesWrongHost`). |
| Too many connections, oversized headers and broken requests are refused. | **tested:** `pinglymotion_control_tests` (`serverLimitsConnections`, `serverRefusesLargeHeaders`, `serverRefusesBadRequests`). The request parser is also fuzzed (`fuzz_controlserver`, `fuzz_control`). |
| The key file can only be read by your own user account. | **tested on Linux only:** `pinglymotion_control_tests` (`connectionFileHasAddressAndKey`). On Windows the test skips this check, so it is **not tested** there. |
| The status bar shows that the AI Assistant is on, and the name of each connected AI app. | **tested:** `pinglymotion_aiassistant_tests` (`buttonStatesAndTexts`, `indicatorRemembersWhoConnected`), `pinglymotion_control_tests` (`indicatorShowsTheState`). Limit: the name is the one the AI app gives itself; the program cannot check it. A program without a name shows as "A program". |
| The window title also says "AI Assistant on" while it is on. | **tested** in the real program: `tests/smoke_control.py` reads the window title with `xdotool` (the check is skipped where `xdotool` is not installed, so it runs in the sanitizer job only). `updateWindowTitle` in `src/pinglymotionwindow.cpp`. |
| The program remembers only the names of AI apps that connected and when, never the key. | **tested:** `pinglymotion_aiassistant_tests` (`namesAreRememberedNotTheKey`). |
| An AI can save files only in the PinglyMotion work folder. It cannot replace another existing file or write outside that folder. | **tested:** `pinglymotion_control_tests` (`filesStayInWorkFolder`). |
| An AI can read LSL scripts and notecards (Script Lab Live, `lab_watch`) only in the PinglyMotion work folder and in the folders the user added in the AI Assistant window under "Folders an AI may read scripts from", with their subfolders. Any other folder is refused with "This folder is not on your list. Add it in the AI Assistant window, under \"Folders an AI may read scripts from\", and try again.", also when it is reached through `..` or a link. Only the user changes the list, in that window; no control command can read or change it. The Script Lab panel's own folder (the user's choice) is not limited. The watch only reads them. The only write is `save_script` (WP-07): a new `.lsl` file in the watched folder when that folder is on the list, never a whole path, `..`, a hidden name or a link, at most 262 144 bytes and 100 new files per program start, and it never replaces a file it did not make since the program started. | Folder list and refusal: **tested**, `pinglymotion_control_tests` (`aiReadFolders`: default folder, subfolders, refusal message, `..`, a link out on Linux, no command or option changes the list) and `pinglymotion_aiassistant_tests` (`readFoldersList`: default entry first and not removable, Add folder..., Remove, kept after a restart). Reading: **tested**, `pinglymotion_control_tests` (`scriptLabLiveCommands`). That the watch writes nothing: **tested**, `pinglymotion_control_tests` (`labWatchWritesNothing`: a folder with scripts, a notecard folder and a hidden file is byte for byte, size, time and rights the same after watching, rescanning, running and reading the result). `save_script`: **tested**, `pinglymotion_control_tests` (`saveScript`: written as sent and run, Windows line breaks kept, no folder watched, folder not on the list, whole path, `..`, hidden and reserved names, other endings, too long and too large, existing file without `replace` and a file it did not make, a linked folder and file on Linux, the limit of 100). |
| An AI can take pictures of the 3D view (`screenshot`). | **tested:** `pinglymotion_control_tests` (`screenshotIsPng` and the other `screenshot` tests). |
| PinglyMotion sends nothing to any AI company. The AI app itself may send what it reads (poses, pictures, script text) to its company's servers; that company's privacy rules apply. | PinglyMotion's side: **not tested**, same reading of the code as in section 1. What the AI app does is outside PinglyMotion and cannot be tested here. |
| The bridge for AI apps (`tools/mcp/pinglymotion_mcp.js`) talks only to `127.0.0.1` or `localhost`, never through a proxy, and refuses any other address in the connection file. | **tested:** `tests/test_mcp_node.py`. |

## 3. The live link to Aurora

| Claim | Proof |
|---|---|
| The link connects only to this PC. | **tested**, `pinglymotion_auroralink_tests` (`linkConnectsOnlyToThisPc`: a server on another address of this PC, with a valid token file, never gets a connection; skipped when the machine has only the loopback address). `connectToHost(QHostAddress::LocalHost, ...)` in `src/auroralink.cpp`. |
| Both sides prove they know the same key before a pose is sent. A wrong key or a missing proof is refused. | **tested:** `pinglymotion_auroralink_tests` (`wrongKeyIsRefused`, `helloWithoutMutualAuthIsRefused`, `standInWithoutKeyGetsNoPose`, `wrongProofIsRefused`). |
| It is off each time PinglyMotion starts, until you turn it on in Options. | The link is off until turned on: **tested**, `pinglymotion_auroralink_tests` (`linkIsOffUntilTurnedOn`: a new link with Aurora's token file and a listening server makes no connection). That the menu entry is not restored from the settings: **not tested**, read in `src/pinglymotionwindow.cpp`. |

## 4. Files on your PC

| Claim | Proof |
|---|---|
| The error log stays on your PC. It is at most 5 MB, the oldest lines go first, and your home folder is written as `<home>`. | **tested:** `pinglymotion_applog_tests` (`limitIsFiveMegabytes`, `fileStaysUnderFiveMegabytesAndDropsOldestLines`, `homeFolderIsReplaced`, `homeFolderIsReplacedInTheFile`). That it is never sent: **not tested**, same reading as section 1. |
| Help > Clear log empties the log. | **tested:** `pinglymotion_applog_tests` (`clearEmptiesTheFile`). |
| Settings are stored on your PC only. | **not tested.** `QSettings` in `src/settings.*`; no network code reads them. |
| Damaged or hostile animation, model and script files are fuzzed every night and on request: `.anim`, `.dingle`, BVH, glTF, props, joint maps, LSL, RLV and the control commands. | **tested:** the fuzz workflow (`.github/workflows/fuzz.yml`, targets in `fuzz/`), and the sanitizer build (`asan-ubsan` check) on every pull request. |

## 5. How the project checks itself

| Claim | Proof |
|---|---|
| CodeQL (security queries) analyses the C++, Python and workflow code on pull requests and every night. Its open alerts are listed in the nightly run. | `.github/workflows/codeql.yml`; required check `analyze`. |
| New dependencies are checked for known problems on every pull request. | Required check `dependency-review`. |
| Every pull request is checked for personal data (names, e-mail addresses). | Required check `privacy`, `tools/check_privacy.py`, tested by `tests/test_check_privacy.py`. |
| Security alerts are fixed as ordinary jobs, and only counted as fixed when CodeQL confirms it. No alert is dismissed by hand. | The rule: `CLAUDE.md`, "The job queue", "Security alerts". |
| The check that a signed update must pass before any file is replaced: the Ed25519 signature over the release's update manifest with the public key built into the program, then the manifest's format, then that the version is newer (no downgrade) and is the release that was offered, then the downloaded file's exact size and SHA-256. Any failure refuses the update and the old version is kept. Format and key steps: [RELEASE_SIGNING.md](RELEASE_SIGNING.md). | **tested:** `pinglymotion_updateverify_tests` (tampered manifest and file, wrong key, cut-off manifest and signature, downgrade, RFC 8032 vectors), `pinglymotion_updateinstall_tests` (`manifestMustMatchTheRelease`); fuzz target `fuzz_updatemanifest`. |
| Each release has `SHA256SUMS` and a signed build attestation. | **not tested here.** `.github/workflows/release.yml`; how to check a download: [SECURITY.md](../SECURITY.md). |

## 6. Honest limits

What this page cannot promise yet:

- **No test blocks the network.** That the program makes no other connection is read in the code, not tested.
- **The key file's owner-only rights are not tested on Windows.** The automatic tests run on Linux and Windows, but on Windows the test skips this one check.
- **The update check's 1 MB limit and the `Accept` header are not tested.** The User-Agent, the 7-day rule and the reading of GitHub's answer are.
- **A real update from GitHub has not been installed yet.** The download and swap are tested with a local web server and test keys; the first signed release will be the first real run.
- **The AI app's name in the status bar is not checked.** Any program on this PC that has the key can give any name.
- **What an AI app does with what it reads** is decided by that app and its company, not by PinglyMotion.
- **Screen readers are not tested.** For example, the Script Lab editor's suggestion list has not been tried with a screen reader.
- **macOS** has no build and is not tested.

## 7. Legal text (GDPR)

> **Not written yet. This place is kept for the legal privacy text (GDPR).**
> It must be written or approved by the project owner or a lawyer before it is published. No AI session writes or changes this text on its own. Until then, the website's [privacy.html](privacy.html) is the published policy.
