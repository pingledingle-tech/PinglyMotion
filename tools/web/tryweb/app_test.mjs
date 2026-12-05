// Browser test of "PinglyMotion in the browser" as the website publishes it (tools/site/build_tryweb.py,
// docs/tryweb/). Serves a folder with app/ (the page with the program) and missing/ (the page used when the
// web build failed) and checks in headless Chromium:
//   - the program starts on our page, in the language asked for (?lang=no), and the loading panel goes away
//   - every request the page makes goes to the same website: nothing leaves for another address
//   - the Content-Security-Policy blocks nothing the program needs (no violation is reported)
//   - the page without the program speaks the browser's language and links to the download and the mockup
//
//   node tools/web/tryweb/app_test.mjs <site folder with app/ and missing/> <output folder> [seconds]
//
// Writes app.log, summary.txt and screenshots. Exit code 0 when every check passed, 1 otherwise.
import { createServer } from 'node:http';
import { readFile, mkdir, writeFile } from 'node:fs/promises';
import { extname, join, normalize, resolve, sep } from 'node:path';
import { chromium } from 'playwright';

const [root, outDir, secondsArg] = process.argv.slice(2);
if (!root || !outDir) {
  console.error('usage: node tools/web/tryweb/app_test.mjs <site folder> <output folder> [seconds]');
  process.exit(2);
}
const seconds = Number(secondsArg || 120);
const base = resolve(root);
const types = {
  '.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css',
  '.wasm': 'application/wasm', '.data': 'application/octet-stream', '.svg': 'image/svg+xml',
};

// only files below the site folder; a folder gives its index.html, as GitHub Pages does
const server = createServer(async (req, res) => {
  let rel = decodeURIComponent(new URL(req.url, 'http://x').pathname);
  if (rel.endsWith('/')) rel += 'index.html';
  const path = normalize(join(base, rel));
  if (path !== base && !path.startsWith(base + sep)) { res.writeHead(403); res.end(); return; }
  try {
    const body = await readFile(path);
    res.writeHead(200, { 'Content-Type': types[extname(path)] || 'application/octet-stream' });
    res.end(body);
  } catch {
    res.writeHead(404); res.end();
  }
});
await new Promise((ok) => server.listen(0, '127.0.0.1', ok));
const origin = `http://127.0.0.1:${server.address().port}`;

await mkdir(outDir, { recursive: true });
const lines = [];
const note = (text) => { lines.push(`${new Date().toISOString()} ${text}`); console.log(text); };
const results = [];
const check = (name, ok, detail = '') => {
  results.push(`${ok ? 'PASS' : 'FAIL'} ${name}${detail ? ` (${detail})` : ''}`);
  note(results[results.length - 1]);
};

const browser = await chromium.launch({
  args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'],
});

async function openPage(path, locale) {
  const context = await browser.newContext({ viewport: { width: 1600, height: 1000 }, locale });
  // Content-Security-Policy violations, reported by the page itself
  await context.addInitScript(() => {
    window.__csp = [];
    document.addEventListener('securitypolicyviolation', (e) => {
      window.__csp.push(`${e.violatedDirective} ${e.blockedURI}`);
    });
  });
  const page = await context.newPage();
  const state = { requests: [], started: false, aborted: false };
  page.on('request', (req) => state.requests.push(req.url()));
  page.on('console', (msg) => {
    const text = msg.text();
    note(`console.${msg.type()}: ${text}`);
    if (/PinglyMotion \d/.test(text)) state.started = true;
    if (/Aborted\(|RuntimeError|abort\(/.test(text)) state.aborted = true;
  });
  page.on('pageerror', (err) => { note(`pageerror: ${err.message}`); state.aborted = true; });
  note(`open ${origin}${path} (${locale})`);
  await page.goto(origin + path);
  return { context, page, state };
}

const foreign = (urls) => urls.filter((u) => !u.startsWith(origin + '/') && !u.startsWith('blob:') && !u.startsWith('data:'));

// 1. the program on our page, in Norwegian
{
  const { context, page, state } = await openPage('/app/?lang=no', 'en-US');
  check('page language is the one asked for', await page.evaluate(() => document.documentElement.lang) === 'no');
  check('page title in that language', (await page.title()) === 'PinglyMotion i nettleseren', await page.title());
  check('loading text in that language',
    /Laster PinglyMotion/.test(await page.textContent('#status')));
  const end = Date.now() + seconds * 1000;
  while (!state.started && !state.aborted && Date.now() < end) await page.waitForTimeout(500);
  check('program starts on the page', state.started && !state.aborted);
  if (state.started) await page.waitForTimeout(15000);
  check('loading panel is gone after the start', await page.evaluate(() => document.getElementById('loading').hidden));
  check('error panel stays hidden', await page.evaluate(() => document.getElementById('failed').hidden));
  const csp = await page.evaluate(() => window.__csp);
  check('Content-Security-Policy blocked nothing', csp.length === 0, csp.join('; '));
  const away = foreign(state.requests);
  check('every request stays on this website', away.length === 0, away.join(' '));
  check('the program files came from this website',
    ['PinglyMotion.wasm', 'PinglyMotion.data', 'PinglyMotion.js', 'qtloader.js'].every((n) => state.requests.some((u) => u.endsWith('/app/' + n))));
  await page.screenshot({ path: join(outDir, 'app.png') });
  await page.screenshot({ path: join(outDir, 'app-small.jpg'), type: 'jpeg', quality: 40 });
  await context.close();
}

// 2. the page without the program (failed web build): the browser's language, links that work
{
  const { context, page, state } = await openPage('/missing/?lang=xx', 'ja-JP');
  check('missing page falls back to the browser language', await page.evaluate(() => document.documentElement.lang) === 'ja');
  check('missing page explains in that language', /作り直している/.test(await page.textContent('#missing')));
  const links = await page.$$eval('#missing a', (as) => as.map((a) => a.getAttribute('href')));
  check('missing page links to download, mockup and home',
    links.includes('../download.html#ja') && links.includes('../mockup/') && links.includes('../index.ja.html'), links.join(' '));
  const csp = await page.evaluate(() => window.__csp);
  check('missing page: Content-Security-Policy blocked nothing', csp.length === 0, csp.join('; '));
  check('missing page: every request stays on this website', foreign(state.requests).length === 0);
  await page.screenshot({ path: join(outDir, 'missing-small.jpg'), type: 'jpeg', quality: 40 });
  await context.close();
}

await writeFile(join(outDir, 'app.log'), lines.join('\n') + '\n');
await writeFile(join(outDir, 'summary.txt'), results.join('\n') + '\n');
await browser.close();
server.close();
process.exit(results.every((r) => r.startsWith('PASS')) ? 0 : 1);
