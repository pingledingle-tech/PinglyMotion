ID: WP-35
Title: The Program in More Languages (Japanese and Simplified Chinese first)
Status: active
Owner-approved: yes
Priority: 35
Reason: Parked item "Additional UI languages and language switcher" ([PARKED.md](PARKED.md); Japanese and Chinese added as ideas by the project owner on 29 Nov 2026). The project owner answered «1 Ja» on 7 Dec 2026 01:27 Oslo to the job chat's list, where item 1 was more languages in the program, also Japanese and Chinese. Gain: people who read Japanese or Chinese better than English can use every menu, button and help text in their own language, and pick it in Setup.

## Tasks

- [ ] 1. A language choice in Setup ("Same as this computer", English, then each language in its own name; used at the next start), found from the translation files the program carries, so a new language needs no code. Chinese computers find the right file whether they name the script ("zh-Hans") or the country ("zh-CN"); a Traditional Chinese computer never gets the Simplified file. Tested (`tests/setupdialog`, `tests/translation`).
- [ ] 2. A tool for texts that still change: `tools/translations.py export` lists only the texts that need a translation, `import` puts them back in every place they are used and refuses a line that loses a placeholder, a line break, an & key or an HTML tag; `check` runs in the tests (`tests/test_translations.py`).
- [ ] 3. Japanese (`ja`) and Simplified Chinese (`zh_CN`) translation files with every text, as first drafts made by Claude; a person who reads the language should check them.
- [ ] 4. Qt's own texts (standard buttons, file dialogs) for both languages in the Windows zip and the release (`windeployqt --translations`).

Later, not started: Traditional Chinese (`zh_TW`) and other languages stay in [PARKED.md](PARKED.md); checking every window by eye in Japanese and Chinese (text width, fonts) is a beta test step; the manuals are translated separately.
