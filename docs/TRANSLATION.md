# Translating PinglyMotion

The program's texts are English in the source code. It comes in Japanese (`ja`) and Simplified Chinese (`zh_CN`) too, since 7 Dec 2026 ([WP-35](packages/WP-35-program-languages.md)): first drafts made by Claude, which a person who reads the language should check. The texts still change, so the files are kept up to date with `tools/translations.py` (below).

## How it works

- Every text the user reads is written `tr("...")` (in a class without `Q_OBJECT`: `QObject::tr` or `QCoreApplication::translate("Context", "...")`). Menus, labels and dialogs made in `src/*.ui` are translated the same way. The English wording in the code is the source text; never change a wording only to fix a translation.
- `translations/pinglymotion_en.ts` is the English source file: the list of every text, made by `lupdate` from the code. One file per language is next to it: `translations/pinglymotion_<code>.ts` (`ja`, `zh_CN`; later perhaps `nb`, `de`, `pt_BR`).
- The build compiles the `.ts` files to `.qm` files and puts them into the program (`:/i18n/pinglymotion_<code>.qm`). A `.qm` file in a folder `translations` next to the program is found too.
- At start (`src/main.cpp`, `src/translation.*`) the program reads the setting `language` (`UserSettings::language()`): `system` (the default) means the computer's languages, in order; anything else is one language code. The first code with a file wins; `nb_NO` is tried as `nb_NO`, then `nb`. Chinese is named by script or by country: `zh-Hans-CN`, `zh-CN`, `zh-SG` and a plain `zh` find `zh_CN`; `zh-Hant`, `zh-TW`, `zh-HK` and `zh-MO` look only for `zh_TW`, never for the Simplified file. If nothing matches, or the computer's first language is English, the program stays English. Qt's own texts (standard buttons, file dialogs) come from `qtbase_<code>.qm` (an installed Qt) or `qt_<code>.qm` (what `windeployqt` puts next to the program), loaded the same way, but only when a program translation was found.
- The user picks the language in **Setup > Language** (last section): "Same as this computer", English, then each language in its own name. The list is made from the `.qm` files the program finds (`Translation::available`), so a new language needs no code; its name comes from Qt (`Translation::nativeName`, with a few names written by hand). The choice is stored at once and used at the next start.
- Needs `lupdate` and `lrelease` (Qt LinguistTools; Debian/Ubuntu: `qt6-tools-dev qt6-l10n-tools`). Without them the program still builds, English only, and the translation test is skipped.

## Add a language

1. Add the file to `PINGLYMOTION_TS_FILES` in `src/CMakeLists.txt`, then run `cmake --build <build folder> --target update_translations`. This creates `translations/pinglymotion_<code>.ts` with every text empty ("unfinished").
2. Translate the texts (see "When the texts change" below, or Qt Linguist). Keep `%1`, `%2` and line breaks as they are; do not translate the words of control commands, file formats or Second Life terms that the viewer shows in English.
3. Add the code to `--translations` of `windeployqt` in `.github/workflows/build.yml`, `latest.yml` and `release.yml` (`tests/test_translations.py` checks this), and to the language list of `tests/test_translations.py` if the test names it.
4. Build, start the program, pick the language in Setup > Language, start it again and look at every window.

## When the texts change

The English texts still change. After a change in the code:

1. `cmake --build <build folder> --target update_translations`: lupdate adds the new texts to every language file as "unfinished", and drops the ones that are gone.
2. `python3 tools/translations.py status` says how many texts each language has done.
3. `python3 tools/translations.py export ja > ja.tsv` writes one line per English text that needs a translation, even when the text is used in many places: `<id> TAB <English> TAB <empty>`. Line breaks are written `\n`.
4. Fill in the third column (Claude can do it: give it the file and the rules of the next section), then `python3 tools/translations.py import ja ja.tsv`. Every place that uses the text gets it. A line that loses a placeholder (`%1`, `%n`), a line break, an `&` key or an HTML tag is refused and named; fix it and import again.
5. `python3 tools/translations.py check` (also a test, `translation_files`) checks every finished translation of every language.

The id is made from the English text, so an export made before a code change still fits; a line whose English text is gone is skipped. Japanese and Chinese have no plural forms: a text with `%n` gets one form.

## How Claude can do a first translation

Give Claude `translations/pinglymotion_<code>.ts` and ask it to fill in every `<translation>` and remove `type="unfinished"` from the ones it finished. Claude must keep placeholders and punctuation, use the glossary in `TEACHING_TEXTS.md` for the English words and keep the same plain, short style in the target language. It is a first draft: a person who reads the language must check it, because a wrong word in a dialog is worse than an English one. Then run the build and the test below.

## Japanese and Chinese

- Japanese `ja` and Chinese Simplified `zh_CN` are in the program since 7 Dec 2026 ([WP-35](packages/WP-35-program-languages.md); the project owner added the idea on 29 Nov 2026 and said «1 Ja» on 7 Dec). Chinese Traditional `zh_TW` stays parked: Chinese is two separate written languages here, not one.
- Words kept in English in both: PinglyMotion, Second Life, Aurora, Firestorm, Script Lab, LSL, SLua, RLV, BVH, `.anim`, Bento, Animesh, joint names, file names and control commands, so they match the viewer, the files and the manuals. Keyboard keys (`Ctrl+S`) stay as they are.
- Menu key letters follow the custom of both languages: the English letter in brackets at the end, `ファイル(&F)`, `文件(&F)`.
- Not tested by a person yet: whether buttons, panels and dialogs are wide enough for every text, and how the fonts look; Windows has Japanese and Chinese fonts, a Linux computer needs a font such as Noto Sans CJK. A beta test step.
- The manuals (`docs/MANUAL*.md` and the PDFs) are translated separately from the program texts.

## The checks

- `python3 tools/check_tr.py` finds texts in calls that put text on the screen (`setText`, `setToolTip`, `QLabel(...)`, `QMessageBox::...` and so on) that are not inside `tr()`. A text that is not for the user (a key, a file format, a command word) is allowed with `// tr-ok` and a reason on the same line. `python3 tests/test_check_tr.py` tests the checker.
- `python3 tools/check_tr.py --ts-sync <build folder>` runs `lupdate` through the build and reports texts that are missing from, or left over in, `translations/pinglymotion_en.ts`. To fix it: `cmake --build <build folder> --target update_translations`, then commit the file. The `.ts` files hold no line numbers, so they change only when a text changes.
- Both run in the Linux job of every pull request as a warning (the step never fails the build). Fix the warnings in the same pull request.
- `pinglymotion_translation_tests` (folder `tests/translation`) loads a tiny pseudo-language (`qaa`, reserved for local use) and the real Japanese and Chinese files and checks exact texts, the order of the languages, the Chinese script and country names, the list Setup shows, that a language code can never point outside the translation folders, and that the texts the pseudo-language translates are in the English source file.
- `translation_files` (`tests/test_translations.py`) runs `tools/translations.py check`, checks that every `.ts` file is in `PINGLYMOTION_TS_FILES` and in the Windows packaging, and tests the export and import.

## Not translated

- The LSL interpreter's messages (`src/scriptlab/lsl/`): they are about script code, and the same text is often compared in tests.
- The control commands and their answers (`src/controlapi.*`, `src/controlserver.cpp`, `src/posedescribe.cpp`, `src/motiondescribe.cpp`, `src/animcheck.cpp`): they are for programs and assistants, not for the user's screen.
- Second Life names (attachment points, joint names) and the credits' proper names.

These areas are in the `SKIP` list of `tools/check_tr.py`. A text from one of them that reaches a dialog should be moved out and into `tr()`.
