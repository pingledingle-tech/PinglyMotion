// GUI test of the moving figures on the About page (docs/about.html since the shorter front page of 6 Dec 2026; docs/preview/preview.js, tools/site/build_preview.py) in headless
// Chromium: the four figures draw and move, the pause button stops and starts them with the right text, they start
// stopped when the system asks for less motion, they stop when scrolled out of sight, both themes and a phone-wide
// window work, every language page loads them, no errors, and nothing is fetched from another site.
// It also tests the full-screen scenes at the top (design 13, docs/site.js): their figures draw and move, one button
// pauses and plays them, less motion starts them still, and no figure covers a button on a wide or a phone-wide window.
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
    const { context, page, errors, foreign } = await open('about.html', { colorScheme: 'light' });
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
    const { context, page, errors } = await open('about.html', { colorScheme: 'dark', reducedMotion: 'reduce' });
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
    const { context, page, errors } = await open('about.html', { viewport: { width: 375, height: 800 } });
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
    const { context, page, errors } = await open(`about.${code}.html`);
    const btn = page.locator('#moves-toggle');
    const pause = await btn.getAttribute('data-pause');
    check(`${code}: figures load and the button has its text`, (await btn.textContent()) === pause && pause.length > 0);
    check(`${code}: no errors`, errors.length === 0, errors.join(' | '));
    await context.close();
  }
  // ---- the full-screen scenes at the top (design 13) ----
  {
    const sceneFrames = (page) => page.$$eval('canvas[data-fig]', (cs) => cs.map((c) => c.getAttribute('data-frame') || '0').join(','));
    const sceneInk = (page) => page.$eval('#top canvas[data-fig]', (c) => {
      const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
      let n = 0;
      for (let i = 3; i < d.length; i += 4) if (d[i] > 128) n++;
      return n;
    });
    // no figure box overlaps a button or link of its own scene
    const overlaps = (page) => page.$$eval('.scene', (ss) => {
      const bad = [];
      for (const s of ss) {
        for (const f of s.querySelectorAll('.scene-fig')) {
          const a = f.getBoundingClientRect();
          for (const b of s.querySelectorAll('.scene-txt a, .scene-txt h1, .scene-txt h2')) {
            const r = b.getBoundingClientRect();
            if (a.left < r.right && r.left < a.right && a.top < r.bottom && r.top < a.bottom) bad.push(`${s.className}: ${b.textContent.trim()}`);
          }
        }
      }
      return bad;
    });
    for (const [label, opts] of [['wide', {}], ['phone', { viewport: { width: 375, height: 800 } }], ['tablet', { viewport: { width: 820, height: 1180 } }]]) {
      const context = await browser.newContext({ viewport: { width: 1280, height: 900 }, ...opts });
      const page = await context.newPage();
      const errors = [];
      page.on('pageerror', (e) => errors.push(e.message));
      await page.goto(url + '/index.html');
      await page.waitForTimeout(300);
      const bad = await overlaps(page);
      check(`scenes (${label}): no figure covers a headline or button`, bad.length === 0, bad.join(' | '));
      const wide = await page.evaluate(() => document.documentElement.scrollWidth <= window.innerWidth);
      check(`scenes (${label}): no sideways scrolling`, wide);
      check(`scenes (${label}): no errors`, errors.length === 0, errors.join(' | '));
      if (label === 'phone') await page.screenshot({ path: join(outDir, 'scenes-phone.png') });
      await context.close();
    }
    const context = await browser.newContext({ viewport: { width: 1280, height: 900 } });
    const page = await context.newPage();
    await page.goto(url + '/index.html');
    await page.waitForTimeout(300);
    const btn = page.locator('#scene-toggle');
    check('scenes: the figure at the top is drawn', (await sceneInk(page)) > 200, String(await sceneInk(page)));
    check('scenes: pause button is shown', await btn.isVisible());
    check('scenes: button says Pause while moving', (await btn.textContent()) === 'Pause the figures', await btn.textContent());
    let a = await sceneFrames(page); await page.waitForTimeout(500); let b = await sceneFrames(page);
    check('scenes: figures move', a !== b, `${a} -> ${b}`);
    await page.screenshot({ path: join(outDir, 'scenes-top.png') });
    await btn.click();
    check('scenes: button says Play after pause', (await btn.textContent()) === 'Play the figures');
    check('scenes: journey reports stopped', (await page.getAttribute('#journey', 'data-playing')) === 'false');
    await page.waitForTimeout(100);
    a = await sceneFrames(page); await page.waitForTimeout(500); b = await sceneFrames(page);
    check('scenes: pause stops the figures', a === b, `${a} -> ${b}`);
    await btn.focus(); await page.keyboard.press('Enter');
    a = await sceneFrames(page); await page.waitForTimeout(500); b = await sceneFrames(page);
    check('scenes: Enter plays them again', a !== b && (await btn.textContent()) === 'Pause the figures', `${a} -> ${b}`);
    await context.close();
    const still = await browser.newContext({ viewport: { width: 1280, height: 900 }, reducedMotion: 'reduce', colorScheme: 'dark' });
    const sp = await still.newPage();
    await sp.goto(url + '/index.html');
    await sp.waitForTimeout(300);
    check('scenes, less motion: starts stopped', (await sp.locator('#scene-toggle').textContent()) === 'Play the figures');
    a = await sceneFrames(sp); await sp.waitForTimeout(500); b = await sceneFrames(sp);
    check('scenes, less motion: figures stand still', a === b, `${a} -> ${b}`);
    check('scenes, less motion: the still figure is drawn', (await sceneInk(sp)) > 200);
    await still.close();
  }
  // ---- the shorter, dark front page (design C, 6 Dec 2026) ----
  {
    const context = await browser.newContext({ viewport: { width: 1280, height: 900 }, colorScheme: 'light' });
    const page = await context.newPage();
    const errors = [];
    page.on('pageerror', (e) => errors.push(e.message));
    await page.goto(url + '/index.html');
    const bg = await page.evaluate(() => getComputedStyle(document.body).backgroundColor);
    check('front page: dark also when the system asks for light', bg === 'rgb(30, 31, 34)', bg);
    const height = await page.evaluate(() => document.documentElement.scrollHeight);
    check('front page: about half as long as before (under 7.5 screens)', height < 900 * 7.5, String(height));
    check('front page: the word list is folded', !(await page.locator('#words .facts').isVisible()));
    await page.locator('#words summary').click();
    check('front page: the word list opens on a click', await page.locator('#words .facts').isVisible());
    check('front page: no errors', errors.length === 0, errors.join(' | '));
    await page.screenshot({ path: join(outDir, 'front-full.png'), fullPage: true });
    const about = await context.newPage();
    await about.goto(url + '/about.html');
    const abg = await about.evaluate(() => getComputedStyle(document.body).backgroundColor);
    check('About page: follows the light theme', abg === 'rgb(243, 244, 246)', abg);
    await context.close();
  }
  // ---- without JavaScript: text only ----
  {
    const context = await browser.newContext({ javaScriptEnabled: false });
    const page = await context.newPage();
    await page.goto(url + '/about.html');
    check('without JavaScript: the text is there', await page.locator('#moves-h').isVisible());
    check('without JavaScript: no empty figure boxes', !(await page.locator('.moves').isVisible()));
    check('without JavaScript: no dead button', !(await page.locator('#moves-toggle').isVisible()));
    await page.goto(url + '/index.html');
    check('without JavaScript: the scenes show their text', await page.locator('#top-h').isVisible());
    check('without JavaScript: no dead scene button', !(await page.locator('#scene-toggle').isVisible()));
    check('without JavaScript: no empty figure boxes', !(await page.locator('.scene-fig').first().isVisible()));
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
