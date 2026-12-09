// GUI test of the figure on the Script Lab web page (WP-28, docs/SCRIPT_LAB_WEB.md "The figure") in headless
// Chromium: a run that starts and stops animations moves and stops the figure, the stand-in chosen by name, another
// stand-in, the visitor's own .bvh file (and a broken one), Play/Pause, the time slider, turning by button, key and
// drag, an Animesh object's animations (WP-32), New, a run without animations, both themes, a phone-wide window, less motion, and no request outside the page.
//
//   node tools/web/scriptlab/figure_test.mjs <folder with pinglyscript.js | --stub> <docs folder> [output folder]
//
// --stub uses tools/web/scriptlab/figure_stub/pinglyscript.js in place of the real program (no WebAssembly build
// needed); the workflow scriptlab-web.yml runs the test once more with the real program.
// Exit code 0: every check passed. 1: a check failed. 2: wrong use.
import { mkdir, writeFile, readFile } from 'node:fs/promises';
import { join } from 'node:path';
import { chromium } from 'playwright';
import { serve } from './serve.mjs';

const [buildArg, docsDir, outDir = 'scriptlab-figure'] = process.argv.slice(2);
if (!buildArg || !docsDir) {
  console.error('usage: node figure_test.mjs <folder with pinglyscript.js | --stub> <docs folder> [output folder]');
  process.exit(2);
}
// the repository is the docs folder's parent (the workflow copies this file next to its playwright)
const root = join(docsDir, '..');
const stubDir = join(root, 'tools', 'web', 'scriptlab', 'figure_stub');
const stub = buildArg === '--stub';
const buildDir = stub ? stubDir : buildArg;
const { server, url } = await serve([['/scriptlab/', join(docsDir, 'scriptlab')], ['/scriptlab/', buildDir], ['/', docsDir]]);
await mkdir(outDir, { recursive: true });

const results = [];
const log = [];
function check(name, ok, detail = '') { results.push(`${ok ? 'PASS' : 'FAIL'} ${name}${detail ? `: ${detail}` : ''}`); }

const fourSteps = await readFile(join(stubDir, 'four_steps.lsl'), 'utf8');
const jogFile = join(root, 'library', 'mesh2motion', 'm2m_jog.bvh');
const brokenFile = join(outDir, 'broken.bvh');
await writeFile(brokenFile, 'this is not a BVH file\n');

const browser = await chromium.launch();
const outside = [];

async function open(options = {}) {
  const context = await browser.newContext({ viewport: { width: 1280, height: 1000 }, ...options });
  const page = await context.newPage();
  page.on('console', (m) => { if (m.type() === 'error' || m.type() === 'warning') log.push(`console.${m.type()}: ${m.text()}`); });
  page.on('pageerror', (e) => log.push(`pageerror: ${e.message}`));
  page.on('request', (r) => { if (!r.url().startsWith(url) && !r.url().startsWith('data:') && !r.url().startsWith('blob:')) outside.push(r.url()); });
  await page.goto(`${url}/scriptlab/`);
  await page.waitForSelector('body[data-ready="true"]', { timeout: 60000 });
  await page.waitForSelector('#figure-box[data-js="true"]');
  return { context, page };
}
async function setEditor(page, source) {
  await page.evaluate((s) => {
    const view = window.scriptLabEditor.view;
    view.dispatch({ changes: { from: 0, to: view.state.doc.length, insert: s } });
  }, source);
}
const fig = (page) => page.evaluate(() => {
  const c = document.getElementById('figure');
  return { clip: c.dataset.clip, animation: c.dataset.animation, frame: Number(c.dataset.frame), label: c.getAttribute('aria-label'),
    now: document.getElementById('figure-now').textContent, playing: document.getElementById('figure-box').dataset.playing };
});
const at = async (page, seconds) => { await page.evaluate((s) => { window.scriptLabFigure.time = s; }, seconds); return fig(page); };
const pixels = (page) => page.evaluate(() => document.getElementById('figure').toDataURL());

try {
  const { context, page } = await open();
  const first = await fig(page);
  check('before a run the figure stands', first.clip === 'm2m-idle-a' && first.label === 'Figure, standing' && /No run yet/.test(first.now), JSON.stringify(first));
  check('Play run is off before a run', await page.locator('#figure-play').isDisabled() && await page.locator('#figure-time').isDisabled());
  check('the page says own .bvh files stay in the browser', /read only in this browser: they are not sent anywhere and not saved/.test(await page.locator('#figure-privacy').textContent()));
  check('the stand-in clips are credited', /Mesh2Motion.*CC0 1\.0/.test(await page.locator('.lab-figure-credit').textContent()));

  // the pure parts
  const pure = await page.evaluate(async () => {
    const m = await import('./figure.js');
    const ids = (n) => m.CLIPS[m.matchClip(n).index].id + '/' + m.matchClip(n).how;
    const events = [{ t: 1, type: 'start', name: 'a' }, { t: 2, type: 'start', name: 'b' }, { t: 3, type: 'start', name: 'a' }, { t: 4, type: 'stop', name: 'b' }, { t: 5, type: 'stop', name: 'x' }];
    return {
      dance1: ids('dance1'), dance2: ids('Dance2'), sit: ids('SIT'), ground: ids('sit ground'), word: ids('My Dance 9'), none: ids('xyz123'),
      uuid: ids('6ed24bd8-91aa-4b12-ccc7-c97c857ab4e0'),
      at25: m.playingAt(events, 2.5).map((p) => p.name).join(','), at35: m.playingAt(events, 3.5).map((p) => `${p.name}@${p.since}`).join(','),
      at6: m.playingAt(events, 6).map((p) => p.name).join(','),
      tl: m.timeline({ time: 2, log: [{ t: 1, type: 'say', text: 'x' }, { t: 1.5, type: 'animation_start', name: 'q' }, { t: 3, type: 'animation_stop', name: 'q' }, { type: 'animation_start' }] }),
      empty: m.timeline(null),
      // WP-32: an Animesh object's animations play on the same figure
      obj: m.timeline({ time: 4, log: [{ t: 1, type: 'object_animation', op: 'start', animation: 'walk' }, { t: 2, type: 'object_animation', op: 'stop', animation: 'walk' }, { t: 2, type: 'object_animation', op: 'list' }, { t: 3, type: 'object_animation', op: 'start' }] }),
    };
  });
  check('a clip answers its own name (dance1 is a dance)', pure.dance1 === 'm2m-dance-simple/name', pure.dance1);
  check('names are compared without case (Dance2)', pure.dance2 === 'm2m-dance-charleston/name' && pure.sit === 'm2m-sitting-idle/name', `${pure.dance2} ${pure.sit}`);
  check('spaces count as underscores (sit ground)', pure.ground === 'm2m-sit-ground-idle/name', pure.ground);
  check('a word of the name picks the stand-in (My Dance 9)', pure.word === 'm2m-dance-simple/word', pure.word);
  check('a name nothing answers gets the dance stand-in', pure.none === 'm2m-dance-simple/stand-in' && pure.uuid.endsWith('/stand-in'), `${pure.none} ${pure.uuid}`);
  check('starting an animation that plays changes nothing', pure.at25 === 'a,b' && pure.at35 === 'a@1,b@2' && pure.at6 === 'a', `${pure.at25} | ${pure.at35} | ${pure.at6}`);
  check('an Animesh object\'s animations (object_animation) are in the timeline', pure.obj.events.map((e) => `${e.type}:${e.name}@${e.t}`).join() === 'start:walk@1,stop:walk@2' && pure.obj.names.join() === 'walk', JSON.stringify(pure.obj));
  check('the timeline keeps only animation lines and runs to the last one', pure.tl.events.length === 2 && pure.tl.names.join() === 'q' && pure.tl.end === 3 && pure.empty.events.length === 0, JSON.stringify(pure.tl));

  // a run that starts and stops animations
  await setEditor(page, fourSteps);
  await page.fill('#seconds', '6');
  await page.click('#run');
  await page.waitForSelector('#figure-box[data-ready="true"]');
  check('after Run the figure plays at once', (await fig(page)).playing === 'true');
  const names = await page.locator('#figure-anims .lab-figure-name').allTextContents();
  check('the run lists its animations in order', names.join() === 'wave,dance1', names.join());
  const hows = await page.locator('#figure-anims .lab-figure-how').allTextContents();
  check('each says how its stand-in was chosen', hows.every((h) => h === 'chosen by its name'), hows.join(' | '));
  check('the run info counts the animations', /started 2 animations/.test(await page.locator('#figure-info').textContent()));
  const f1 = await fig(page);
  await page.waitForTimeout(400);
  const f2 = await fig(page);
  check('the figure moves while the run plays', f1.frame !== f2.frame || f1.now !== f2.now, `${f1.frame} -> ${f2.frame}`);
  await page.click('#figure-play');
  check('Pause stops the figure', (await fig(page)).playing === 'false' && (await page.locator('#figure-play').textContent()) === 'Play run');

  const w = await at(page, 1.5);
  check('at 1.5 s the figure waves', w.animation === 'wave' && w.clip === 'm2m-greeting' && /1\.50 s of 6\.00 s: playing wave\./.test(w.now), JSON.stringify(w));
  check('the canvas names what plays for screen readers', w.label === 'Figure playing wave (stand-in: Greeting)', w.label);
  check('the list marks the animation that plays', await page.locator('#figure-anims li[data-name="wave"]').getAttribute('data-playing') === 'true');
  const d = await at(page, 2.5);
  check('at 2.5 s the newest animation (dance1) moves the figure', d.animation === 'dance1' && d.clip === 'm2m-dance-simple' && /also playing: wave/.test(d.now), JSON.stringify(d));
  const w2 = await at(page, 3.5);
  check('when dance1 stops the figure waves again', w2.animation === 'wave' && w2.clip === 'm2m-greeting', JSON.stringify(w2));
  const s = await at(page, 4.5);
  check('when every animation stops the figure stands', s.animation === '' && s.clip === 'm2m-idle-a' && /no animation plays, the figure stands/.test(s.now), JSON.stringify(s));
  const e = await at(page, 7);
  check('after the end the run says so', /^End of the run \(6\.00 s\)/.test(e.now), e.now);

  await page.locator('#figure-time').focus();
  await page.evaluate(() => { const r = document.getElementById('figure-time'); r.value = '2.2'; r.dispatchEvent(new Event('input', { bubbles: true })); });
  check('the time slider moves through the run', (await fig(page)).animation === 'dance1');
  await page.keyboard.press('ArrowLeft');
  await page.keyboard.press('ArrowLeft');
  await page.keyboard.press('ArrowLeft');
  check('the slider works with the keyboard', Math.abs(Number(await page.locator('#figure-time').inputValue()) - 2.05) < 0.001 && (await fig(page)).animation === 'dance1', await page.locator('#figure-time').inputValue());

  // another stand-in
  await page.selectOption('#figure-anims li[data-name="wave"] select', { label: 'Dance, Charleston' });
  const c = await at(page, 1.5);
  check('another stand-in can be chosen', c.clip === 'm2m-dance-charleston' && (await page.locator('#figure-anims li[data-name="wave"] .lab-figure-how').textContent()) === 'your choice', c.clip);

  // the visitor's own file
  let chooser = page.waitForEvent('filechooser');
  await page.selectOption('#figure-anims li[data-name="dance1"] select', 'own');
  await (await chooser).setFiles(jogFile);
  await page.waitForFunction(() => /now plays your file/.test(document.getElementById('figure-info').textContent));
  const o = await at(page, 2.5);
  check('an own .bvh file plays for its name', o.clip === 'own' && o.label === 'Figure playing dance1 (your file m2m_jog.bvh)', JSON.stringify(o));
  check('the list shows the own file', (await page.locator('#figure-anims li[data-name="dance1"] select option:checked').textContent()) === 'Your file: m2m_jog.bvh');
  chooser = page.waitForEvent('filechooser');
  await page.selectOption('#figure-anims li[data-name="wave"] select', 'own');
  await (await chooser).setFiles(brokenFile);
  await page.waitForFunction(() => /could not be used/.test(document.getElementById('figure-info').textContent));
  check('a broken file gives a plain message and keeps the stand-in', (await at(page, 1.5)).clip === 'm2m-dance-charleston', await page.locator('#figure-info').textContent());
  // wait until the new run has reached the figure (it marks itself ready again), not a fixed time: a run that answers
  // late would otherwise reset the time between setting and reading it
  await page.evaluate(() => { delete document.getElementById('figure-box').dataset.ready; });
  await page.click('#run');
  await page.waitForSelector('#figure-box[data-ready="true"]');
  // pause first: while the run plays, the next animation frame sets the time again before it can be read
  await page.click('#figure-play');
  await page.waitForSelector('#figure-box[data-playing="false"]');
  const again = await at(page, 2.5);
  check('the choices stay for the next run', again.clip === 'own', JSON.stringify(again));

  // turning
  await at(page, 4.5);
  const before = await pixels(page);
  await page.click('#figure-right');
  const afterButton = await pixels(page);
  check('Turn turns the figure', before !== afterButton);
  await page.locator('#figure').focus();
  await page.keyboard.press('ArrowLeft');
  check('the arrow keys turn the figure', afterButton !== await pixels(page));
  const box = await page.locator('#figure').boundingBox();
  const beforeDrag = await pixels(page);
  await page.mouse.move(box.x + box.width / 2, box.y + box.height / 2);
  await page.mouse.down();
  await page.mouse.move(box.x + box.width / 2 + 60, box.y + box.height / 2, { steps: 4 });
  await page.mouse.up();
  check('dragging turns the figure', beforeDrag !== await pixels(page));
  await page.keyboard.press(' ');
  check('Space on the figure plays the run', (await fig(page)).playing === 'true');
  await page.keyboard.press(' ');

  // dark theme
  const bg = async () => page.evaluate(() => { const c = document.getElementById('figure'); return Array.from(c.getContext('2d').getImageData(3, 3, 1, 1).data.slice(0, 3)); });
  const light = await bg();
  await page.click('button[data-theme-choice="dark"]');
  // wait until the figure has been drawn dark, at most 5 s, instead of a fixed time
  await page.waitForFunction(() => document.getElementById('figure').getContext('2d').getImageData(3, 3, 1, 1).data[0] < 80, null, { timeout: 5000 }).catch(() => {});
  const dark = await bg();
  check('the figure follows the dark theme', light[0] > 200 && dark[0] < 80, `${light} -> ${dark}`);
  await page.locator('#figure-box').screenshot({ path: join(outDir, 'figure-dark.png') });
  await page.click('button[data-theme-choice="light"]');
  await page.locator('#figure-box').screenshot({ path: join(outDir, 'figure-light.png') });

  // an Animesh object (WP-32): its object animations move the same figure. Only with the stand-in program: the real
  // program needs the animation in the object's contents, which the page does not give
  if (stub) {
    await setEditor(page, 'default\n{\n    touch_start(integer n)\n    {\n    }\n    state_entry()\n    {\n        llStartObjectAnimation("walk");\n        llStopObjectAnimation("walk");\n    }\n}\n');
    await page.click('#run');
    await page.waitForSelector('#figure-box[data-ready="true"]');
    const objNames = await page.locator('#figure-anims .lab-figure-name').allTextContents();
    const ow = await at(page, 1.5);
    const os = await at(page, 2.5);
    check('an Animesh object\'s animation moves the figure and stops it', objNames.join() === 'walk' && ow.animation === 'walk' && os.animation === '' && os.clip === 'm2m-idle-a', `${objNames.join()} ${JSON.stringify(ow)} ${JSON.stringify(os)}`);
  }

  // a run without animations, then New
  await setEditor(page, 'default\n{\n    state_entry()\n    {\n        llOwnerSay("Hi");\n    }\n}\n');
  await page.click('#run');
  check('a run without animations says so and the figure stands', /started no animation/.test(await page.locator('#figure-info').textContent()) && (await fig(page)).clip === 'm2m-idle-a' && await page.locator('#figure-anims-box').isHidden());
  await page.click('#new');
  check('New puts the figure back to standing', await page.locator('#figure-play').isDisabled() && /No run yet/.test((await fig(page)).now));
  await context.close();

  // phone width
  const phone = await open({ viewport: { width: 390, height: 844 } });
  await setEditor(phone.page, fourSteps);
  await phone.page.click('#run');
  const fit = await phone.page.evaluate(() => ({ scroll: document.documentElement.scrollWidth, canvas: document.getElementById('figure').getBoundingClientRect().width }));
  check('on a phone the figure fits the width', fit.scroll <= 391 && fit.canvas > 100 && fit.canvas <= 360, JSON.stringify(fit));
  await phone.page.locator('#figure-box').screenshot({ path: join(outDir, 'figure-phone.png') });
  await phone.context.close();

  // less motion
  const calm = await open({ reducedMotion: 'reduce' });
  await setEditor(calm.page, fourSteps);
  await calm.page.click('#run');
  check('with less motion the run does not start by itself', (await fig(calm.page)).playing === 'false' && !(await calm.page.locator('#figure-play').isDisabled()));
  await calm.context.close();

  // the real program: the bundled example starts "wave" one second in, a touch stops it
  if (!stub) {
    const real = await open();
    await real.page.selectOption('#example', 'anim_wave.lsl');
    await real.page.click('#test-box summary');
    await real.page.fill('#test', '{ "inputs": [ { "at": 5, "type": "touch" } ] }');
    await real.page.fill('#seconds', '8');
    await real.page.click('#run');
    await real.page.waitForSelector('#figure-box[data-ready="true"]');
    const a = await at(real.page, 2);
    const b = await at(real.page, 6);
    check('real program: the example waves after one second', a.animation === 'wave' && a.clip === 'm2m-greeting', JSON.stringify(a));
    check('real program: a touch stops the wave', b.animation === '' && b.clip === 'm2m-idle-a', JSON.stringify(b));
    await real.context.close();
  }

  check('nothing is fetched from outside the page', outside.length === 0, outside.join(' '));
  const errors = log.filter((l) => l.startsWith('pageerror') || l.startsWith('console.error'));
  check('no errors in the browser console', errors.length === 0, errors.join(' | '));
} catch (e) {
  check('the test ran to the end', false, e.stack || String(e));
} finally {
  await browser.close();
  server.close();
}

const text = results.join('\n') + '\n';
await writeFile(join(outDir, 'figure-test.txt'), text);
await writeFile(join(outDir, 'console.log'), log.join('\n') + '\n');
process.stdout.write(text);
process.exit(results.every((r) => r.startsWith('PASS')) ? 0 : 1);
