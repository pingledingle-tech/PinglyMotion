// GUI test of the moving figures on the front page (docs/preview/preview.js, tools/site/build_preview.py) in headless
// Chromium: the four figures draw and move, the pause button stops and starts them with the right text, they start
// stopped when the system asks for less motion, they stop when scrolled out of sight, both themes and a phone-wide
// window work, every language page loads them, no errors, and nothing is fetched from another site.
//
//   node tools/web/preview/page_test.mjs <docs folder> [output folder]
//
// Exit code 0: every check passed. 1: a check failed. 2: wrong use.
import { mkdir, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { chromium } from 'playwright';
import { serve } from './serve.mjs';

const [docsDir, outDir = 'front-preview'] = process.argv.slice(2);
if (!docsDir) {
  console.error('usage: node page_test.mjs <docs folder> [output folder]');
  process.exit(2);
}
const { server, url } = await serve({ '/': docsDir });
await mkdir(outDir, { recursive: true });

const results = [];
const log = [];
function check(name, ok, detail = '') { results.push(`${ok ? 'PASS' : 'FAIL'} ${name}${detail ? `: ${detail}` : ''}`); }
const browser = await chromium.launch();

async function open(path, opts = {}) {
  const context = await browser.newContext({ viewport: { width: 1280, height: 900 }, ...opts });
  const page = await context.newPage();
  const errors = [];
  const foreign = [];
  page.on('console', (m) => { log.push(`${path} console.${m.type()}: ${m.text()}`); if (m.type() === 'error') errors.push(m.text()); });
  page.on('pageerror', (e) => { log.push(`${path} pageerror: ${e.message}`); errors.push(e.message); });
  page.on('request', (r) => { if (!r.url().startsWith(url)) foreign.push(r.url()); });
  await page.goto(url + '/' + path);
  await page.locator('#moves').scrollIntoViewIfNeeded();
  await page.waitForSelector('#moves[data-ready="true"]', { timeout: 10000 });
  return { context, page, errors, foreign };
}
const frames = (page) => page.$$eval('canvas[data-clip]', (cs) => cs.map((c) => c.getAttribute('data-frame')).join(','));
// how many pixels of the figure colour a canvas holds: a drawn figure, not an empty box
const inked = (page) => page.$$eval('canvas[data-clip]', (cs) => cs.map((c) => {
  const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
  let n = 0;
  for (let i = 0; i < d.length; i += 4) if (d[i + 2] > d[i] + 60) n++;
  return n;
}));

try {
  // ---- English, light, normal motion ----
  {
    const { context, page, errors, foreign } = await open('index.html', { colorScheme: 'light' });
    const ink = await inked(page);
    check('four figures are drawn', ink.length === 4 && ink.every((n) => n > 200), ink.join(','));
    const btn = page.locator('#moves-toggle');
    check('pause button is shown', await btn.isVisible());
    check('button says Pause while moving', (await btn.textContent()) === 'Pause the moves', await btn.textContent());
    const a = await frames(page); await page.waitForTimeout(600); const b = await frames(page);
    check('figures move', a !== b, `${a} -> ${b}`);
    await page.screenshot({ path: join(outDir, 'en-light.png'), clip: await page.locator('#moves').boundingBox() });
    await btn.click();
    check('button says Play after pause', (await btn.textContent()) === 'Play the moves');
    check('section reports stopped', (await page.getAttribute('#moves', 'data-playing')) === 'false');
    const c = await frames(page); await page.waitForTimeout(600); const d = await frames(page);
    check('pause stops the figures', c === d, `${c} -> ${d}`);
    await btn.focus(); await page.keyboard.press('Enter');
    check('Enter on the button plays again', (await btn.textContent()) === 'Pause the moves');
    const e = await frames(page); await page.waitForTimeout(600); const f = await frames(page);
    check('figures move again', e !== f, `${e} -> ${f}`);
    // out of sight: no drawing
    await page.evaluate(() => window.scrollTo(0, document.body.scrollHeight));
    await page.waitForTimeout(400);
    const g = await frames(page); await page.waitForTimeout(600); const h = await frames(page);
    check('figures stop when out of sight', g === h, `${g} -> ${h}`);
    await page.locator('#moves').scrollIntoViewIfNeeded(); await page.waitForTimeout(400);
    const i = await frames(page); await page.waitForTimeout(600); const j = await frames(page);
    check('figures start again when back in sight', i !== j, `${i} -> ${j}`);
    check('no errors (English, light)', errors.length === 0, errors.join(' | '));
    check('nothing fetched from another site', foreign.length === 0, foreign.join(' '));
    await context.close();
  }
  // ---- dark theme with less motion ----
  {
    const { context, page, errors } = await open('index.html', { colorScheme: 'dark', reducedMotion: 'reduce' });
    const btn = page.locator('#moves-toggle');
    check('less motion: starts stopped', (await btn.textContent()) === 'Play the moves');
    const a = await frames(page); await page.waitForTimeout(600); const b = await frames(page);
    check('less motion: figures stand still', a === b, `${a} -> ${b}`);
    const ink = await inked(page);
    check('less motion: still figures are drawn', ink.every((n) => n > 200), ink.join(','));
    await page.screenshot({ path: join(outDir, 'en-dark-reduced.png'), clip: await page.locator('#moves').boundingBox() });
    await btn.click();
    const c = await frames(page); await page.waitForTimeout(600); const d = await frames(page);
    check('less motion: Play still works when asked', c !== d, `${c} -> ${d}`);
    check('no errors (dark, less motion)', errors.length === 0, errors.join(' | '));
    await context.close();
  }
  // ---- phone-wide window ----
  {
    const { context, page, errors } = await open('index.html', { viewport: { width: 375, height: 800 } });
    const wide = await page.evaluate(() => document.documentElement.scrollWidth <= window.innerWidth);
    check('phone width: no sideways scrolling', wide);
    const ink = await inked(page);
    check('phone width: figures are drawn', ink.every((n) => n > 100), ink.join(','));
    await page.screenshot({ path: join(outDir, 'phone.png'), fullPage: false });
    check('no errors (phone)', errors.length === 0, errors.join(' | '));
    await context.close();
  }
  // ---- the other languages ----
  for (const code of ['no', 'de', 'pl', 'nl', 'ja']) {
    const { context, page, errors } = await open(`index.${code}.html`);
    const btn = page.locator('#moves-toggle');
    const pause = await btn.getAttribute('data-pause');
    check(`${code}: figures load and the button has its text`, (await btn.textContent()) === pause && pause.length > 0);
    check(`${code}: no errors`, errors.length === 0, errors.join(' | '));
    await context.close();
  }
  // ---- without JavaScript: text only ----
  {
    const context = await browser.newContext({ javaScriptEnabled: false });
    const page = await context.newPage();
    await page.goto(url + '/index.html');
    check('without JavaScript: the text is there', await page.locator('#moves-h').isVisible());
    check('without JavaScript: no empty figure boxes', !(await page.locator('.moves').isVisible()));
    check('without JavaScript: no dead button', !(await page.locator('#moves-toggle').isVisible()));
    await context.close();
  }
} catch (e) {
  check('test ran to the end', false, e.message);
}

await browser.close();
server.close();
await writeFile(join(outDir, 'results.txt'), results.join('\n') + '\n');
await writeFile(join(outDir, 'console.txt'), log.join('\n') + '\n');
console.log(results.join('\n'));
process.exit(results.some((r) => r.startsWith('FAIL')) ? 1 : 0);
