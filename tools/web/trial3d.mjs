// The web 3D trial in headless Chromium (docs/DEV.md, "The web 3D trial", WP-05 part 1).
// Serves the build folder on a local port and opens PinglyMotionWeb3D.html once per way of
// drawing (?mode=window: a QOpenGLWindow, ?mode=image: offscreen pictures in a plain widget).
// The trial program writes "TRIAL ..." lines; this waits for "TRIAL result", takes a screenshot
// (<mode>.png and a small <mode>-small.jpg) and writes every console line to <mode>.log.
//
//   node tools/web/trial3d.mjs <build folder> <output folder> [seconds per mode]
//
// Exit code 0: every mode printed "TRIAL result drawn". 1 otherwise.
import { createServer } from 'node:http';
import { readFile, mkdir, writeFile } from 'node:fs/promises';
import { extname, join, normalize, resolve, sep } from 'node:path';
import { chromium } from 'playwright';

const [root, outDir, secondsArg] = process.argv.slice(2);
if (!root || !outDir) {
  console.error('usage: node tools/web/trial3d.mjs <build folder> <output folder> [seconds]');
  process.exit(2);
}
const seconds = Number(secondsArg || 90);
const base = resolve(root);
const types = {
  '.html': 'text/html', '.js': 'text/javascript', '.mjs': 'text/javascript',
  '.wasm': 'application/wasm', '.data': 'application/octet-stream', '.svg': 'image/svg+xml',
};

// only files below the build folder are served
const server = createServer(async (req, res) => {
  const path = normalize(join(base, decodeURIComponent(new URL(req.url, 'http://x').pathname)));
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
await mkdir(outDir, { recursive: true });

const browser = await chromium.launch({
  args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'],
});
const summary = [];
let allDrawn = true;
for (const mode of ['window', 'image']) {
  const url = `http://127.0.0.1:${server.address().port}/PinglyMotionWeb3D.html?mode=${mode}`;
  const lines = [];
  const note = (text) => { lines.push(`${new Date().toISOString()} ${text}`); };
  const page = await browser.newPage({ viewport: { width: 1000, height: 700 } });
  let result = '';
  let aborted = false;
  page.on('console', (msg) => {
    const text = msg.text();
    note(`console.${msg.type()}: ${text}`);
    const found = /TRIAL result (\w+)/.exec(text);
    if (found) result = found[1];
    if (/TRIAL (load|renderer) failed/.test(text)) result = result || 'failed';
    if (/Aborted\(|RuntimeError|abort\(/.test(text)) aborted = true;
  });
  page.on('pageerror', (err) => { note(`pageerror: ${err.message}`); aborted = true; });
  page.on('requestfailed', (req) => note(`requestfailed: ${req.url()} ${req.failure()?.errorText}`));
  note(`open ${url}`);
  await page.goto(url);
  const end = Date.now() + seconds * 1000;
  while (!result && !aborted && Date.now() < end) await page.waitForTimeout(500);
  // a moment more, so the screenshot shows a later frame
  await page.waitForTimeout(3000);
  await page.screenshot({ path: join(outDir, `${mode}.png`) });
  await page.screenshot({ path: join(outDir, `${mode}-small.jpg`), type: 'jpeg', quality: 40 });
  const line = `mode ${mode}: result ${result || 'none'}, aborted ${aborted}`;
  note(line);
  summary.push(line);
  if (result !== 'drawn' || aborted) allDrawn = false;
  await writeFile(join(outDir, `${mode}.log`), lines.join('\n') + '\n');
  console.log(lines.join('\n'));
  await page.close();
}
await writeFile(join(outDir, 'summary.txt'), summary.join('\n') + '\n');
console.log(summary.join('\n'));
await browser.close();
server.close();
process.exit(allDrawn ? 0 : 1);
