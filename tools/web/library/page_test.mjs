// GUI test of the website's library page (docs/library.html, WP-18) in headless Chromium: the list loads, search, the
// source and tag filters, "Show more", the moving preview (mouse, click, keyboard), the BVH download, the licence and
// credit on each card, the language switch, the dark theme, reduced motion and a phone-wide window.
//
//   node tools/web/library/page_test.mjs <site folder> [output folder]
//
// The site folder holds library.html, site.css and site.js, and what tools/site/build_library.py --site wrote.
// Exit code 0: every check passed. 1: a check failed. 2: wrong use.
// Licensed under the GNU General Public License version 2 or later.
import { mkdir, writeFile, readFile } from 'node:fs/promises';
import { join } from 'node:path';
import { chromium } from 'playwright';
import { serve } from './serve.mjs';

const [siteDir, outDir = 'library-page'] = process.argv.slice(2);
if (!siteDir) {
  console.error('usage: node page_test.mjs <site folder> [output folder]');
  process.exit(2);
}
const { server, url } = await serve({ '/': siteDir });
await mkdir(outDir, { recursive: true });
const data = JSON.parse(await readFile(join(siteDir, 'library', 'clips.json'), 'utf8'));
const total = data.clips.length;

const results = [];
const log = [];
function check(name, ok, detail = '') { results.push(`${ok ? 'PASS' : 'FAIL'} ${name}${detail ? `: ${detail}` : ''}`); }

const browser = await chromium.launch();
const context = await browser.newContext({ acceptDownloads: true, viewport: { width: 1280, height: 900 } });
const page = await context.newPage();
page.on('console', (m) => { if (m.type() === 'error') log.push(`console.error: ${m.text()}`); });
page.on('pageerror', (e) => log.push(`pageerror: ${e.message}`));

const count = () => page.locator('#count').textContent();
const cards = () => page.locator('#grid > li').count();
async function search(q) { await page.fill('#q', q); await page.waitForTimeout(300); }
// how many pixels of the canvas differ from its top-left corner (the background)
const inked = (loc) => loc.evaluate((c) => {
  const g = c.getContext('2d'), d = g.getImageData(0, 0, c.width, c.height).data;
  let n = 0; for (let i = 0; i < d.length; i += 4) if (Math.abs(d[i] - d[0]) + Math.abs(d[i + 1] - d[1]) + Math.abs(d[i + 2] - d[2]) > 60) n++;
  return n;
});

try {
  await page.goto(`${url}/library.html#en`);
  await page.waitForSelector('body[data-ready="true"]', { timeout: 30000 });
  check('the list loads with every clip', (await count()) === `${total} of ${total} clips`, await count());
  check('the first page shows 48 cards', (await cards()) === 48, String(await cards()));
  check('the list sits in the English text, before its footer',
    await page.evaluate(() => { const b = document.getElementById('browse'); return b.parentElement.id === 'en' && b.nextElementSibling.tagName === 'FOOTER'; }));

  await page.click('#more');
  check('"Show more" adds 48 cards', (await cards()) === 96, String(await cards()));

  const zombies = data.clips.filter((c) => (c.name + ' ' + c.description + ' ' + c.tags.join(' ') + ' ' + c.id).toLowerCase().includes('zombie')).length;
  await search('zombie');
  check('search finds the matching clips', (await count()) === `${zombies} of ${total} clips` && zombies > 0, await count());
  await search('nothing-is-called-this');
  check('a search without hits says so', /No clip matches/.test(await count()), await count());
  check('a search without hits shows no cards and no "Show more"', (await cards()) === 0 && await page.locator('#more').isHidden());
  await search('');

  const cmu = data.clips.filter((c) => c.source === 'cmu').length;
  await page.selectOption('#source', 'cmu');
  await page.waitForTimeout(100);
  check('the source filter keeps one source', (await count()) === `${cmu} of ${total} clips`, await count());
  const sits = data.clips.filter((c) => c.source === 'cmu' && c.tags.includes('sit')).length;
  await page.selectOption('#tag', 'sit');
  await page.waitForTimeout(100);
  check('source and tag filters work together', (await count()) === `${sits} of ${total} clips`, await count());
  await page.selectOption('#source', '');
  await page.selectOption('#tag', '');
  await page.waitForTimeout(100);

  // a Mesh2Motion card and a CMU card: licence, source and credit line
  await search('zombie yell');
  const m2m = page.locator('#grid > li').first();
  check('a Mesh2Motion card shows CC0 and its source', /Licence: CC0 1\.0/.test(await m2m.locator('.lic').first().textContent())
    && (await m2m.locator('.lic a').first().getAttribute('href')).startsWith('https://creativecommons.org/publicdomain/zero/1.0/')
    && /From: Mesh2Motion/.test(await m2m.locator('.lic').nth(1).textContent()));
  await m2m.locator('.credit summary').click();
  check('the credit line opens on the card', /Animation from Mesh2Motion/.test(await m2m.locator('.credit p').textContent())
    && await m2m.locator('.credit p').isVisible());

  // download: the file arrives with its own name and size
  const m2mId = await m2m.getAttribute('data-id');
  const clip = data.clips.find((c) => c.id === m2mId);
  const [dl] = await Promise.all([page.waitForEvent('download'), m2m.locator('.dl a').click()]);
  const saved = join(outDir, dl.suggestedFilename());
  await dl.saveAs(saved);
  const body = await readFile(saved);
  check('Download BVH saves the clip under its file name', dl.suggestedFilename() === clip.file.split('/').pop(), dl.suggestedFilename());
  check('the downloaded file is the whole BVH', body.length === clip.bytes && body.toString('utf8', 0, 9) === 'HIERARCHY', String(body.length));

  await search('slow walk');
  const card = page.locator('#grid > li').first();
  check('a CMU card says there is no formal licence text and names CMU',
    /no formal licence text/.test(await card.locator('.lic').first().textContent()) && /CMU Graphics Lab Motion Capture Database/.test(await card.locator('.lic').nth(1).textContent()));
  await card.locator('.credit summary').click();
  check('the CMU credit line holds its thank-you text', /NSF EIA-0196217/.test(await card.locator('.credit p').textContent()));

  // preview: click plays and keeps playing, a second click stops
  const pv = card.locator('.pv');
  const canvas = card.locator('canvas');
  check('the preview button has a name', /Play or stop the preview of /.test(await pv.getAttribute('aria-label')), await pv.getAttribute('aria-label'));
  await pv.click();
  await page.waitForFunction((el) => el.getAttribute('data-frame') !== null, await pv.elementHandle(), { timeout: 10000 });
  const f1 = await pv.getAttribute('data-frame');
  await page.waitForTimeout(400);
  const f2 = await pv.getAttribute('data-frame');
  check('clicking the preview plays the move', (await pv.getAttribute('aria-pressed')) === 'true' && f1 !== f2, `${f1} -> ${f2}`);
  check('the preview draws a figure', (await inked(canvas)) > 50, String(await inked(canvas)));
  await page.mouse.move(0, 0);
  await page.waitForTimeout(200);
  check('a clicked preview keeps playing when the mouse leaves', (await pv.getAttribute('data-playing')) === 'true');
  await pv.click();
  check('a second click stops it', (await pv.getAttribute('aria-pressed')) === 'false' && (await pv.getAttribute('data-playing')) === 'false');

  // hover plays, leaving stops
  const pv2 = page.locator('#grid > li').nth(1).locator('.pv');
  await pv2.hover();
  await page.waitForTimeout(500);
  check('pointing at a preview plays it', (await pv2.getAttribute('data-playing')) === 'true');
  await page.mouse.move(0, 0);
  await page.waitForTimeout(100);
  check('moving away stops it', (await pv2.getAttribute('data-playing')) === 'false');

  // keyboard: Tab reaches the preview, Space plays it
  await page.focus('#q');
  await page.keyboard.press('Tab'); await page.keyboard.press('Tab'); await page.keyboard.press('Tab');
  const focused = await page.evaluate(() => document.activeElement.className);
  await page.keyboard.press('Space');
  check('Tab reaches the first preview and Space plays it', focused === 'pv' && (await pv.getAttribute('aria-pressed')) === 'true', focused);
  await page.keyboard.press('Space');
  await page.screenshot({ path: join(outDir, 'library-en.png') });
  await search('');

  // language: the labels and the count follow, the list moves into the Norwegian text
  await page.click('.langs a[href="#no"]');
  await page.waitForTimeout(200);
  check('Norwegian labels', (await page.locator('label[for="q"]').textContent()) === 'Søk' && (await count()) === `${total} av ${total} klipp`, await count());
  check('the list moves into the Norwegian text',
    await page.evaluate(() => document.getElementById('browse').parentElement.id === 'no' && document.querySelector('article.on').id === 'no'));
  check('Norwegian card texts', /Last ned BVH/.test(await page.locator('#grid > li .dl a').first().textContent()));
  await page.click('.langs a[href="#ja"]');
  await page.waitForTimeout(200);
  check('Japanese count', (await count()) === `${total}個中${total}個のクリップ`, await count());

  // dark theme
  await page.click('[data-theme-choice="dark"]');
  await page.waitForTimeout(100);
  check('the dark theme switches the page', await page.evaluate(() => document.documentElement.getAttribute('data-theme') === 'dark'));
  await page.screenshot({ path: join(outDir, 'library-ja-dark.png') });

  // phone-wide window: nothing wider than the screen
  const phone = await browser.newPage({ viewport: { width: 360, height: 760 } });
  phone.on('pageerror', (e) => log.push(`pageerror (phone): ${e.message}`));
  await phone.goto(`${url}/library.html#en`);
  await phone.waitForSelector('body[data-ready="true"]');
  const wide = await phone.evaluate(() => document.documentElement.scrollWidth - window.innerWidth);
  check('a phone-wide window needs no sideways scrolling', wide <= 0, String(wide));
  await phone.screenshot({ path: join(outDir, 'library-phone.png'), fullPage: false });
  await phone.close();

  // reduced motion: pointing does not play, a click still does
  const calm = await browser.newContext({ reducedMotion: 'reduce', viewport: { width: 1280, height: 900 } });
  const cp = await calm.newPage();
  await cp.goto(`${url}/library.html#en`);
  await cp.waitForSelector('body[data-ready="true"]');
  const c1 = cp.locator('#grid > li').first().locator('.pv');
  await c1.hover();
  await cp.waitForTimeout(400);
  const hovered = await c1.getAttribute('data-playing');
  await c1.click();
  await cp.waitForTimeout(400);
  check('with reduced motion, pointing does not play but a click does', hovered !== 'true' && (await c1.getAttribute('data-playing')) === 'true', String(hovered));
  await calm.close();

  check('no page errors', log.length === 0, log.join(' | '));
} catch (e) {
  check('the test ran to the end', false, e.message);
}

await browser.close();
server.close();
await writeFile(join(outDir, 'results.txt'), results.join('\n') + '\n' + log.join('\n') + '\n');
console.log(results.join('\n'));
const failed = results.filter((r) => r.startsWith('FAIL')).length;
console.log(failed ? `${failed} of ${results.length} checks failed` : `All ${results.length} checks passed`);
process.exit(failed ? 1 : 0);
