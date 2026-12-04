// Test of the Script Lab web program in headless Chromium (WP-15 part 1, docs/SCRIPT_LAB_WEB.md).
// Loads pinglyscript.js/.wasm/.data from the build folder through docs/scriptlab/bridge.js and asks
// the same questions as the desktop test (tests/scriptweb), so the browser build gives the same answers.
//
//   node tools/web/scriptlab/bridge_test.mjs <folder with pinglyscript.js> <docs/scriptlab> [output folder]
//
// Exit code 0: every check passed. 1: a check failed. 2: wrong use.
import { mkdir, writeFile, stat } from 'node:fs/promises';
import { join } from 'node:path';
import { chromium } from 'playwright';
import { serve } from './serve.mjs';

const [buildDir, pageDir, outDir = 'scriptlab-bridge'] = process.argv.slice(2);
if (!buildDir || !pageDir) {
  console.error('usage: node bridge_test.mjs <folder with pinglyscript.js> <docs/scriptlab> [output folder]');
  process.exit(2);
}
const harness = `<!DOCTYPE html><html><head><meta charset="utf-8"><title>bridge</title></head><body>
<script type="module">
import { loadPinglyScript } from '/page/bridge.js';
const started = performance.now();
window.lab = loadPinglyScript('/build').then((lab) => { window.loadMs = performance.now() - started; return lab; });
</script></body></html>`;
const { server, url } = await serve({ '/build/': buildDir, '/page/': pageDir }, { '/harness.html': harness });

await mkdir(outDir, { recursive: true });
const log = [];
const results = [];
const browser = await chromium.launch();
const page = await browser.newPage();
page.on('console', (m) => log.push(`console.${m.type()}: ${m.text()}`));
page.on('pageerror', (e) => log.push(`pageerror: ${e.message}`));
await page.goto(`${url}/harness.html`);
await page.waitForFunction(() => window.lab, null, { timeout: 30000 });
const loadMs = await page.evaluate(async () => { await window.lab; return window.loadMs; });

const ask = (request) => page.evaluate(async (r) => (await window.lab).ask(r), request);
function check(name, ok, detail = '') {
  results.push(`${ok ? 'PASS' : 'FAIL'} ${name}${detail ? `: ${detail}` : ''}`);
}

const version = await ask({ op: 'version' });
check('version', version.ok && version.result?.tool === 'pinglyscript', version.result?.version);

const good = await ask({ op: 'check', name: 'hello.lsl', source: 'default { state_entry() { llOwnerSay("Hi"); } }' });
check('check passes a good script', good.exit === 0 && good.result.passed === true && good.result.files[0].file === 'hello.lsl');

const bad = await ask({ op: 'check', name: 'bad.lsl', source: 'default\n{\n    state_entry()\n    {\n        llOwnerSay("Hi")\n    }\n}\n' });
const finding = bad.result?.files?.[0]?.findings?.[0] || {};
check('check finds a compile error with its line', bad.exit === 1 && finding.code === 'compile' && finding.line >= 5, JSON.stringify(finding));

const run = await ask({ op: 'run', name: 'hello.lsl', source: 'default { state_entry() { llOwnerSay("Hello, Avatar!"); } }' });
const said = (run.result?.answer?.log || []).some((l) => l.type === 'owner_say' && l.text === 'Hello, Avatar!');
check('run shows what the script said (C++ exceptions work)', run.exit === 0 && said && run.result.level === 'simulated');

const thrown = await ask({ op: 'run', source: 'default { state_entry() { list l; integer i = llList2Integer(l, 0) / 0; } }' });
check('a run-time error comes back as a finding, not a crash', thrown.ok === true && JSON.stringify(thrown).includes('runtime'), JSON.stringify(thrown.result?.findings || thrown.text || ''));

const expect = await ask({ op: 'run', source: 'default { state_entry() { llOwnerSay("Ready"); } }', test: { expect: [{ said: 'Ready' }] } });
check('run with a test file', expect.exit === 0 && expect.result.expects_passed === 1);

const rlv = await ask({ op: 'rlv', source: 'default { state_entry() { llOwnerSay("@nosuchthing=n"); } }' });
check('rlv check finds an unknown command', JSON.stringify(rlv).includes('rlv-unknown'));

const src = 'default { state_entry() { llOwnerS } }';
const sug = await ask({ op: 'suggest', source: src, cursor: src.indexOf('llOwnerS') + 8 });
check('suggestions with help', sug.items?.[0]?.name === 'llOwnerSay' && sug.items[0].plain.length > 0);

const names = await ask({ op: 'names' });
check('names', names.names?.function?.includes('llOwnerSay') && names.names?.event?.includes('touch_start'), `${names.names?.function?.length} functions`);

const examples = await ask({ op: 'examples' });
const exampleNames = (examples.examples || []).map((e) => e.name);
check('example scripts at /examples', exampleNames.includes('hello.lsl') && exampleNames.includes('rlv_lock.lsl'), exampleNames.join(', '));

const wrong = await ask({ op: 'nothing' });
check('a wrong request is refused', wrong.ok === false);

const sizes = {};
for (const f of ['pinglyscript.js', 'pinglyscript.wasm', 'pinglyscript.data']) {
  try { sizes[f] = (await stat(join(buildDir, f))).size; } catch { sizes[f] = -1; }
}
results.push(`INFO load ${Math.round(loadMs)} ms; sizes ${JSON.stringify(sizes)}`);

await browser.close();
server.close();
const failed = results.filter((r) => r.startsWith('FAIL')).length;
const summary = `${results.join('\n')}\nRESULT ${failed ? 'FAIL' : 'PASS'} (${results.length - 1 - failed} passed, ${failed} failed)\n`;
await writeFile(join(outDir, 'summary.txt'), summary);
await writeFile(join(outDir, 'console.log'), `${log.join('\n')}\n`);
process.stdout.write(summary);
process.exit(failed ? 1 : 0);
