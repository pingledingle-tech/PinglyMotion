ID: WP-22
Title: AI Help on the Script Lab Web Page (explain, fix and write LSL, every answer checked)
Status: done
Owner-approved: yes
Priority: 22
Reason: Item 8 of the value list the project owner approved on 5 Dec 2026 01:28 Oslo («Ta 1, 2 3, 4, 6 8»; item 8 was "AI help on the Script Lab page"). It follows the earlier exploration in the owner's private notes, which recommended a copy button first and the visitor's own key with a strict security policy next. Because a visitor can send a script to an AI company, the pull request stayed a draft until the project owner had read the exact privacy text and page text; the owner chose «Ja, publiser» on 5 Dec 2026 07:13 Oslo. Gain: beginners get errors explained, scripts fixed or written from a sentence, right on the page, and every script an AI writes is checked by Script Lab before it is offered.

## Tasks

- [x] 1. "Copy question for your AI": the page writes one ready question (the task, the script, its name and Script Lab's findings) for any AI chat the visitor already uses; the AI's answer is pasted back, the script in it is checked by Script Lab and offered only without errors ("Use this script", undone with Ctrl+Z). The page sends nothing.
- [x] 2. "Ask" with the visitor's own Anthropic key, straight from the browser to `api.anthropic.com` (no server of ours): off until the visitor ticks that they agree and pastes a key; the key is kept only in the tab (or on the device with "Remember"), never with the script, and "Forget the key" removes it. Every script the AI writes is checked by Script Lab; with errors, the findings go back to the AI, at most three tries in all. Plain messages for a refused key, no credit, too many questions, a busy service and a refusal, never with the key in them. Model choice: Claude Opus 5.5 (default), Sonnet 5.5, Haiku 5.5.
- [x] 3. Security: a Content-Security-Policy on the page (only its own files run, the small theme script by its hash; it can reach only its own site and Anthropic's API); answers are always shown as plain text, never as HTML; a script over 64 KB is not sent.
- [x] 4. Privacy text: the page says what is sent where before the first use, and the privacy page says it in all six languages. Read and approved by the project owner («Ja, publiser», 5 Dec 2026 07:13 Oslo).
- [x] 5. Tests: a Node unit test of the AI code (`tools/web/scriptlab/aihelp_test.mjs`), a page test in headless Chromium with a fake Anthropic (`tools/web/scriptlab/aihelp_page_test.mjs`, in `scriptlab-web.yml`), and `tests/test_site_scriptlab_aihelp.py` (policy, one address, no key stored with the script, privacy text in six languages).

## Limits

- Only Anthropic for the own-key way; any other AI works through "Copy question for your AI". More companies need a wider policy and a new privacy text.
- An AI can still be wrong: a script that passes Script Lab passed a simulation, not Second Life. The page says so next to every answer.
- A key kept in a browser can be read by anything that runs in that page; the policy lets only the page's own files run, and the page advises a key made just for it with a low spending limit.
- Calls to Anthropic from the page could not be tried against the real service in the cloud session that built it; they are tested against a fake that checks every header and field.
