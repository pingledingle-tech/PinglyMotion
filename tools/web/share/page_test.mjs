// GUI test of the share page (docs/share.html and docs/sharelink/, WP-25) in headless Chromium: a .dingle and a .bvh file become a link,
// the link plays the same motion (the frames move, Pause stops them, the time slider moves the figure), the
// download gives back the animation, a damaged, foreign or oversized link gives a plain message and no figure,
// keyboard use, both themes, a phone-wide window, less motion starts stopped, no JavaScript shows a note, no
// errors, and nothing is fetched from another site and nothing goes over the network after the page loaded.
//
//   node tools/web/share/page_test.mjs <repository folder> [output folder]
//
// Exit code 0: every check passed. 1: a check failed. 2: wrong use.
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { chromium } from 'playwright';
import { serve } from './serve.mjs';

const [repo, outDir = 'share-page'] = process.argv.slice(2);
if (!repo) {
  console.error('usage: node page_test.mjs <repository folder> [output folder]');
  process.exit(2);
}
const { server, url } = await serve({ '/': join(repo, 'docs') });
await mkdir(outDir, { recursive: true });

const results = [];
const log = [];
function check(name, ok, detail = '') { results.push(`${ok ? 'PASS' : 'FAIL'} ${name}${detail ? `: ${detail}` : ''}`); }
const browser = await chromium.launch();

async function open(hash = '', opts = {}) {
  const context = await browser.newContext({ viewport: { width: 1280, height: 900 }, acceptDownloads: true, ...opts });
  const page = await context.newPage();
  const errors = [];
  const foreign = [];
  const late = [];
  let loaded = false;
  page.on('console', (m) => { log.push(`console.${m.type()}: ${m.text()}`); if (m.type() === 'error') errors.push(m.text()); });
  page.on('pageerror', (e) => { log.push(`pageerror: ${e.message}`); errors.push(e.message); });
  page.on('request', (r) => {
    if (!r.url().startsWith(url)) foreign.push(r.url());
    if (loaded && !r.url().startsWith('blob:')) late.push(r.url());
  });
  await page.goto(`${url}/share.html${hash}`);
  await page.waitForSelector('#share[data-js="true"]', { timeout: 10000 });
  await page.waitForLoadState('networkidle');
  loaded = true;
  return { context, page, errors, foreign, late };
}
const frameOf = (page) => page.getAttribute('#figure', 'data-frame');
const inked = (page) => page.$eval('#figure', (c) => {
  const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
  let n = 0;
  for (let i = 0; i < d.length; i += 4) if (d[i + 3] > 0 && d[i + 2] > d[i] + 60) n++;
  return n;
});

async function makeLink(page, file) {
  await page.setInputFiles('#file', file);
  await page.waitForSelector('#link-out[data-ready="true"]', { timeout: 10000 });
  return page.inputValue('#link');
}

try {
  let dingleLink = '';
  let bvhLink = '';
  // ---- make links, light theme
  {
    const { context, page, errors, foreign, late } = await open('', { colorScheme: 'light' });
    check('empty page shows no figure', await page.isHidden('#viewer'));
    check('empty page shows no message', await page.isHidden('#message'));
    dingleLink = await makeLink(page, join(repo, 'examples', 'wave.dingle'));
    check('a .dingle file becomes a link', /\/share\.html#a1\.[A-Za-z0-9_-]+$/.test(dingleLink), dingleLink.slice(0, 80));
    check('the link length is shown', /^The link is [\d,]+ characters long\.$/.test(await page.textContent('#link-length')), await page.textContent('#link-length'));
    check('the file name is not in the link', !/wave/i.test(dingleLink));
    bvhLink = await makeLink(page, join(repo, 'library', 'mesh2motion', 'm2m_angry.bvh'));
    check('a .bvh file becomes a link', /#a1\.[A-Za-z0-9_-]+$/.test(bvhLink));
    check('a long link gets a warning', !(await page.isHidden('#link-warn')) && /too long/.test(await page.textContent('#link-warn')),
      `${bvhLink.length} chars`);
    // a file that is not an animation
    const junk = join(outDir, 'not-an-animation.bvh');
    await writeFile(junk, 'hello');
    await page.setInputFiles('#file', junk);
    await page.waitForSelector('#make-message:not([hidden])');
    check('a file that is not an animation gives a plain message', /Only \.dingle and \.bvh/.test(await page.textContent('#make-message')));
    check('and no link', await page.isHidden('#link-out'));
    await context.grantPermissions(['clipboard-read', 'clipboard-write']);
    await makeLink(page, join(repo, 'examples', 'wave.dingle'));
    await page.click('#copy');
    check('Copy link copies the link', (await page.evaluate(() => navigator.clipboard.readText())) === dingleLink);
    check('Copy says so', (await page.textContent('#copy-note')) === 'Copied.');
    // Open the link plays it on the same page
    await page.click('#open-link');
    await page.waitForSelector('#viewer[data-ready="true"]');
    check('Open the link plays the animation', (await page.getAttribute('#share', 'data-state')) === 'playing');
    check('no errors while making links', errors.length === 0, errors.join(' | '));
    check('nothing fetched from another site (making links)', foreign.length === 0, foreign.join(' '));
    check('nothing sent over the network after the page loaded (making links)', late.length === 0, late.join(' '));
    await page.screenshot({ path: join(outDir, 'make-light.png'), fullPage: true });
    await context.close();
  }

  // ---- the .dingle link plays
  {
    const hash = dingleLink.slice(dingleLink.indexOf('#'));
    const { context, page, errors, foreign, late } = await open(hash, { colorScheme: 'light' });
    await page.waitForSelector('#viewer[data-ready="true"]');
    check('the figure is drawn', (await inked(page)) > 150, String(await inked(page)));
    check('the info line names the animation', /frames, [\d.]+ seconds, \d+ joints \(\.dingle\)\./.test(await page.textContent('#info')), await page.textContent('#info'));
    const a = await frameOf(page); await page.waitForTimeout(500); const b = await frameOf(page);
    check('the figure moves', a !== b, `${a} -> ${b}`);
    check('button says Pause while playing', (await page.textContent('#play')) === 'Pause');
    await page.click('#play');
    check('button says Play after Pause', (await page.textContent('#play')) === 'Play');
    const c = await frameOf(page); await page.waitForTimeout(400); const d = await frameOf(page);
    check('Pause stops the figure', c === d, `${c} -> ${d}`);
    await page.focus('#time'); await page.keyboard.press('End');
    const max = await page.getAttribute('#time', 'max');
    check('the time slider goes to the end with the keyboard', (await frameOf(page)) === max, `${await frameOf(page)} / ${max}`);
    await page.keyboard.press('Home');
    check('and back to the start', (await frameOf(page)) === '0');
    const before = await page.$eval('#figure', (cv) => cv.toDataURL());
    await page.focus('#turn-right'); await page.keyboard.press('Enter');
    check('Turn right with the keyboard turns the figure', before !== await page.$eval('#figure', (cv) => cv.toDataURL()));
    await page.focus('#play'); await page.keyboard.press('Space');
    check('Space on Play plays again', (await page.textContent('#play')) === 'Pause');
    const [dl] = await Promise.all([page.waitForEvent('download'), page.click('#download')]);
    const got = await readFile(await dl.path(), 'utf8');
    const doc = JSON.parse(got);
    check('download gives a .dingle file', dl.suggestedFilename() === 'shared-animation.dingle' && doc.format === 'dingle', dl.suggestedFilename());
    const orig = JSON.parse(await readFile(join(repo, 'examples', 'wave.dingle'), 'utf8'));
    check('the downloaded file has the same frames and keys', doc.timing.frames === orig.timing.frames && doc.tracks.length === orig.tracks.length
      && doc.tracks.every((t, i) => (t.rotation || []).length === (orig.tracks[i].rotation || []).length));
    check('no props, camera, extensions or program version in it', !('props' in doc) && !('camera' in doc) && !('extensions' in doc) && !('generator' in doc));
    check('no errors (.dingle link)', errors.length === 0, errors.join(' | '));
    check('nothing fetched from another site (.dingle link)', foreign.length === 0, foreign.join(' '));
    check('nothing sent over the network after the page loaded (.dingle link)', late.length === 0, late.join(' '));
    await page.screenshot({ path: join(outDir, 'dingle-light.png'), fullPage: true });
    await context.close();
  }

  // ---- the .bvh link plays, dark theme
  {
    const hash = bvhLink.slice(bvhLink.indexOf('#'));
    const { context, page, errors } = await open(hash, { colorScheme: 'dark' });
    await page.waitForSelector('#viewer[data-ready="true"]');
    check('BVH link: the figure is drawn (dark)', (await inked(page)) > 150, String(await inked(page)));
    const src = await readFile(join(repo, 'library', 'mesh2motion', 'm2m_angry.bvh'), 'utf8');
    const frames = Number(/Frames:\s*(\d+)/.exec(src)[1]);
    check('BVH link: the same number of frames', (await page.textContent('#info')).startsWith(`${frames} frames`), await page.textContent('#info'));
    const a = await frameOf(page); await page.waitForTimeout(500); const b = await frameOf(page);
    check('BVH link: the figure moves', a !== b, `${a} -> ${b}`);
    const [dl] = await Promise.all([page.waitForEvent('download'), page.click('#download')]);
    const got = await readFile(await dl.path(), 'utf8');
    check('BVH link: download gives a BVH file with all frames', dl.suggestedFilename() === 'shared-animation.bvh'
      && got.startsWith('HIERARCHY') && new RegExp(`Frames: ${frames}\\n`).test(got));
    // the first frame's numbers are within 0.005 of the original
    const nums = (t) => t.split(/Frame Time:\s*\S+\s*/)[1].trim().split(/\s+/).slice(0, 60).map(Number);
    const o = nums(src), g = nums(got);
    check('BVH link: the motion matches the file (rounded to 0.01)', o.length === g.length && o.every((v, i) => Math.abs(v - g[i]) <= 0.0051));
    check('no errors (BVH link, dark)', errors.length === 0, errors.join(' | '));
    await page.screenshot({ path: join(outDir, 'bvh-dark.png'), fullPage: true });
    await context.close();
  }

  // ---- phone width, less motion
  {
    const hash = dingleLink.slice(dingleLink.indexOf('#'));
    const { context, page, errors } = await open(hash, { viewport: { width: 375, height: 800 }, reducedMotion: 'reduce' });
    await page.waitForSelector('#viewer[data-ready="true"]');
    check('less motion: starts stopped', (await page.textContent('#play')) === 'Play' && (await page.getAttribute('#viewer', 'data-playing')) === 'false');
    check('less motion: the first pose is still drawn', (await inked(page)) > 100);
    const wide = await page.evaluate(() => document.documentElement.scrollWidth);
    check('phone width: no sideways scrolling', wide <= 375, String(wide));
    check('no errors (phone)', errors.length === 0, errors.join(' | '));
    await page.screenshot({ path: join(outDir, 'phone.png'), fullPage: true });
    await context.close();
  }

  // ---- bad links
  {
    const data = dingleLink.slice(dingleLink.indexOf('#a1.') + 4);
    const cases = [
      ['a cut-off link', `#a1.${data.slice(0, Math.floor(data.length / 2))}`, /damaged or cut off/],
      ['a link with wrong characters', '#a1.abc$%def', /damaged/],
      ['a link of another kind', '#hello', /does not hold an animation/],
      ['an oversized link', `#a1.${'A'.repeat(1000001)}`, /too long/],
    ];
    for (const [name, hash, want] of cases) {
      const { context, page, errors } = await open(hash);
      await page.waitForFunction(() => document.getElementById('share').getAttribute('data-state') === 'error', null, { timeout: 10000 });
      const msg = await page.textContent('#message');
      check(`${name}: a plain message`, want.test(msg), msg);
      check(`${name}: no figure`, await page.isHidden('#viewer'));
      check(`${name}: no errors`, errors.length === 0, errors.join(' | '));
      await context.close();
    }
    // a link that unpacks to far more than the limit (a "zip bomb"): refused while unpacking
    const { context, page, errors } = await open();
    const bomb = await page.evaluate(async () => {
      const m = await import('./sharelink/share.js');
      const big = new Uint8Array(17 * 1024 * 1024).fill(32);
      const s = new Blob([big]).stream().pipeThrough(new CompressionStream('deflate'));
      const bytes = new Uint8Array(await new Response(s).arrayBuffer());
      let bin = ''; for (let i = 0; i < bytes.length; i += 0x8000) bin += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
      return m.PREFIX + btoa(bin).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
    });
    await page.evaluate((h) => { location.hash = h; }, bomb);
    await page.waitForFunction(() => document.getElementById('share').getAttribute('data-state') === 'error', null, { timeout: 15000 });
    check('a link that unpacks too big is refused', /too big/.test(await page.textContent('#message')), await page.textContent('#message'));
    check('no errors (too big)', errors.length === 0, errors.join(' | '));
    // a joint name with HTML in it is only text
    const html = await page.evaluate(async () => {
      const m = await import('./sharelink/share.js');
      const bvh = 'HIERARCHY\nROOT <img/src=x/onerror=alert(1)>\n{\nOFFSET 0 0 0\nCHANNELS 3 Xrotation Yrotation Zrotation\nEnd Site\n{\nOFFSET 0 1 0\n}\n}\nMOTION\nFrames: 2\nFrame Time: 0.1\n0 0 0\n10 0 0\n';
      return m.PREFIX + await m.pack(bvh);
    });
    await page.evaluate((h) => { location.hash = h; }, html);
    await page.waitForSelector('#viewer[data-ready="true"]');
    check('HTML in a joint name never becomes a page element', (await page.$$('main img')).length === 0);
    await context.close();
  }

  // ---- no JavaScript
  {
    const context = await browser.newContext({ javaScriptEnabled: false });
    const page = await context.newPage();
    await page.goto(`${url}/share.html`);
    check('without JavaScript a note says the page needs it', /needs JavaScript/.test(await page.textContent('body')));
    check('without JavaScript the viewer stays hidden', await page.isHidden('#viewer'));
    await context.close();
  }
} catch (e) {
  check('the test ran to the end', false, e.stack || String(e));
}

await browser.close();
server.close();
await writeFile(join(outDir, 'results.txt'), results.join('\n') + '\n');
await writeFile(join(outDir, 'console.txt'), log.join('\n') + '\n');
console.log(results.join('\n'));
const failed = results.filter((r) => r.startsWith('FAIL')).length;
console.log(`SHARE ${failed ? 'FAIL' : 'PASS'}: ${results.length - failed} of ${results.length} checks passed`);
process.exit(failed ? 1 : 0);
