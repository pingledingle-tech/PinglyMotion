// GUI test of the Script Lab web page (WP-15 parts 2-4, docs/SCRIPT_LAB_WEB.md) in headless Chromium: the buttons,
// the example picker, opening and downloading a file, saving in the browser, the editor's suggestions and marks,
// the findings list, the run log (uncut, with simulated L$), keyboard use, both themes and a phone-wide window.
//
//   node tools/web/scriptlab/page_test.mjs <folder with pinglyscript.js> <docs folder> [output folder]
//
// Exit code 0: every check passed. 1: a check failed. 2: wrong use.
import { mkdir, writeFile, readFile } from 'node:fs/promises';
import { join } from 'node:path';
import { chromium } from 'playwright';
import { serve } from './serve.mjs';

const [buildDir, docsDir, outDir = 'scriptlab-page'] = process.argv.slice(2);
if (!buildDir || !docsDir) {
  console.error('usage: node page_test.mjs <folder with pinglyscript.js> <docs folder> [output folder]');
  process.exit(2);
}
// the page as it is published: docs/scriptlab with the program files next to it, site.css one folder up
const { server, url } = await serve([['/scriptlab/', join(docsDir, 'scriptlab')], ['/scriptlab/', buildDir], ['/', docsDir]]);
await mkdir(outDir, { recursive: true });

const results = [];
const log = [];
function check(name, ok, detail = '') { results.push(`${ok ? 'PASS' : 'FAIL'} ${name}${detail ? `: ${detail}` : ''}`); }

const browser = await chromium.launch();
const context = await browser.newContext({ acceptDownloads: true, viewport: { width: 1280, height: 900 } });
await context.grantPermissions(['clipboard-read', 'clipboard-write'], { origin: url });
const page = await context.newPage();
page.on('console', (m) => log.push(`console.${m.type()}: ${m.text()}`));
page.on('pageerror', (e) => log.push(`pageerror: ${e.message}`));

const status = () => page.locator('#status').textContent();
const text = () => page.evaluate(() => window.scriptLabEditor.view.state.doc.toString());
async function setEditor(source) {
  await page.evaluate((s) => {
    const view = window.scriptLabEditor.view;
    view.dispatch({ changes: { from: 0, to: view.state.doc.length, insert: s } });
  }, source);
}
const cursorLine = () => page.evaluate(() => {
  const view = window.scriptLabEditor.view;
  return view.state.doc.lineAt(view.state.selection.main.head).number;
});

try {
  await page.goto(`${url}/scriptlab/`);
  await page.waitForSelector('body[data-ready="true"]', { timeout: 60000 });
  check('the page loads and says it is ready', /ready/.test(await status()), await status());
  check('Check and Run are enabled once loaded', !(await page.locator('#check').isDisabled()) && !(await page.locator('#run').isDisabled()));
  check('the simulation note is on the page', /not Second Life/.test(await page.locator('#sim-note').textContent()));
  check('a new visitor gets the starter script', (await text()).includes('Hello, Avatar!'));

  await page.click('#check');
  check('Check passes the starter script', /^Check passed/.test(await status()), await status());

  await setEditor('default\n{\n    state_entry()\n    {\n        llOwnerSay("Hi")\n    }\n}\n');
  await page.click('#check');
  const first = page.locator('#findings button').first();
  check('Check lists a compile error', /Check found problems: 1 error/.test(await status()) && /line 6/.test(await first.textContent()), await first.textContent().catch(() => ''));
  await page.evaluate(() => window.scriptLabEditor.view.dispatch({ selection: { anchor: 0 } }));
  await first.click();
  check('clicking a finding moves the cursor to its line', (await cursorLine()) === 6, String(await cursorLine()));
  await page.waitForSelector('.cm-lintRange-error', { timeout: 5000 }).catch(() => {});
  check('the error is marked in the text', (await page.locator('.cm-lintRange-error').count()) > 0);

  await setEditor('default\n{\n    state_entry()\n    {\n        llOwnerSay("Hello there");\n    }\n}\n');
  await page.click('#run');
  check('Run shows what the script said', (await page.locator('#log').textContent()).includes('Hello there'));
  check('Run says it is a simulation', /simulation, not Second Life/.test(await status()), await status());
  check('Run says the log is whole', /the whole log/.test(await page.locator('#log-info').textContent()), await page.locator('#log-info').textContent());

  // a long run: more lines than the sandbox's old 2000-line limit, and the log stays whole
  await setEditor('default\n{\n    state_entry()\n    {\n        integer i;\n        for (i = 0; i < 3000; ++i) llOwnerSay("line " + (string)i);\n    }\n}\n');
  await page.click('#run');
  const longLog = await page.locator('#log').textContent();
  check('a long run keeps the whole log', longLog.includes('line 2999') && /the whole log/.test(await page.locator('#log-info').textContent()),
    await page.locator('#log-info').textContent());

  // simulated L$: the owner starts with a balance and the script pays
  await setEditor('default\n{\n    state_entry()\n    {\n        llRequestPermissions(llGetOwner(), PERMISSION_DEBIT);\n    }\n    run_time_permissions(integer p)\n    {\n        if (p & PERMISSION_DEBIT) llGiveMoney("a2e76fcd-9360-4f6d-a924-000000000099", 25);\n    }\n}\n');
  await page.click('#test-box summary');
  await page.fill('#test', '{ "balance": 100, "avatars": [ { "name": "Shop", "key": "a2e76fcd-9360-4f6d-a924-000000000099", "balance": 0 } ] }');
  await page.click('#run');
  const balances = await page.locator('#balances').textContent();
  check('Run shows simulated L$ balances', !(await page.locator('#balances').isHidden()) && /L\$75/.test(balances) && /L\$25/.test(balances), balances);

  await page.fill('#test', '{ "expect": [ ');
  await page.click('#run');
  check('a broken test file is explained, not run', /not valid JSON/.test(await status()), await status());
  await setEditor('default { state_entry() { llOwnerSay("Ready"); } }\n');
  await page.fill('#test', '{ "expect": [ { "said": "Ready" } ] }');
  await page.click('#run');
  check('Run with a test file counts the expectations', /1 of 1 passed/.test(await status()), await status());
  await page.fill('#test', '');
  await page.locator('#test').dispatchEvent('change');

  // RLV lines: a known command passes, a made-up one is found
  await setEditor('default\n{\n    state_entry()\n    {\n        llOwnerSay("@detach=n");\n        llOwnerSay("@flyy=n");\n    }\n}\n');
  await page.click('#rlv');
  const rlvText = await page.locator('#findings').textContent();
  check('Check RLV lines finds an unknown command', /RLV check found problems for RLVa/.test(await status()) && /flyy/.test(rlvText), await status());

  // keyboard: Ctrl+Enter runs, Ctrl+Shift+Enter checks
  await page.click('.cm-content');
  await page.keyboard.press('Control+Shift+Enter');
  check('Ctrl+Shift+Enter checks', /^Check passed/.test(await status()), await status());
  await page.keyboard.press('Control+Enter');
  check('Ctrl+Enter runs', /^Run finished/.test(await status()), await status());

  // WP-20 part 3: a name that ends in .luau makes Check and Run treat the script as SLua
  check('the page says SLua works with a .luau name', /\.luau/.test(await page.locator('#slua-note').textContent()));
  await page.fill('#name', 'door.luau');
  await page.locator('#name').dispatchEvent('change');
  check('a .luau name is kept', (await page.inputValue('#name')) === 'door.luau', await page.inputValue('#name'));
  await setEditor('ll.OwnerSay("hi from SLua")\n');
  await page.click('#check');
  check('Check passes an SLua script', /^Check passed/.test(await status()), await status());
  await page.click('#run');
  check('Run shows what the SLua script said', (await page.locator('#log').textContent()).includes('hi from SLua'), await status());
  await setEditor('local x =\nll.OwnerSay("x"');
  await page.click('#check');
  check('Check lists an SLua compile error at its line', /Check found problems: 1 error/.test(await status()) && /line 2/.test(await page.locator('#findings').textContent()),
        await page.locator('#findings').textContent());
  await page.fill('#name', 'script.lsl');
  await page.locator('#name').dispatchEvent('change');

  // suggestions from the program's own list
  await setEditor('default\n{\n    state_entry()\n    {\n        \n    }\n}\n');
  await page.click('.cm-content');
  await page.evaluate(() => { const v = window.scriptLabEditor.view; v.dispatch({ selection: { anchor: v.state.doc.line(5).to } }); });
  await page.keyboard.type('llOwnerS');
  await page.waitForSelector('.cm-tooltip-autocomplete', { timeout: 5000 }).catch(() => {});
  const offered = await page.locator('.cm-tooltip-autocomplete').textContent().catch(() => '');
  check('typing offers the program\'s suggestions', offered.includes('llOwnerSay'), offered.slice(0, 80));
  await page.keyboard.press('Escape');

  // examples
  const exampleCount = await page.locator('#example option').count();
  check('the example picker lists the examples', exampleCount > 5, String(exampleCount - 1));
  await page.selectOption('#example', 'hello.lsl');
  check('choosing an example opens it and its name', (await page.inputValue('#name')) === 'hello.lsl' && /opened/.test(await status()), await page.inputValue('#name'));
  const example = await text();

  // saving in the browser: a reload keeps the script and the name
  await page.waitForTimeout(600);
  await page.reload();
  await page.waitForSelector('body[data-ready="true"]', { timeout: 60000 });
  check('the script is kept after a reload', (await text()) === example && (await page.inputValue('#name')) === 'hello.lsl');

  // download and open
  const [download] = await Promise.all([page.waitForEvent('download'), page.click('#download')]);
  const saved = await readFile(await download.path(), 'utf8');
  check('Download .lsl saves the script with its name', download.suggestedFilename() === 'hello.lsl' && saved === example, download.suggestedFilename());
  await page.setInputFiles('#open-file', { name: 'door script.lsl', mimeType: 'text/plain', buffer: Buffer.from('default { touch_start(integer n) { llSay(0, "Door"); } }\n') });
  await page.waitForFunction(() => document.getElementById('name').value === 'door script.lsl');
  check('Open .lsl opens a file from the computer', (await text()).includes('"Door"'));
  await page.fill('#name', '../../evil<name>');
  await page.locator('#name').dispatchEvent('change');
  check('the name is cleaned to a safe file name', (await page.inputValue('#name')) === 'evilname.lsl', await page.inputValue('#name'));

  await page.click('#copy');
  const copied = await page.evaluate(() => navigator.clipboard.readText()).catch(() => '');
  check('Copy puts the script on the clipboard', copied.includes('"Door"'));
  await page.click('#new');
  check('New starts the starter script', (await text()).includes('Hello, Avatar!') && (await page.inputValue('#name')) === 'script.lsl');

  // help on hover
  const box = await page.locator('.cm-line', { hasText: 'llOwnerSay' }).first().locator('text=llOwnerSay').boundingBox().catch(() => null);
  if (box) await page.mouse.move(box.x + 10, box.y + box.height / 2);
  await page.waitForSelector('.cm-help', { timeout: 5000 }).catch(() => {});
  check('hovering a function shows its help', ((await page.locator('.cm-help').textContent().catch(() => '')) || '').includes('llOwnerSay'));

  // themes: the code colours follow the theme
  const keyword = () => page.locator('.tok-keyword').first().evaluate((e) => getComputedStyle(e).color);
  await page.click('[data-theme-choice="light"]');
  const light = await keyword();
  await page.click('[data-theme-choice="dark"]');
  const dark = await keyword();
  check('keyword colour follows the theme (light #1A56B0, dark #7FB0FF)', light === 'rgb(26, 86, 176)' && dark === 'rgb(127, 176, 255)', `${light} / ${dark}`);
  await page.mouse.move(0, 0);
  await page.waitForTimeout(400); // let the theme's colour changes finish
  await page.screenshot({ path: join(outDir, 'scriptlab-dark.png'), fullPage: true });
  await page.click('[data-theme-choice="light"]');
  await page.mouse.move(0, 0);
  await page.waitForTimeout(400);
  await page.screenshot({ path: join(outDir, 'scriptlab-light.png'), fullPage: true });

  // phone-wide window: nothing wider than the screen
  await page.setViewportSize({ width: 390, height: 844 });
  const overflow = await page.evaluate(() => document.documentElement.scrollWidth - window.innerWidth);
  check('a phone-wide window has no sideways scrolling', overflow <= 0, `${overflow}px`);
  await page.screenshot({ path: join(outDir, 'scriptlab-phone.png'), fullPage: true });

  // tab order reaches the buttons and the status is announced
  check('the status is a polite live region', (await page.getAttribute('#status', 'aria-live')) === 'polite');
  check('the editor has a name for screen readers', (await page.getAttribute('.cm-content', 'aria-label')) === 'LSL script');
} catch (e) {
  check('the test ran to the end', false, e.message);
}

const errors = log.filter((l) => l.startsWith('pageerror') || l.startsWith('console.error'));
check('no errors in the page', errors.length === 0, errors.slice(0, 3).join(' | '));
await browser.close();
server.close();

const report = [...results, '', ...log].join('\n');
await writeFile(join(outDir, 'page-test.txt'), report);
console.log(results.join('\n'));
const failed = results.filter((r) => r.startsWith('FAIL')).length;
console.log(`\n${results.length - failed} of ${results.length} checks passed`);
process.exit(failed ? 1 : 0);
