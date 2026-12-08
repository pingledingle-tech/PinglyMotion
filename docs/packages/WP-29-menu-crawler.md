ID: WP-29
Title: Press every menu button in one go (menu crawler)
Status: done
Owner-approved: yes
Priority: 8
Reason: Done: built in pull request 743; the project owner said «start» on 5 Dec 2026 08:50 Oslo for the wish from Pingle-Works (issue 651), after being told it needs a start.

## Tasks

- [x] 1. A menu crawler in the Script Lab core (`src/scriptlab/lsl/crawl.*`): from a test world and the input that opens a menu, it presses every button of every dialog it reaches, each press in a fresh run of the whole world, and follows each new dialog until no new one appears (dialogs compared with numbers and given patterns left out). Findings: `dialog-no-close`, `dialog-no-back`, `button-silent`, `blank-slot`, `input-rejected`, script errors, `crawl-incomplete` at the run limit. The control command `lsl_crawl` and `pinglyscript crawl <test.json>` both use it (the project owner's rule: new script-testing features live in Script Lab), with a test and docs ([SCRIPT_CLI.md](../SCRIPT_CLI.md), [CONTROL.md](../CONTROL.md))

- [x] 2. Crawler 2.0 (plan of 8 Dec 2026, task 3, after the project owner's «Start alle» on 8 Dec 2026 09:49 Oslo): a coverage report (each dialog's `pressed` and `not_pressed` buttons, `coverage` with the totals, `NOT PRESSED` and `COVERAGE` lines in `pinglyscript crawl`), many presses in one run instead of a fresh run of the world per press (the entry input again and the way back to the menu, or the next button at once on a menu that shows itself again; `chain` 1 keeps the old way), and one `dialog-no-close` finding that counts the dialogs instead of one per dialog (the viewer's Ignore button closes every dialog; `no_close` each gives the old list). Roles (owner, trusted, stranger), HUD buttons on prims and a repro test from a finding are left for a later task, and a world snapshot waits for the shared-world work in `sandbox.*`.

## Background

Pingle-Works kept its own Python crawler (about 250 lines around `pinglyscript run --json`) to test all menus of a HUD system; issue 651 asked for the same as a built-in command. It builds on the `input-rejected` rule of issue 648 (a press that never reached a script is a failure).
