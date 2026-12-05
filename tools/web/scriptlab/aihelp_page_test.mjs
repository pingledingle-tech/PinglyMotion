// GUI test of AI help on the Script Lab web page (WP-22, docs/SCRIPT_LAB_WEB.md "AI help") in headless Chromium.
// Anthropic's API is never called: every request to api.anthropic.com is answered by a fake here, which also records
// what the page sent. Checks: nothing is sent without the visitor's yes and key, the copied question, a pasted answer,
// the ask-check-retry loop, "Use this script" and Ctrl+Z, where the key is kept and forgotten, error and refusal
// messages, answers shown as text only, the Content-Security-Policy (no other address can be reached), both themes
// and a phone-wide window.
//
//   node tools/web/scriptlab/aihelp_page_test.mjs <folder with pinglyscript.js> <docs folder> [output folder]
//
// Exit code 0: every check passed. 1: a check failed. 2: wrong use.
import { mkdir, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { chromium } from 'playwright';
import { serve } from './serve.mjs';

const [buildDir, docsDir, outDir = 'scriptlab-aihelp'] = process.argv.slice(2);
if (!buildDir || !docsDir) {
  console.error('usage: node aihelp_page_test.mjs <folder with pinglyscript.js> <docs folder> [output folder]');
  process.exit(2);
}
const { server, url } = await serve([['/scriptlab/', join(docsDir, 'scriptlab')], ['/scriptlab/', buildDir], ['/', docsDir]]);
await mkdir(outDir, { recursive: true });

const results = [];
const log = [];
function check(name, ok, detail = '') { results.push(`${ok ? 'PASS' : 'FAIL'} ${name}${detail ? `: ${detail}` : ''}`); }

const KEY = 'sk-ant-test-0000000000000000';
const BROKEN = 'default\n{\n    state_entry()\n    {\n        llOwnerSay("Hi")\n    }\n}\n';
const FIXED = 'default\n{\n    state_entry()\n    {\n        llOwnerSay("Hi");\n    }\n}\n';
const reply = (text, extra = {}) => ({ id: 'msg_test', type: 'message', role: 'assistant', content: [{ type: 'text', text }], stop_reason: 'end_turn', ...extra });

// the fake Anthropic: answers from a queue, records every request
const sent = [];
let queue = [];
const otherHosts = [];

const browser = await chromium.launch();
const context = await browser.newContext({ viewport: { width: 1280, height: 900 } });
await context.grantPermissions(['clipboard-read', 'clipboard-write'], { origin: url });
await context.addInitScript(() => {
  window.cspViolations = [];
  document.addEventListener('securitypolicyviolation', (e) => window.cspViolations.push(`${e.violatedDirective} ${e.blockedURI}`));
});
await context.route('https://api.anthropic.com/**', async (route) => {
  const request = route.request();
  if (request.method() === 'OPTIONS') {
    await route.fulfill({ status: 204, headers: { 'access-control-allow-origin': '*', 'access-control-allow-headers': '*', 'access-control-allow-methods': 'POST' } });
    return;
  }
  sent.push({ url: request.url(), headers: request.headers(), body: JSON.parse(request.postData() || '{}') });
  const next = queue.shift() || { status: 500, body: { type: 'error', error: { type: 'api_error', message: 'no answer queued' } } };
  await route.fulfill({ status: next.status || 200, contentType: 'application/json', headers: { 'access-control-allow-origin': '*' }, body: JSON.stringify(next.body) });
});
const page = await context.newPage();
page.on('console', (m) => log.push(`console.${m.type()}: ${m.text()}`));
page.on('pageerror', (e) => log.push(`pageerror: ${e.message}`));
page.on('request', (r) => {
  const host = new URL(r.url()).host;
  if (!r.url().startsWith(url) && host !== 'api.anthropic.com' && host !== 'example.com' && !r.url().startsWith('data:')) otherHosts.push(r.url());
});

const text = () => page.evaluate(() => window.scriptLabEditor.view.state.doc.toString());
async function setEditor(source) {
  await page.evaluate((s) => {
    const view = window.scriptLabEditor.view;
    view.dispatch({ changes: { from: 0, to: view.state.doc.length, insert: s } });
  }, source);
}
const aiStatus = () => page.locator('#ai-status').textContent();
const stored = () => page.evaluate((k) => ({ session: sessionStorage.getItem(k), local: localStorage.getItem(k), lab: localStorage.getItem('pinglymotion-scriptlab') }), 'pinglymotion-scriptlab-ai');

try {
  await page.goto(`${url}/scriptlab/`);
  await page.waitForSelector('body[data-ready="true"]', { timeout: 60000 });
  check('the page loads with its Content-Security-Policy', (await page.evaluate(() => window.cspViolations.length)) === 0,
    (await page.evaluate(() => window.cspViolations.join(' | '))));

  // the policy: no address but this site and Anthropic's API can be reached from the page
  const blocked = await page.evaluate(async () => {
    try { await fetch('https://example.com/steal', { method: 'POST', body: 'x' }); return 'reached'; } catch { return 'blocked'; }
  });
  check('the page cannot send anything to another address (connect-src)', blocked === 'blocked', blocked);
  const inline = await page.evaluate(() => {
    const s = document.createElement('script');
    s.textContent = 'window.injected = true';
    document.head.append(s);
    return window.injected === true;
  });
  check('an injected inline script does not run (script-src)', !inline);

  check('AI help is closed at first', !(await page.locator('#ai-box').evaluate((d) => d.open)));
  await page.click('#ai-box > summary');
  check('AI help opens', await page.locator('#ai-box').evaluate((d) => d.open));
  check('the privacy sentence names Anthropic and says nothing goes through PinglyMotion',
    /api\.anthropic\.com[\s\S]*do not go through PinglyMotion/.test(await page.locator('#ai-privacy').textContent()));
  check('Ask is off without a yes and a key', await page.locator('#ai-ask').isDisabled());
  await page.fill('#ai-key', KEY);
  check('Ask is still off with a key but no yes', await page.locator('#ai-ask').isDisabled());
  await page.fill('#ai-key', '');
  await page.check('#ai-consent');
  check('Ask is still off with a yes but no key', await page.locator('#ai-ask').isDisabled());
  await page.uncheck('#ai-consent');

  // 1. copy a question for your own AI
  await setEditor(BROKEN);
  await page.waitForTimeout(700);
  await page.selectOption('#ai-task', 'explain');
  await page.click('#ai-copy');
  const question = await page.evaluate(() => navigator.clipboard.readText());
  check('Copy question holds the script and Script Lab\'s finding', question.includes('llOwnerSay("Hi")') && /error line \d+/.test(question), question.slice(0, 120));
  check('the copied question asks to explain, in plain words', /Explain each error/.test(question));
  check('the copied question holds no key', !/sk-ant-/.test(question));
  check('copying sent nothing anywhere', sent.length === 0);

  // a pasted answer is checked, offered and used; Ctrl+Z takes it back
  await page.fill('#ai-paste', `Here is the fix:\n\n\`\`\`lsl\n${FIXED}\`\`\`\nI added the missing semicolon.`);
  await page.click('#ai-paste-check');
  check('a pasted script is checked in Script Lab', /no errors/.test(await page.locator('#ai-result-line').textContent()), await page.locator('#ai-result-line').textContent());
  check('the answer is marked as made by an AI', /Made by an AI[\s\S]*Second Life/.test(await page.locator('#ai-label').textContent()));
  await page.waitForTimeout(700); // so Undo treats the AI's script as its own step, not one with the text set above
  await page.click('#ai-use');
  check('Use this script puts it in the editor', (await text()) === FIXED);
  check('the main check runs on the used script', /^Check passed/.test(await page.locator('#status').textContent()), await page.locator('#status').textContent());
  await page.click('.cm-content');
  await page.keyboard.press('Control+z');
  check('Ctrl+Z takes the AI\'s script back', (await text()) === BROKEN, JSON.stringify((await text()).slice(0, 60)));

  // a pasted script that still has errors is not offered
  await page.fill('#ai-paste', `\`\`\`lsl\n${BROKEN}\`\`\``);
  await page.click('#ai-paste-check');
  check('a pasted script with errors is not offered', (await page.locator('#ai-use').isHidden()) && /still finds 1 error/.test(await page.locator('#ai-result-line').textContent()),
    await page.locator('#ai-result-line').textContent());

  // an answer is shown as text, never as HTML
  await page.fill('#ai-paste', 'Look: <img src=x onerror="window.pwned=1"> <b>bold</b>');
  await page.selectOption('#ai-task', 'describe');
  await page.click('#ai-paste-check');
  check('an answer with HTML is shown as plain text', (await page.locator('#ai-text img, #ai-text b').count()) === 0 && (await page.locator('#ai-text').textContent()).includes('<img'));
  check('nothing in an answer runs', !(await page.evaluate(() => window.pwned === 1)));

  // 2. ask with your own key: nothing is sent before the yes
  await page.fill('#ai-key', KEY);
  check('no request before the yes', sent.length === 0);
  await page.check('#ai-consent');
  check('Ask is on with a yes and a key', !(await page.locator('#ai-ask').isDisabled()));
  const keptTab = await stored();
  check('the key is kept in this tab only (not on the device, not with the script)',
    (keptTab.session || '').includes(KEY) && !keptTab.local && !(keptTab.lab || '').includes(KEY), JSON.stringify({ local: keptTab.local }));

  // fix: the first answer still has an error, the AI gets the finding and the second answer passes
  await page.selectOption('#ai-task', 'fix');
  queue = [
    { body: reply(`\`\`\`lsl\n${BROKEN}\`\`\``) },
    { body: reply(`Fixed:\n\`\`\`lsl\n${FIXED}\`\`\`\nAdded a semicolon.`) },
  ];
  await page.click('#ai-ask');
  await page.waitForFunction(() => /answered|error|declined|reached/i.test(document.getElementById('ai-status').textContent), null, { timeout: 15000 });
  check('the AI was asked twice: Script Lab sent its error back', sent.length === 2, String(sent.length));
  const first = sent[0] || { headers: {}, body: {} };
  check('the request goes to Anthropic\'s Messages API', first.url === 'https://api.anthropic.com/v1/messages', first.url);
  check('the request carries the key, the API version and the browser switch',
    first.headers['x-api-key'] === KEY && first.headers['anthropic-version'] === '2026-10-21' && first.headers['anthropic-dangerous-direct-browser-access'] === 'true');
  check('the request sends no cookies and no page address', !first.headers.cookie && !first.headers.referer);
  check('the default model is Claude Opus 5.5', first.body.model === 'claude-opus-5-5', first.body.model);
  check('the question holds the script and its finding', JSON.stringify(first.body.messages || []).includes('llOwnerSay(\\"Hi\\")'));
  const retry = (sent[1]?.body.messages || []).at(-1)?.content || '';
  check('the second request sends Script Lab\'s findings back', /Script Lab checked your script/.test(retry) && /line \d+/.test(retry), retry.slice(0, 100));
  check('the result says it passed after 2 tries', /after 2 tries: no errors/.test(await page.locator('#ai-result-line').textContent()), await page.locator('#ai-result-line').textContent());
  await page.click('#ai-use');
  check('the AI\'s fixed script is used', (await text()) === FIXED);

  // a script that never passes is not offered after three tries
  await setEditor(BROKEN);
  sent.length = 0;
  queue = [1, 2, 3].map(() => ({ body: reply(`\`\`\`lsl\n${BROKEN}\`\`\``) }));
  await page.click('#ai-ask');
  await page.waitForFunction(() => /answered|error/i.test(document.getElementById('ai-status').textContent), null, { timeout: 15000 });
  check('at most three tries', sent.length === 3, String(sent.length));
  check('a script that keeps failing is not offered', await page.locator('#ai-use').isHidden());

  // write from a description: needs the description
  await page.selectOption('#ai-task', 'write');
  check('the description field shows for "Write a script"', await page.locator('#ai-wish').isVisible());
  sent.length = 0;
  await page.click('#ai-ask');
  check('Write without a description asks for one and sends nothing', /Describe the script/.test(await aiStatus()) && sent.length === 0, await aiStatus());
  await page.fill('#ai-wish', 'Say hello when touched');
  queue = [{ body: reply('```lsl\ndefault\n{\n    touch_start(integer n)\n    {\n        llSay(0, "Hello");\n    }\n}\n```') }];
  await page.click('#ai-ask');
  await page.waitForFunction(() => /answered|error/i.test(document.getElementById('ai-status').textContent), null, { timeout: 15000 });
  check('the description is sent', JSON.stringify(sent[0]?.body.messages || []).includes('Say hello when touched'));
  check('a written script that passes is offered', !(await page.locator('#ai-use').isHidden()));

  // explain what it does: text only, no Use button
  await page.selectOption('#ai-task', 'describe');
  queue = [{ body: reply('It says Hi to the owner when it starts.') }];
  await page.click('#ai-ask');
  await page.waitForFunction(() => /answered|error/i.test(document.getElementById('ai-status').textContent), null, { timeout: 15000 });
  check('an explanation is shown without a Use button', (await page.locator('#ai-text').textContent()).includes('says Hi') && (await page.locator('#ai-result').isHidden()));

  // errors and refusals: plain messages, never the key
  queue = [{ status: 401, body: { type: 'error', error: { type: 'authentication_error', message: `invalid x-api-key ${KEY}` } } }];
  await page.click('#ai-ask');
  await page.waitForFunction(() => /refused/.test(document.getElementById('ai-status').textContent), null, { timeout: 15000 }).catch(() => {});
  check('a refused key gets a plain message without the key', /refused the key/.test(await aiStatus()) && !(await aiStatus()).includes('sk-ant'), await aiStatus());
  queue = [{ body: { ...reply(''), content: [], stop_reason: 'refusal' } }];
  await page.click('#ai-ask');
  await page.waitForFunction(() => /declined/.test(document.getElementById('ai-status').textContent), null, { timeout: 15000 }).catch(() => {});
  check('a refusal gets a plain message', /declined/.test(await aiStatus()), await aiStatus());

  // the model choice is sent
  await page.selectOption('#ai-model', 'claude-haiku-5-5');
  sent.length = 0;
  queue = [{ body: reply('Short answer.') }];
  await page.click('#ai-ask');
  await page.waitForFunction(() => /answered|error/i.test(document.getElementById('ai-status').textContent), null, { timeout: 15000 });
  check('the chosen model is sent', sent[0]?.body.model === 'claude-haiku-5-5', sent[0]?.body.model);

  // remember and forget
  await page.check('#ai-remember');
  const keptDevice = await stored();
  check('Remember keeps the key on this device instead of the tab', (keptDevice.local || '').includes(KEY) && !keptDevice.session);
  await page.reload();
  await page.waitForSelector('body[data-ready="true"]', { timeout: 60000 });
  check('a remembered key is there after a reload', (await page.inputValue('#ai-key')) === KEY && (await page.isChecked('#ai-remember')));
  await page.click('#ai-box > summary');
  await page.click('#ai-forget');
  const forgotten = await stored();
  check('Forget the key removes it from this browser', !forgotten.local && !forgotten.session && (await page.inputValue('#ai-key')) === '' && !(await page.isChecked('#ai-consent')));
  check('Ask is off again after Forget', await page.locator('#ai-ask').isDisabled());

  // looks: both themes and a phone-wide window
  await setEditor(BROKEN);
  await page.fill('#ai-paste', `\`\`\`lsl\n${FIXED}\`\`\``);
  await page.selectOption('#ai-task', 'fix');
  await page.click('#ai-paste-check');
  for (const theme of ['light', 'dark']) {
    await page.click(`[data-theme-choice="${theme}"]`);
    await page.waitForTimeout(300);
    await page.locator('.lab-ai').screenshot({ path: join(outDir, `aihelp-${theme}.png`) });
  }
  await page.click('[data-theme-choice="light"]');
  await page.setViewportSize({ width: 390, height: 844 });
  const overflow = await page.evaluate(() => document.documentElement.scrollWidth - window.innerWidth);
  check('a phone-wide window has no sideways scrolling', overflow <= 0, `${overflow}px`);
  await page.locator('.lab-ai').screenshot({ path: join(outDir, 'aihelp-phone.png') });
  check('the AI status is a polite live region', (await page.getAttribute('#ai-status', 'aria-live')) === 'polite');
} catch (e) {
  check('the test ran to the end', false, e.message);
}

const violations = await page.evaluate(() => window.cspViolations || []).catch(() => []);
const expected = violations.filter((v) => !/example\.com|inline/.test(v));
check('no other Content-Security-Policy violations', expected.length === 0, expected.slice(0, 3).join(' | '));
check('no request went to any other address', otherHosts.length === 0, otherHosts.slice(0, 3).join(' | '));
const errors = log.filter((l) => l.startsWith('pageerror') || (l.startsWith('console.error') && !/Content Security Policy|example\.com|Failed to fetch|Failed to load resource|ERR_/.test(l)));
check('no errors in the page', errors.length === 0, errors.slice(0, 3).join(' | '));
await browser.close();
server.close();

await writeFile(join(outDir, 'aihelp-test.txt'), [...results, '', ...log].join('\n'));
console.log(results.join('\n'));
const failed = results.filter((r) => r.startsWith('FAIL')).length;
console.log(`\n${results.length - failed} of ${results.length} checks passed`);
process.exit(failed ? 1 : 0);
