// Files in and out of the browser (WP-05 part 3, src/webfiles.h; docs/DEV.md, "The web trial build").
// Serves the build folder, opens PinglyMotion.html in headless Chromium and goes through the File
// menu with the mouse, as a person would:
//   1. File > Open...           the browser's file picker gets examples/jump.dingle
//   2. File > Save as...        the browser downloads jump.dingle (checked: a .dingle file)
//   3. File > Export for Second Life (.anim)...   OK in the export box; the browser downloads
//                                jump.anim (checked: a Second Life .anim, version 1.0)
//   4. File > Import Second Life .anim...         the picker gets that downloaded .anim back
//
// Chromium has the File System Access API (showOpenFilePicker), which Qt prefers and which a test
// cannot answer; the page is started without it, so Qt takes the other way every browser has, a
// file <input> and a download link, which Playwright sees as "filechooser" and "download".
//
//   node tools/web/files.mjs <build folder with PinglyMotion.html> <output folder> <examples folder> [page]
//
// [page] is the page to open in that folder (default PinglyMotion.html, Qt's own page); the website's
// page "PinglyMotion in the browser" is tested with index.html (tools/site/build_tryweb.py).
//
// Writes files.log, a screenshot after each step (step<N>.png, step<N>-small.jpg) and summary.txt.
// Exit code 0 when every step worked, 1 otherwise.
import { createServer } from 'node:http';
import { readFile, mkdir, writeFile } from 'node:fs/promises';
import { extname, join, normalize, resolve, sep } from 'node:path';
import { chromium } from 'playwright';

const [root, outDir, examplesArg, pageArg] = process.argv.slice(2);
if (!root || !outDir || !examplesArg) {
  console.error('usage: node tools/web/files.mjs <build folder> <output folder> <examples folder>');
  process.exit(2);
}
const base = resolve(root);
const examples = resolve(examplesArg);
const types = {
  '.html': 'text/html', '.js': 'text/javascript', '.mjs': 'text/javascript', '.css': 'text/css',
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
const pageName = pageArg && /^[\w.-]+\.html$/.test(pageArg) ? pageArg : 'PinglyMotion.html';
const url = `http://127.0.0.1:${server.address().port}/${pageName}`;

await mkdir(outDir, { recursive: true });
const lines = [];
const note = (text) => { lines.push(`${new Date().toISOString()} ${text}`); console.log(text); };
const consoleLines = [];
const browser = await chromium.launch({
  args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'],
});
const context = await browser.newContext({ viewport: { width: 1600, height: 1000 }, acceptDownloads: true });
// without the File System Access API Qt uses a file <input> and a download link (see the top)
await context.addInitScript(() => {
  delete window.showOpenFilePicker;
  delete window.showSaveFilePicker;
  delete window.showDirectoryPicker;
});
const page = await context.newPage();
let started = false;
let aborted = false;
page.on('console', (msg) => {
  const text = msg.text();
  consoleLines.push(text);
  note(`console.${msg.type()}: ${text}`);
  if (/PinglyMotion \d/.test(text)) started = true;
  if (/Aborted\(|RuntimeError|abort\(/.test(text)) aborted = true;
});
page.on('pageerror', (err) => { note(`pageerror: ${err.message}`); aborted = true; });

const results = [];
const step = async (n, name, run) => {
  let ok = false;
  try {
    ok = await run();
  } catch (err) {
    note(`step ${n} (${name}): ${err.message}`);
  }
  results.push(`${ok ? 'PASS' : 'FAIL'} step ${n}: ${name}`);
  note(`${ok ? 'PASS' : 'FAIL'} step ${n}: ${name}`);
  await page.screenshot({ path: join(outDir, `step${n}.png`) });
  await page.screenshot({ path: join(outDir, `step${n}-small.jpg`), type: 'jpeg', quality: 40 });
  return ok;
};
// waits until a console line matches (lines that came before the start index do not count)
const waitForConsole = async (pattern, from, ms) => {
  const end = Date.now() + ms;
  while (Date.now() < end) {
    if (consoleLines.slice(from).some((l) => pattern.test(l))) return true;
    await page.waitForTimeout(250);
  }
  return false;
};
// File menu entries, at 1600x1000 (the menu as drawn by the program; see web-smoke/menu-small.jpg)
const menu = { file: [23, 11], open: [62, 64], importAnim: [140, 118], saveAs: [72, 228], exportAnim: [160, 282] };
const fileMenu = async (entry) => {
  await page.mouse.click(...menu.file);
  await page.waitForTimeout(1200);
  await page.mouse.click(...menu[entry]);
};
const pick = async (entry, file) => {
  const chooser = page.waitForEvent('filechooser', { timeout: 20000 });
  await fileMenu(entry);
  const picker = await chooser;
  await picker.setFiles(file);
  note(`file picker got ${file}`);
};

note(`open ${url}`);
await page.goto(url);
const end = Date.now() + 120000;
while (!started && !aborted && Date.now() < end) await page.waitForTimeout(500);
note(`started: ${started}, aborted: ${aborted}`);
if (started && !aborted) {
  await page.waitForTimeout(15000);
  // the first-start dialog (Make your first animation) is modal: close it first
  await page.keyboard.press('Escape');
  await page.waitForTimeout(1500);
  await page.mouse.click(800, 600);
  await page.waitForTimeout(500);

  const opened = await step(1, 'File > Open... uploads jump.dingle', async () => {
    const from = consoleLines.length;
    await pick('open', join(examples, 'jump.dingle'));
    return await waitForConsole(/Web upload: jump\.dingle \(\d+ bytes\)/, from, 20000);
  });

  if (opened) {
    await page.waitForTimeout(3000);
    await step(2, 'File > Save as... downloads a .dingle file', async () => {
      const download = page.waitForEvent('download', { timeout: 20000 });
      await fileMenu('saveAs');
      const got = await download;
      const path = join(outDir, 'saved-' + got.suggestedFilename());
      await got.saveAs(path);
      const text = await readFile(path, 'utf8');
      note(`downloaded ${got.suggestedFilename()}, ${text.length} characters`);
      return got.suggestedFilename().endsWith('.dingle') && /"format": "dingle"/.test(text) && /"frames": 30/.test(text);
    });
  }

  let animPath = '';
  if (opened) {
    await page.waitForTimeout(2000);
    await step(3, 'File > Export for Second Life downloads a .anim file', async () => {
      const download = page.waitForEvent('download', { timeout: 40000 });
      await fileMenu('exportAnim');
      // the export box opens with its settings: OK (Enter) exports
      await page.waitForTimeout(3000);
      await page.screenshot({ path: join(outDir, 'export-box-small.jpg'), type: 'jpeg', quality: 40 });
      await page.keyboard.press('Enter');
      const got = await download;
      animPath = join(outDir, 'exported-' + got.suggestedFilename());
      await got.saveAs(animPath);
      const bytes = await readFile(animPath);
      // a Second Life .anim starts with its version, 1 and 0, as two 16-bit numbers
      note(`downloaded ${got.suggestedFilename()}, ${bytes.length} bytes, starts ${bytes.subarray(0, 4).toString('hex')}`);
      return got.suggestedFilename().endsWith('.anim') && bytes.length > 50 && bytes.readUInt16LE(0) === 1 && bytes.readUInt16LE(2) === 0;
    });
    // the "Saved as" message box: close it
    await page.waitForTimeout(1500);
    await page.keyboard.press('Enter');
    await page.waitForTimeout(1000);
  }

  if (animPath) {
    await step(4, 'File > Import Second Life .anim... uploads the exported file again', async () => {
      const from = consoleLines.length;
      await pick('importAnim', animPath);
      return await waitForConsole(/Web upload: .*\.anim \(\d+ bytes\)/, from, 20000);
    });
  }
}
if (!results.length) results.push('FAIL the program did not start');
const summary = `${results.join('\n')}\n`;
await writeFile(join(outDir, 'summary.txt'), summary);
await writeFile(join(outDir, 'files.log'), lines.join('\n') + '\n');
await browser.close();
server.close();
process.exit(results.length >= 4 && results.every((r) => r.startsWith('PASS')) ? 0 : 1);
