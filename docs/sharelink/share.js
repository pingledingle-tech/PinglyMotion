// Share an animation as a link (WP-25, docs/packages/WP-25-share-link.md).
//
// The animation lives inside the link itself, after the "#": browsers never send that part of a link to a server,
// so the website never receives the animation and nothing is stored anywhere. Link format:
//
//   https://<site>/share.html#a1.<data>
//
// <data> is base64url (RFC 4648 section 5, no padding) of a zlib stream (RFC 1950, the browser's
// CompressionStream("deflate"); the same bytes as Qt's qCompress without its 4-byte length) of UTF-8 text that is
// either a trimmed .dingle file (JSON, docs/DINGLE_FORMAT.md) or a BVH file with rounded numbers.
//
// Everything from a link is untrusted: the text is size-limited before and after unpacking, checked against the
// same limits as the program's readers, and only ever shown as text (textContent), never as HTML.
//
// The page draws the animation as a stick figure on a canvas. No other site is contacted.

export const PREFIX = 'a1.';
export const LIMITS = {
  linkChars: 1000000,        // longest <data> we make or read (browsers cope with far longer links, chats do not)
  textBytes: 16 * 1024 * 1024, // unpacked text, as the .dingle file limit (BVH files in a link are far smaller)
  fileBytes: 16 * 1024 * 1024, // a chosen file
  joints: 256,
  depth: 64,
  frames: 10000,
  nameBytes: 128,
  minFrameTime: 0.001,
  maxFrameTime: 10,
};
// chats and Second Life cut long links; the page says so above these lengths (whole link, in characters)
export const WARN_SL_CHAT = 1000;
export const WARN_CHAT = 8000;

const CHANNELS = ['Xposition', 'Yposition', 'Zposition', 'Xrotation', 'Yrotation', 'Zrotation'];

class ShareError extends Error {}
const fail = (msg) => { throw new ShareError(msg); };

// ---------------------------------------------------------------- packing

function toBase64url(bytes) {
  let s = '';
  for (let i = 0; i < bytes.length; i += 0x8000) s += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
  return btoa(s).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
}

function fromBase64url(text) {
  if (!/^[A-Za-z0-9_-]*$/.test(text)) fail('The link is damaged: it holds characters that do not belong in it. Copy the whole link again.');
  if (text.length % 4 === 1) fail('The link is damaged or cut off. Copy the whole link again.');
  const b = text.replace(/-/g, '+').replace(/_/g, '/') + '==='.slice((text.length + 3) % 4);
  const s = atob(b);
  const out = new Uint8Array(s.length);
  for (let i = 0; i < s.length; i++) out[i] = s.charCodeAt(i);
  return out;
}

async function readAll(stream, maxBytes, tooBig) {
  const reader = stream.getReader();
  const parts = [];
  let total = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    total += value.length;
    if (total > maxBytes) { reader.cancel().catch(() => {}); fail(tooBig); }
    parts.push(value);
  }
  const out = new Uint8Array(total);
  let at = 0;
  for (const p of parts) { out.set(p, at); at += p.length; }
  return out;
}

export async function pack(text) {
  const bytes = new TextEncoder().encode(text);
  const stream = new Blob([bytes]).stream().pipeThrough(new CompressionStream('deflate'));
  return toBase64url(await readAll(stream, LIMITS.textBytes, 'The animation is too big for a link.'));
}

export async function unpack(data) {
  if (data.length > LIMITS.linkChars) fail('This link is too long to open here.');
  const bytes = fromBase64url(data);
  let raw;
  try {
    const stream = new Blob([bytes]).stream().pipeThrough(new DecompressionStream('deflate'));
    raw = await readAll(stream, LIMITS.textBytes, 'The animation in this link is too big to open.');
  } catch (e) {
    if (e instanceof ShareError) throw e;
    fail('The link is damaged or cut off. Copy the whole link again.');
  }
  try {
    return new TextDecoder('utf-8', { fatal: true }).decode(raw);
  } catch {
    fail('The link is damaged: the animation in it is not readable text.');
  }
}

// ---------------------------------------------------------------- the animation model
// { kind: 'bvh'|'dingle', joints: [{ name, parent, offset: [x,y,z], channels: [names], first }],
//   channelCount, frames, frameTime, values: Float64Array(frames * channelCount) }

function checkNumber(v, what) {
  if (typeof v !== 'number' || !Number.isFinite(v) || Math.abs(v) > 3.4e38) fail(`The animation has a number that is not valid (${what}).`);
  return v;
}

function checkName(name) {
  if (typeof name !== 'string' || name.length === 0) fail('A joint has no name.');
  if (new TextEncoder().encode(name).length > LIMITS.nameBytes) fail('A joint name is too long.');
  if (/[\u0000-\u001f\u007f]/.test(name)) fail('A joint name holds control characters.');
  return name;
}

function checkChannels(channels) {
  if (!Array.isArray(channels) || channels.length > 6) fail('A joint has too many channels.');
  const seen = new Set();
  for (const c of channels) {
    if (!CHANNELS.includes(c) || seen.has(c)) fail('A joint has a channel that is not valid.');
    seen.add(c);
  }
  return channels.slice();
}

function checkTiming(frames, frameTime) {
  if (!Number.isInteger(frames) || frames < 1 || frames > LIMITS.frames) fail(`The animation must have 1 to ${LIMITS.frames} frames.`);
  if (!Number.isFinite(frameTime) || frameTime < LIMITS.minFrameTime || frameTime > LIMITS.maxFrameTime) fail('The animation has a frame time that is not valid.');
}

function finishJoints(joints) {
  if (joints.length === 0) fail('The animation has no joints.');
  if (joints.length > LIMITS.joints) fail(`The animation has more than ${LIMITS.joints} joints.`);
  let count = 0;
  const depth = [];
  for (let i = 0; i < joints.length; i++) {
    const j = joints[i];
    j.first = count;
    count += j.channels.length;
    depth[i] = j.parent < 0 ? 1 : depth[j.parent] + 1;
    if (depth[i] > LIMITS.depth) fail('The joint tree is too deep.');
  }
  return count;
}

// ---- BVH

export function parseBvh(text) {
  const tokens = text.split(/\s+/).filter(Boolean);
  let at = 0;
  const next = () => { if (at >= tokens.length) fail('The BVH file ends too early.'); return tokens[at++]; };
  const num = (what) => {
    const t = next();
    if (!/^[-+]?(\d+\.?\d*|\.\d+)([eE][-+]?\d+)?$/.test(t)) fail(`The BVH file has "${t.slice(0, 20)}" where a number belongs (${what}).`);
    return checkNumber(Number(t), what);
  };
  if (next().toUpperCase() !== 'HIERARCHY') fail('This is not a BVH file: it must start with HIERARCHY.');
  const joints = [];
  const stack = [];
  if (next().toUpperCase() !== 'ROOT') fail('The BVH file has no ROOT joint.');
  joints.push({ name: checkName(next()), parent: -1, offset: [0, 0, 0], channels: [], end: false });
  if (next() !== '{') fail('The BVH file is missing a "{".');
  stack.push(0);
  while (stack.length) {
    const t = next();
    const cur = stack[stack.length - 1];
    const up = t.toUpperCase();
    if (up === 'OFFSET') {
      joints[cur].offset = [num('offset'), num('offset'), num('offset')];
    } else if (up === 'CHANNELS') {
      const n = num('channel count');
      if (!Number.isInteger(n) || n < 0 || n > 6) fail('A joint has too many channels.');
      const list = [];
      for (let i = 0; i < n; i++) list.push(next());
      joints[cur].channels = checkChannels(list);
    } else if (up === 'JOINT' || up === 'END') {
      if (joints[cur].end) fail('An End Site cannot have joints below it.');
      const end = up === 'END';
      const name = end ? (next(), joints[cur].name + ' end') : checkName(next());
      if (joints.length >= LIMITS.joints) fail(`The animation has more than ${LIMITS.joints} joints.`);
      if (next() !== '{') fail('The BVH file is missing a "{".');
      joints.push({ name, parent: cur, offset: [0, 0, 0], channels: [], end });
      stack.push(joints.length - 1);
      if (stack.length > LIMITS.depth) fail('The joint tree is too deep.');
    } else if (t === '}') {
      stack.pop();
    } else {
      fail(`The BVH file has "${t.slice(0, 20)}" where it does not belong.`);
    }
  }
  if (next().toUpperCase() !== 'MOTION') fail('The BVH file has no MOTION part.');
  if (next().toUpperCase() !== 'FRAMES:') fail('The BVH file has no "Frames:" line.');
  const frames = num('frames');
  if (next().toUpperCase() !== 'FRAME' || next().toUpperCase() !== 'TIME:') fail('The BVH file has no "Frame Time:" line.');
  const frameTime = num('frame time');
  checkTiming(frames, frameTime);
  const count = finishJoints(joints);
  if (tokens.length - at < frames * count) fail('The BVH file has fewer numbers than its frames need. It may be cut off.');
  const values = new Float64Array(frames * count);
  for (let i = 0; i < values.length; i++) values[i] = num('motion');
  return { kind: 'bvh', joints, channelCount: count, frames, frameTime, values };
}

// a number with at most `digits` decimals and no trailing zeros
function short(v, digits) {
  let s = v.toFixed(digits);
  if (s.indexOf('.') >= 0) s = s.replace(/0+$/, '').replace(/\.$/, '');
  return s === '-0' ? '0' : s;
}

export function writeBvh(anim) {
  const out = ['HIERARCHY'];
  const children = anim.joints.map(() => []);
  anim.joints.forEach((j, i) => { if (j.parent >= 0) children[j.parent].push(i); });
  const walk = (i, pad) => {
    const j = anim.joints[i];
    if (j.end) out.push(pad + 'End Site');
    else out.push(pad + (j.parent < 0 ? 'ROOT ' : 'JOINT ') + j.name);
    out.push(pad + '{');
    out.push(pad + '\tOFFSET ' + j.offset.map((v) => short(v, 4)).join(' '));
    if (!j.end) out.push(pad + '\tCHANNELS ' + j.channels.length + (j.channels.length ? ' ' + j.channels.join(' ') : ''));
    for (const c of children[i]) walk(c, pad + '\t');
    out.push(pad + '}');
  };
  walk(0, '');
  out.push('MOTION', 'Frames: ' + anim.frames, 'Frame Time: ' + short(anim.frameTime, 6));
  for (let f = 0; f < anim.frames; f++) {
    const row = [];
    for (let c = 0; c < anim.channelCount; c++) row.push(short(anim.values[f * anim.channelCount + c], 2));
    out.push(row.join(' '));
  }
  return out.join('\n') + '\n';
}

// ---- .dingle (key frames only; the frames in between as the program computes them, src/easing.h)

const PRESETS = { 'linear': 0, 'ease-in': 1, 'ease-out': 2, 'ease-in-out': 3, 'ease-out-overshoot': 4, 'constant': 5 };
const EVEN = 0, SLOW_START = 1, SLOW_FINISH = 2, BOTH = 3, OVERSHOOT = 4, HOLD = 5;

function bezierPoints(curve) {
  const p = curve.points;
  if (!Array.isArray(p) || p.length !== 4 || !p.every((v) => typeof v === 'number' && Number.isFinite(v))) return null;
  if (p[0] < 0 || p[0] > 1 || p[2] < 0 || p[2] > 1 || p[1] < -0.5 || p[1] > 1.5 || p[3] < -0.5 || p[3] > 1.5) return null;
  return p;
}

// Easing::segmentValue and Easing::customSegmentValue
export function segmentValue(key, target, from, to, steps, pos) {
  if (from === to) return from;
  const curve = key.curve && typeof key.curve === 'object' ? key.curve : null;
  if (curve && curve.type === 'bezier') {
    const p = bezierPoints(curve);
    if (p) {
      if (steps < 1) steps = 1;
      if (pos <= 0) return from;
      if (pos >= steps) return to;
      const t = pos / steps;
      const coord = (a, b, u) => { const v = 1 - u; return 3 * v * v * u * a + 3 * v * u * u * b + u * u * u; };
      let low = 0, high = 1;
      for (let i = 0; i < 64; i++) { const mid = (low + high) / 2; if (coord(p[0], p[2], mid) < t) low = mid; else high = mid; }
      return from + (to - from) * coord(p[1], p[3], (low + high) / 2);
    }
  }
  let preset;
  if (curve) preset = Object.prototype.hasOwnProperty.call(PRESETS, curve.type) ? PRESETS[curve.type] : EVEN;
  else preset = key.easeOut && target.easeIn ? BOTH : key.easeOut ? SLOW_START : target.easeIn ? SLOW_FINISH : EVEN;
  if (preset === HOLD) return pos >= steps ? to : from;
  if (preset === OVERSHOOT) {
    if (pos <= 0) return from;
    if (pos >= steps) return to;
    const u = pos / steps - 1;
    return from + (to - from) * (1 + 2.5 * u * u * u + 1.5 * u * u);
  }
  const slowStart = preset === SLOW_START || preset === BOTH;
  const slowFinish = preset === SLOW_FINISH || preset === BOTH;
  const half = Math.floor(steps / 2);
  if ((pos <= half && slowStart) || (pos > half && slowFinish)) return from + (0.5 - Math.cos((3.1415 / steps) * pos) / 2) * (to - from);
  return from + ((to - from) / steps) * pos;
}

const isObject = (v) => v !== null && typeof v === 'object' && !Array.isArray(v);

export function parseDingle(text) {
  let doc;
  try { doc = JSON.parse(text); } catch { fail('This .dingle file is not valid JSON.'); }
  if (!isObject(doc) || doc.format !== 'dingle') fail('This is not a .dingle file.');
  if (!Number.isInteger(doc.version) || doc.version < 1) fail('This .dingle file has no valid version.');
  if (doc.version > 1) fail('This file was made by a newer version of PinglyMotion. Please update.');
  if (!isObject(doc.timing)) fail('This .dingle file has no timing.');
  const frames = doc.timing.frames, frameTime = doc.timing.frameTime;
  checkTiming(frames, frameTime);
  if (!Array.isArray(doc.skeleton)) fail('This .dingle file has no skeleton.');
  if (doc.skeleton.length > LIMITS.joints) fail(`The animation has more than ${LIMITS.joints} joints.`);
  const joints = doc.skeleton.map((s, i) => {
    if (!isObject(s)) fail('A joint in the skeleton is not valid.');
    const parent = s.parent;
    if (i === 0 ? parent !== -1 : !(Number.isInteger(parent) && parent >= 0 && parent < i)) fail('The joint tree is not valid.');
    if (!Array.isArray(s.offset) || s.offset.length !== 3) fail('A joint has no valid offset.');
    const end = s.kind === 'endsite';
    if (i === 0 && s.kind !== 'root') fail('The first joint must be the root.');
    if (i > 0 && s.kind !== 'joint' && !end) fail('A joint has a kind that is not valid.');
    const channels = checkChannels(s.channels === undefined && end ? [] : s.channels);
    if (end && channels.length) fail('An end site cannot have channels.');
    return { name: checkName(s.name), parent, offset: s.offset.map((v) => checkNumber(v, 'offset')), channels, end };
  });
  joints.forEach((j) => { if (j.parent >= 0 && joints[j.parent].end) fail('An end site cannot have joints below it.'); });
  const count = finishJoints(joints);
  const values = new Float64Array(frames * count);
  if (!Array.isArray(doc.tracks)) fail('This .dingle file has no tracks.');
  const done = new Set();
  for (const track of doc.tracks) {
    if (!isObject(track) || !Number.isInteger(track.joint) || track.joint < 0 || track.joint >= joints.length || done.has(track.joint)) fail('A track is not valid.');
    done.add(track.joint);
    const j = joints[track.joint];
    const rot = j.channels.map((c, k) => [c, k]).filter(([c]) => c.endsWith('rotation'));
    const pos = j.channels.map((c, k) => [c, k]).filter(([c]) => c.endsWith('position'));
    for (const [list, cols] of [[track.rotation, rot], [track.position, pos]]) {
      if (cols.length === 0) continue;
      if (!Array.isArray(list) || list.length === 0 || list.length > LIMITS.frames) fail('A track has no valid keys.');
      let last = -1;
      for (const key of list) {
        if (!isObject(key) || !Number.isInteger(key.frame) || key.frame <= last || key.frame >= frames) fail('A track has keys that are not valid.');
        if (!Array.isArray(key.values) || key.values.length !== cols.length) fail('A key has the wrong number of values.');
        key.values.forEach((v) => checkNumber(v, 'key'));
        last = key.frame;
      }
      if (list[0].frame !== 0) fail('A track has no key at frame 0.');
      cols.forEach(([, k], ci) => {
        const col = j.first + k;
        for (let n = 0; n < list.length; n++) {
          const a = list[n], b = list[n + 1];
          const end = b ? b.frame : frames;
          for (let f = a.frame; f < end; f++) {
            values[f * count + col] = b ? segmentValue(a, b, a.values[ci], b.values[ci], b.frame - a.frame, f - a.frame) : a.values[ci];
          }
        }
      });
    }
  }
  joints.forEach((j, i) => { if (j.channels.length && !done.has(i)) fail('A joint with channels has no track.'); });
  return { kind: 'dingle', joints, channelCount: count, frames, frameTime, values, doc };
}

// The .dingle text that goes into a link: only what plays the animation. Props (which can hold a file path on
// your computer), the camera, extensions and the program version are left out; numbers are rounded to 0.001.
export function trimDingle(doc) {
  const round = (v) => Number(short(v, 3));
  const key = (k) => {
    const o = { frame: k.frame, values: k.values.map(round) };
    if (k.easeIn) o.easeIn = true;
    if (k.easeOut) o.easeOut = true;
    if (isObject(k.curve) && typeof k.curve.type === 'string') {
      o.curve = { type: k.curve.type };
      if (k.curve.type === 'bezier' && Array.isArray(k.curve.points)) o.curve.points = k.curve.points.slice(0, 4);
    }
    return o;
  };
  const out = { format: 'dingle', version: 1, timing: { frames: doc.timing.frames, frameTime: doc.timing.frameTime } };
  if (doc.figure === 'male' || doc.figure === 'female') out.figure = doc.figure;
  if (typeof doc.scale === 'number' && Number.isFinite(doc.scale)) out.scale = doc.scale;
  if (isObject(doc.loop) && Number.isInteger(doc.loop.in) && Number.isInteger(doc.loop.out)) out.loop = { in: doc.loop.in, out: doc.loop.out };
  out.skeleton = doc.skeleton.map((s) => {
    const o = { name: s.name, kind: s.kind, parent: s.parent, offset: s.offset.map((v) => Number(short(v, 4))) };
    if (Array.isArray(s.channels)) o.channels = s.channels;
    return o;
  });
  out.tracks = doc.tracks.map((t) => {
    const o = { joint: t.joint };
    if (Array.isArray(t.rotation)) o.rotation = t.rotation.map(key);
    if (Array.isArray(t.position)) o.position = t.position.map(key);
    return o;
  });
  return JSON.stringify(out);
}

// The animation in a text: a .dingle file (JSON) or a BVH file
export function parseText(text) {
  const t = text.replace(/^﻿/, '').trimStart();
  if (t.startsWith('{')) return parseDingle(t);
  if (/^HIERARCHY\b/i.test(t)) return parseBvh(t);
  fail('Only .dingle and .bvh animations can be shared. Save your animation from PinglyMotion first.');
}

// The text that goes into a link for a chosen file
export function linkText(anim) {
  return anim.kind === 'dingle' ? trimDingle(anim.doc) : writeBvh(anim);
}

// ---------------------------------------------------------------- the figure

function rotation(axis, deg) {
  const a = (deg * Math.PI) / 180, c = Math.cos(a), s = Math.sin(a);
  if (axis === 'X') return [1, 0, 0, 0, c, -s, 0, s, c];
  if (axis === 'Y') return [c, 0, s, 0, 1, 0, -s, 0, c];
  return [c, -s, 0, s, c, 0, 0, 0, 1];
}
function mul(a, b) {
  const r = new Array(9);
  for (let i = 0; i < 3; i++) for (let j = 0; j < 3; j++) r[i * 3 + j] = a[i * 3] * b[j] + a[i * 3 + 1] * b[3 + j] + a[i * 3 + 2] * b[6 + j];
  return r;
}
function apply(m, v) {
  return [m[0] * v[0] + m[1] * v[1] + m[2] * v[2], m[3] * v[0] + m[4] * v[1] + m[5] * v[2], m[6] * v[0] + m[7] * v[1] + m[8] * v[2]];
}

// world positions of every joint at one frame (BVH order: offset, then the position channels, then the
// rotations in the listed order)
export function pose(anim, frame) {
  const n = anim.joints.length;
  const rot = new Array(n), pos = new Array(n);
  const base = frame * anim.channelCount;
  for (let i = 0; i < n; i++) {
    const j = anim.joints[i];
    let local = [1, 0, 0, 0, 1, 0, 0, 0, 1];
    const t = j.offset.slice();
    j.channels.forEach((c, k) => {
      const v = anim.values[base + j.first + k];
      if (c.endsWith('position')) t['XYZ'.indexOf(c[0])] += v;
      else local = mul(local, rotation(c[0], v));
    });
    if (j.parent < 0) { rot[i] = local; pos[i] = t; } else {
      const pr = rot[j.parent], pp = pos[j.parent];
      const w = apply(pr, t);
      pos[i] = [pp[0] + w[0], pp[1] + w[1], pp[2] + w[2]];
      rot[i] = mul(pr, local);
    }
  }
  return pos;
}

function bounds(anim) {
  let lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity];
  const step = Math.max(1, Math.floor(anim.frames / 200));
  for (let f = 0; f < anim.frames; f += step) {
    for (const p of pose(anim, f)) for (let a = 0; a < 3; a++) { lo[a] = Math.min(lo[a], p[a]); hi[a] = Math.max(hi[a], p[a]); }
  }
  return { lo, hi };
}

// ---------------------------------------------------------------- the page

function el(id) { return document.getElementById(id); }

function setupPage() {
  const page = el('share');
  const viewer = el('viewer'), message = el('message');
  const canvas = el('figure'), ctx = canvas.getContext('2d');
  const playBtn = el('play'), time = el('time'), timeLabel = el('time-label'), info = el('info');
  const download = el('download');
  const reduced = window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches;
  let anim = null, box = null, frame = 0, playing = false, yaw = 0.5, start = 0, startFrame = 0, raf = 0, fileText = '';

  function say(text, kind) {
    message.textContent = text;
    message.hidden = !text;
    message.className = 'share-message' + (kind ? ' ' + kind : '');
  }

  function colours() {
    const cs = getComputedStyle(page);
    return { ink: cs.getPropertyValue('--accent').trim() || '#1F63C9', floor: cs.getPropertyValue('--border').trim() || '#7A808A' };
  }

  function draw() {
    if (!anim) return;
    const dpr = window.devicePixelRatio || 1;
    const w = canvas.clientWidth, h = canvas.clientHeight;
    if (canvas.width !== Math.round(w * dpr) || canvas.height !== Math.round(h * dpr)) { canvas.width = Math.round(w * dpr); canvas.height = Math.round(h * dpr); }
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.clearRect(0, 0, w, h);
    const { ink, floor } = colours();
    const c = Math.cos(yaw), s = Math.sin(yaw);
    const mid = [(box.lo[0] + box.hi[0]) / 2, (box.lo[1] + box.hi[1]) / 2, (box.lo[2] + box.hi[2]) / 2];
    const size = Math.max(box.hi[0] - box.lo[0], box.hi[1] - box.lo[1], box.hi[2] - box.lo[2], 1e-6);
    const scale = (Math.min(w, h) * 0.8) / size;
    // turn around the up axis (Y), then a small look from above
    const proj = (p) => {
      const x = p[0] - mid[0], y = p[1] - mid[1], z = p[2] - mid[2];
      const rx = c * x + s * z, rz = -s * x + c * z;
      return [w / 2 + rx * scale, h / 2 - (y * 0.97 - rz * 0.24) * scale];
    };
    // the floor: an ellipse under the lowest point
    ctx.strokeStyle = floor; ctx.lineWidth = 1;
    const fy = h / 2 - (box.lo[1] - mid[1]) * 0.97 * scale;
    ctx.beginPath(); ctx.ellipse(w / 2, fy, size * scale * 0.45, size * scale * 0.11, 0, 0, Math.PI * 2); ctx.stroke();
    const pts = pose(anim, frame).map(proj);
    ctx.strokeStyle = ink; ctx.fillStyle = ink; ctx.lineCap = 'round'; ctx.lineWidth = 3;
    ctx.beginPath();
    anim.joints.forEach((j, i) => { if (j.parent >= 0) { ctx.moveTo(pts[j.parent][0], pts[j.parent][1]); ctx.lineTo(pts[i][0], pts[i][1]); } });
    ctx.stroke();
    anim.joints.forEach((j, i) => { if (!j.end) { ctx.beginPath(); ctx.arc(pts[i][0], pts[i][1], 2.5, 0, Math.PI * 2); ctx.fill(); } });
    canvas.setAttribute('data-frame', String(frame));
    time.value = String(frame);
    timeLabel.textContent = `${(frame * anim.frameTime).toFixed(2)} s of ${(anim.frames * anim.frameTime).toFixed(2)} s`;
  }

  function tick(now) {
    if (!playing) return;
    const f = startFrame + Math.floor((now - start) / 1000 / anim.frameTime);
    frame = f % anim.frames;
    draw();
    raf = requestAnimationFrame(tick);
  }

  function setPlaying(on) {
    playing = on && !!anim && anim.frames > 1;
    playBtn.textContent = playing ? 'Pause' : 'Play';
    viewer.setAttribute('data-playing', String(playing));
    cancelAnimationFrame(raf);
    if (playing) { start = performance.now(); startFrame = frame; raf = requestAnimationFrame(tick); }
  }

  function show(a, text) {
    anim = a; fileText = text; box = bounds(a); frame = 0;
    time.max = String(a.frames - 1);
    time.disabled = a.frames < 2;
    playBtn.disabled = a.frames < 2;
    const jointCount = a.joints.filter((j) => !j.end).length;
    info.textContent = `${a.frames} frames, ${(a.frames * a.frameTime).toFixed(2)} seconds, ${jointCount} joints (${a.kind === 'dingle' ? '.dingle' : 'BVH'}).`;
    download.textContent = a.kind === 'dingle' ? 'Download as .dingle' : 'Download as .bvh';
    viewer.hidden = false;
    draw();
    setPlaying(!reduced);
    viewer.setAttribute('data-ready', 'true');
  }

  async function openHash() {
    const h = location.hash.slice(1);
    if (!h.startsWith(PREFIX)) {
      setPlaying(false); anim = null; viewer.hidden = true; viewer.removeAttribute('data-ready');
      say(h ? 'This link does not hold an animation that this page can play.' : '', h ? 'error' : '');
      page.setAttribute('data-state', h ? 'error' : 'empty');
      return;
    }
    try {
      const text = await unpack(h.slice(PREFIX.length));
      say('');
      show(parseText(text), text);
      page.setAttribute('data-state', 'playing');
    } catch (e) {
      setPlaying(false); anim = null; viewer.hidden = true; viewer.removeAttribute('data-ready');
      say(e instanceof ShareError ? e.message : 'This link could not be opened.', 'error');
      page.setAttribute('data-state', 'error');
    }
  }

  playBtn.addEventListener('click', () => setPlaying(!playing));
  time.addEventListener('input', () => { setPlaying(false); frame = Number(time.value) || 0; draw(); });
  el('turn-left').addEventListener('click', () => { yaw -= Math.PI / 8; draw(); });
  el('turn-right').addEventListener('click', () => { yaw += Math.PI / 8; draw(); });
  let dragX = null;
  canvas.addEventListener('pointerdown', (e) => { dragX = e.clientX; canvas.setPointerCapture(e.pointerId); });
  canvas.addEventListener('pointermove', (e) => { if (dragX === null) return; yaw += (e.clientX - dragX) * 0.01; dragX = e.clientX; draw(); });
  canvas.addEventListener('pointerup', () => { dragX = null; });
  canvas.addEventListener('pointercancel', () => { dragX = null; });
  download.addEventListener('click', () => {
    if (!anim) return;
    const a = document.createElement('a');
    a.href = URL.createObjectURL(new Blob([fileText], { type: 'text/plain' }));
    a.download = anim.kind === 'dingle' ? 'shared-animation.dingle' : 'shared-animation.bvh';
    document.body.appendChild(a); a.click(); a.remove();
    setTimeout(() => URL.revokeObjectURL(a.href), 1000);
  });
  window.addEventListener('resize', draw);
  new MutationObserver(draw).observe(document.documentElement, { attributes: true, attributeFilter: ['data-theme'] });
  if (window.matchMedia) window.matchMedia('(prefers-color-scheme: dark)').addEventListener('change', draw);
  window.addEventListener('hashchange', openHash);

  // ---- make a link
  const file = el('file'), out = el('link-out'), linkBox = el('link'), length = el('link-length'), warn = el('link-warn');
  const makeMsg = el('make-message'), copy = el('copy'), openLink = el('open-link');
  file.addEventListener('change', async () => {
    out.hidden = true; makeMsg.hidden = true;
    const f = file.files && file.files[0];
    if (!f) return;
    try {
      if (f.size > LIMITS.fileBytes) fail('This file is too big for a link.');
      const text = linkText(parseText(await f.text()));
      const data = await pack(text);
      if (data.length > LIMITS.linkChars) fail('The animation is too long for a link. Share a shorter piece, or send the file itself.');
      const url = location.origin + location.pathname + '#' + PREFIX + data;
      linkBox.value = url;
      openLink.href = '#' + PREFIX + data;
      length.textContent = `The link is ${url.length.toLocaleString('en')} characters long.`;
      warn.textContent = url.length > WARN_CHAT
        ? 'This link is too long for many chat programs and for Second Life chat. Send it by email or in a document.'
        : url.length > WARN_SL_CHAT ? 'This link is too long for Second Life chat (about 1,000 characters). Send it in a notecard, by email or in a chat program.' : '';
      warn.hidden = !warn.textContent;
      out.hidden = false;
      out.setAttribute('data-ready', 'true');
    } catch (e) {
      makeMsg.textContent = e instanceof ShareError ? e.message : 'This file could not be read.';
      makeMsg.hidden = false;
    }
  });
  copy.addEventListener('click', async () => {
    const note = el('copy-note');
    try { await navigator.clipboard.writeText(linkBox.value); note.textContent = 'Copied.'; } catch {
      linkBox.select(); note.textContent = 'Press Ctrl+C to copy the selected link.';
    }
  });

  page.setAttribute('data-js', 'true');
  openHash();
}

if (typeof document !== 'undefined' && document.getElementById('share')) setupPage();
