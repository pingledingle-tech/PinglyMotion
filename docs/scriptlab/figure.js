// The figure on the Script Lab web page (WP-28, docs/SCRIPT_LAB_WEB.md "The figure"). After Run, scriptlab.js sends
// the run's answer (event scriptlab:run); this file replays its animation_start and animation_stop log lines on a stick
// figure: the newest animation that still plays moves the figure, and it stands when none plays. The object_animation
// lines of an Animesh object (llStartObjectAnimation, llStopObjectAnimation; WP-32) play on the same figure.
// The real animation lives in the object in Second Life, so each name plays a stand-in motion: a public Mesh2Motion
// clip (CC0 1.0, figureclips.js, built by tools/site/build_scriptlab_figure.py) chosen by the name, or a .bvh file
// the visitor picks, read only in this browser. Nothing is sent anywhere, nothing is stored.
// Licensed under the GNU General Public License version 2 or later.
import DATA from './figureclips.js';
import { parseBvh, pose } from '../sharelink/share.js';

export const CLIPS = DATA.clips;
const REST = 0; // the first clip plays while no animation plays
const MAX_FILE = 5 * 1024 * 1024;

// ---------------------------------------------------------------- pure parts (tested in figure_test.mjs)

// an animation name as figure.js compares it: lower case, spaces and dashes as underscores
export function normalise(name) {
  return String(name ?? '').trim().toLowerCase().replace(/[\s-]+/g, '_');
}

// the stand-in for an animation name: { index, how }, how is 'name' (a clip answers this name), 'word' (a word of
// the name is a name a clip answers, "My Dance 2" plays a dance) or 'stand-in' (nothing fits: the first dance)
export function matchClip(name, clips = CLIPS) {
  const n = normalise(name);
  for (let i = 0; i < clips.length; i++) if (clips[i].answers.includes(n)) return { index: i, how: 'name' };
  const words = n.split(/[^a-z]+/).filter(Boolean);
  for (const w of words) {
    for (let i = 0; i < clips.length; i++) if (clips[i].answers.includes(w)) return { index: i, how: 'word' };
  }
  const dance = clips.findIndex((c) => c.answers.includes('dance'));
  return { index: dance >= 0 ? dance : REST, how: 'stand-in' };
}

// the animation lines of a run log, in order: { events: [{ t, type: 'start'|'stop', name }], names: in first-start
// order, end: the run's last simulated second }
export function timeline(answer) {
  const events = [];
  const names = [];
  for (const e of (answer && Array.isArray(answer.log) ? answer.log : [])) {
    if (!e) continue;
    let type, name;
    if (e.type === 'animation_start' || e.type === 'animation_stop') {
      type = e.type === 'animation_start' ? 'start' : 'stop';
      name = e.name;
    } else if (e.type === 'object_animation' && (e.op === 'start' || e.op === 'stop')) {
      // an Animesh object plays it (WP-32): the figure stands in for the object
      type = e.op;
      name = e.animation;
    } else continue;
    if (typeof name !== 'string') continue;
    const t = typeof e.t === 'number' && Number.isFinite(e.t) ? Math.max(0, e.t) : 0;
    events.push({ t, type, name });
    if (type === 'start' && !names.includes(name)) names.push(name);
  }
  let end = answer && typeof answer.time === 'number' && Number.isFinite(answer.time) ? answer.time : 0;
  for (const e of events) end = Math.max(end, e.t);
  return { events, names, end };
}

// the animations that play at simulated second t, oldest start first: [{ name, since }]. Starting one that already
// plays changes nothing (as in Second Life and in the program's Script Lab); stopping one that does not play neither.
export function playingAt(events, t) {
  const playing = [];
  for (const e of events) {
    if (e.t > t) break;
    const i = playing.findIndex((p) => p.name === e.name);
    if (e.type === 'start') { if (i < 0) playing.push({ name: e.name, since: e.t }); } else if (i >= 0) playing.splice(i, 1);
  }
  return playing;
}

// a visitor's .bvh file as a clip in the same shape as figureclips.js (positions in tenths, hip in the middle, floor
// at 0), scaled so the figure is as tall as the rest clip in its first frame
export function clipFromBvh(text, name, restTop) {
  const anim = parseBvh(text);
  const keep = [];
  anim.joints.forEach((j, i) => { if (!j.end) keep.push(i); });
  const index = new Map(keep.map((old, k) => [old, k]));
  const parents = keep.map((i) => (anim.joints[i].parent >= 0 && index.has(anim.joints[i].parent) ? index.get(anim.joints[i].parent) : -1));
  const head = keep.findIndex((i) => /head/i.test(anim.joints[i].name || ''));
  // frame 0 of a Second Life BVH is the reference pose, not part of the move
  const first = anim.frames > 1 ? 1 : 0;
  const raw = [];
  for (let f = first; f < anim.frames; f++) {
    const p = pose(anim, f);
    const rx = p[keep[0]][0], rz = p[keep[0]][2];
    raw.push(keep.flatMap((i) => [p[i][0] - rx, p[i][1], p[i][2] - rz]));
  }
  let lo = Infinity, hi = -Infinity;
  for (let k = 1; k < raw[0].length; k += 3) { lo = Math.min(lo, raw[0][k]); hi = Math.max(hi, raw[0][k]); }
  const scale = hi - lo > 1e-6 ? (restTop || 640) / (hi - lo) : 10;
  let floor = Infinity;
  for (const f of raw) for (let k = 1; k < f.length; k += 3) floor = Math.min(floor, f[k]);
  const frames = raw.map((f) => f.map((v, k) => Math.round((k % 3 === 1 ? v - floor : v) * scale)));
  return { id: 'own', name, own: true, fps: Math.max(1, Math.round(1 / anim.frameTime)), parents, head, frames };
}

// ---------------------------------------------------------------- the page

function topOf(clip) {
  let top = 1;
  for (const f of clip.frames) for (let k = 1; k < f.length; k += 3) top = Math.max(top, f[k]);
  return top;
}

function setup() {
  const $ = (id) => document.getElementById(id);
  const box = $('figure-box');
  const canvas = $('figure');
  if (!box || !canvas || !canvas.getContext) return;
  const els = {
    play: $('figure-play'), left: $('figure-left'), right: $('figure-right'), time: $('figure-time'), now: $('figure-now'),
    info: $('figure-info'), animsBox: $('figure-anims-box'), anims: $('figure-anims'), file: $('figure-file'),
  };
  const reduced = !!(window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches);
  const restTop = topOf(CLIPS[REST]);
  // one size for every stand-in, so sitting looks lower than standing
  const sizeTop = Math.max(...CLIPS.map(topOf));
  let sizeSide = 1;
  for (const c of CLIPS) for (const f of c.frames) for (let k = 0; k < f.length; k += 3) sizeSide = Math.max(sizeSide, Math.hypot(f[k], f[k + 2]));

  let run = { events: [], names: [], end: 0 };
  let hasRun = false;
  const choice = new Map(); // animation name -> { index } or { own: clip, file }; kept while the page is open
  let t = 0; // seconds since the run's start; runs on past the end, so the last animation keeps playing
  let playing = false, raf = 0, t0 = 0, yaw = -0.5;
  let lastText = '', lastLabel = '';

  function clipOf(name) {
    if (name == null) return CLIPS[REST];
    const c = choice.get(name);
    if (c && c.own) return c.own;
    return CLIPS[c ? c.index : matchClip(name).index];
  }

  function colours() {
    const s = getComputedStyle(canvas);
    return { fg: s.getPropertyValue('--text').trim() || '#1C1E22', muted: s.getPropertyValue('--text-muted').trim() || '#535963',
      accent: s.getPropertyValue('--accent').trim() || '#1F63C9', bg: s.getPropertyValue('--surface').trim() || '#FFFFFF' };
  }

  function frameOf(clip, seconds) {
    return Math.floor(Math.max(0, seconds) * clip.fps) % clip.frames.length;
  }

  function draw() {
    const r = window.devicePixelRatio || 1;
    const w = canvas.clientWidth || 280, h = canvas.clientHeight || 350;
    if (canvas.width !== Math.round(w * r) || canvas.height !== Math.round(h * r)) { canvas.width = Math.round(w * r); canvas.height = Math.round(h * r); }
    const g = canvas.getContext('2d');
    g.setTransform(r, 0, 0, r, 0, 0);
    const k = colours();
    g.clearRect(0, 0, w, h);
    g.fillStyle = k.bg; g.fillRect(0, 0, w, h);

    const runTime = Math.min(t, run.end);
    const now = hasRun ? playingAt(run.events, runTime) : [];
    const current = now.length ? now[now.length - 1] : null;
    const clip = clipOf(current ? current.name : null);
    const f = frameOf(clip, current ? t - current.since : (hasRun ? t : 0));
    const p = clip.frames[f], par = clip.parents;
    const pad = 16, cy = Math.cos(yaw), sy = Math.sin(yaw);
    const s = Math.min((h - pad * 2) / (sizeTop * 1.05), (w / 2 - pad) / (sizeSide * 1.1));
    const cx = w / 2, base = h - pad - 8;
    // the floor: an ellipse seen a little from above
    g.strokeStyle = k.muted; g.lineWidth = 1;
    g.beginPath(); g.ellipse(cx, base, sizeSide * s * 0.9, sizeSide * s * 0.22, 0, 0, Math.PI * 2); g.stroke();
    const X = (j) => cx + (p[j * 3] * cy + p[j * 3 + 2] * sy) * s;
    const Y = (j) => base - p[j * 3 + 1] * s - (p[j * 3 + 2] * cy - p[j * 3] * sy) * s * 0.2;
    g.strokeStyle = k.accent; g.lineWidth = 3; g.lineCap = 'round'; g.lineJoin = 'round';
    g.beginPath();
    for (let j = 0; j < par.length; j++) { if (par[j] < 0) continue; g.moveTo(X(par[j]), Y(par[j])); g.lineTo(X(j), Y(j)); }
    g.stroke();
    if (clip.head >= 0) {
      const rad = Math.max(4, sizeTop * 0.045 * s);
      g.fillStyle = k.bg; g.beginPath(); g.arc(X(clip.head), Y(clip.head) - rad * 0.6, rad, 0, Math.PI * 2); g.fill(); g.stroke();
    }
    g.fillStyle = k.fg; g.beginPath(); g.arc(X(0), Y(0), 3, 0, Math.PI * 2); g.fill();

    canvas.dataset.clip = clip.id;
    canvas.dataset.frame = String(f);
    canvas.dataset.animation = current ? current.name : '';
    const label = current ? `Figure playing ${current.name} (${clip.own ? `your file ${clip.name}` : `stand-in: ${clip.name}`})` : 'Figure, standing';
    if (label !== lastLabel) { canvas.setAttribute('aria-label', label); lastLabel = label; }
    let text;
    if (!hasRun) text = 'No run yet: the figure stands.';
    else {
      const when = t >= run.end ? `End of the run (${run.end.toFixed(2)} s)` : `${runTime.toFixed(2)} s of ${run.end.toFixed(2)} s`;
      const also = now.length > 1 ? `; also playing: ${now.slice(0, -1).map((x) => x.name).join(', ')}` : '';
      text = current ? `${when}: playing ${current.name}${also}.` : `${when}: no animation plays, the figure stands.`;
    }
    if (text !== lastText) { els.now.textContent = text; lastText = text; }
    if (!els.time.matches(':active')) els.time.value = String(runTime);
    for (const li of els.anims.children) li.dataset.playing = String(!!current && li.dataset.name === current.name);
  }

  function tick(time) {
    raf = 0;
    if (!playing) return;
    t = (time - t0) / 1000;
    draw();
    raf = requestAnimationFrame(tick);
  }

  function setPlaying(on) {
    playing = on && hasRun;
    if (playing) {
      if (run.end > 0 && t >= run.end) t = 0; // Play at the end of the run starts it again
      t0 = performance.now() - t * 1000;
      if (!raf) raf = requestAnimationFrame(tick);
    } else if (raf) { cancelAnimationFrame(raf); raf = 0; }
    els.play.textContent = playing ? 'Pause' : 'Play run';
    els.play.setAttribute('aria-pressed', String(playing));
    box.dataset.playing = String(playing);
    draw();
  }

  function howText(name) {
    const c = choice.get(name);
    if (c && c.own) return `your file ${c.file}`;
    if (c && c.picked) return 'your choice';
    const m = matchClip(name);
    return m.how === 'name' ? 'chosen by its name' : m.how === 'word' ? 'chosen by a word in its name' : 'no stand-in has this name';
  }

  function listAnims() {
    els.anims.textContent = '';
    els.animsBox.hidden = run.names.length === 0;
    run.names.forEach((name, n) => {
      const li = document.createElement('li');
      li.dataset.name = name;
      const id = `figure-anim-${n}`;
      const label = document.createElement('label');
      label.className = 'lab-figure-name';
      label.htmlFor = id;
      label.textContent = name;
      const select = document.createElement('select');
      select.id = id;
      CLIPS.forEach((c, i) => select.append(new Option(c.name, String(i))));
      const c = choice.get(name);
      if (c && c.own) select.append(new Option(`Your file: ${c.file}`, 'own-kept'));
      select.append(new Option('Your own .bvh file…', 'own'));
      select.value = c && c.own ? 'own-kept' : String(c ? c.index : matchClip(name).index);
      const how = document.createElement('span');
      how.className = 'lab-figure-how';
      how.id = `${id}-how`;
      how.textContent = howText(name);
      select.setAttribute('aria-describedby', how.id);
      let before = select.value;
      select.addEventListener('change', () => {
        if (select.value === 'own') { pickFile(name, () => { select.value = before; }); return; }
        if (select.value !== 'own-kept') choice.set(name, { index: Number(select.value), picked: true });
        before = select.value;
        how.textContent = howText(name);
        draw();
      });
      li.append(label, select, how);
      els.anims.append(li);
    });
  }

  let pending = null;
  function pickFile(name, cancel) {
    pending = { name, cancel };
    els.file.value = '';
    els.file.click();
    // a closed file dialog without a file sends "cancel" in current browsers
  }
  els.file.addEventListener('cancel', () => { if (pending) pending.cancel(); pending = null; });
  els.file.addEventListener('change', async () => {
    const job = pending;
    pending = null;
    const file = els.file.files && els.file.files[0];
    if (!job) return;
    if (!file) { job.cancel(); return; }
    try {
      if (file.size > MAX_FILE) throw new Error('That file is larger than 5 MB.');
      const clip = clipFromBvh(await file.text(), file.name.slice(0, 80), restTop);
      choice.set(job.name, { own: clip, file: clip.name });
      els.info.textContent = `${job.name} now plays your file ${clip.name}. It stays only in this browser tab.`;
    } catch (e) {
      job.cancel();
      els.info.textContent = `Your file could not be used for ${job.name}: ${e && e.message ? String(e.message).replace(/\.$/, '') : 'it is not a BVH file this page can read'}.`;
    }
    listAnims();
    draw();
  });

  function showRun(answer) {
    run = timeline(answer);
    hasRun = !!answer;
    t = 0;
    els.time.max = String(Math.max(run.end, 0.05));
    els.time.disabled = !hasRun;
    els.play.disabled = !hasRun;
    if (!answer) els.info.textContent = 'The script did not run, so the figure stands.';
    else if (!run.names.length) els.info.textContent = 'This run started no animation, so the figure stands. A script starts one with llStartAnimation, after the avatar has granted PERMISSION_TRIGGER_ANIMATION.';
    else {
      const cut = answer.log_cut_after ? ' The log was cut, so later animations are not shown.' : '';
      els.info.textContent = `This run started ${run.names.length} animation${run.names.length === 1 ? '' : 's'}. Press Play run to watch it again, or drag the slider.${cut}`;
    }
    listAnims();
    setPlaying(hasRun && !reduced && run.names.length > 0);
    box.dataset.ready = 'true';
  }

  function reset() {
    setPlaying(false);
    run = { events: [], names: [], end: 0 };
    hasRun = false;
    t = 0;
    els.time.disabled = true;
    els.play.disabled = true;
    els.info.textContent = 'Press Run: when the script starts an animation with llStartAnimation, the figure plays it, and it stops when the script stops it.';
    listAnims();
    draw();
  }

  function turn(by) { yaw += by; draw(); }

  els.play.addEventListener('click', () => setPlaying(!playing));
  els.time.addEventListener('input', () => { const v = Number(els.time.value) || 0; t = v; setPlaying(false); });
  els.left.addEventListener('click', () => turn(-Math.PI / 8));
  els.right.addEventListener('click', () => turn(Math.PI / 8));
  canvas.addEventListener('keydown', (e) => {
    if (e.key === 'ArrowLeft') { e.preventDefault(); turn(-Math.PI / 16); }
    else if (e.key === 'ArrowRight') { e.preventDefault(); turn(Math.PI / 16); }
    else if (e.key === ' ' && hasRun) { e.preventDefault(); setPlaying(!playing); }
  });
  let dragX = null;
  canvas.addEventListener('pointerdown', (e) => { dragX = e.clientX; canvas.setPointerCapture(e.pointerId); });
  canvas.addEventListener('pointermove', (e) => { if (dragX === null) return; turn((e.clientX - dragX) * 0.01); dragX = e.clientX; });
  canvas.addEventListener('pointerup', () => { dragX = null; });
  canvas.addEventListener('pointercancel', () => { dragX = null; });
  document.addEventListener('scriptlab:run', (e) => showRun(e.detail));
  document.addEventListener('scriptlab:reset', reset);
  window.addEventListener('resize', draw);
  new MutationObserver(draw).observe(document.documentElement, { attributes: true, attributeFilter: ['data-theme'] });
  if (window.matchMedia) window.matchMedia('(prefers-color-scheme: dark)').addEventListener('change', draw);
  // for the page test; t0 moves with the time, so a running playback goes on from there instead of jumping back
  window.scriptLabFigure = { showRun, reset, get time() { return t; }, set time(v) { t = v; t0 = performance.now() - t * 1000; draw(); } };
  draw();
  box.dataset.js = 'true';
}

if (typeof document !== 'undefined') setup();
