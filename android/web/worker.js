/* worker.js — Runs the engine beside the interface, so that nothing gets stuck.
 *
 * exports: messages: load, mask, render, histogram, thumbs
 * used_by: photo.js
 * rules:   levels: 0 while a finger moves, 1 the preview, 2 every pixel.
 *          What was calculated before the tool that is being changed is kept.
 *          Memory of the engine can grow and move: never keep a view of it.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */
import { steps, LOOKS, LUT_SIZE } from './tools.js';

let E, levels = [], kept = {}, mask = null, masks = {}, other = null;
const code = fetch('engine.wasm').then((r) => r.arrayBuffer()).then((b) => WebAssembly.compile(b));
const start = async () => { E = (await WebAssembly.instantiate(await code)).exports; E._initialize(); };
const engine = start();
const u8 = () => new Uint8Array(E.memory.buffer);
const give = (data) => { const p = E.mem(data.length); u8().set(data, p); return p; };
const take = (p, n) => u8().slice(p, p + n);

function background(p, doc, lv) {
  const { w, h } = levels[lv], b = doc.bg, L = Math.max(w, h);
  if (!b || !mask || (doc.hid || {}).bg) return;
  const m = give(soft(doc, lv)), pic = b.kind === 3 && other ? give(cover(other, w, h)) : 0;
  if (b.kind !== 3 || pic) E.background(p, m, pic, w, h, b.kind, b.kind === 0 ? L * b.amount / 3500 : b.amount / 100, b.color || 0);
  E.release(m); if (pic) E.release(pic);
}

/* the mask in the size of the photo, with the edges that are in the photo */
function soft(doc, lv) {
  const { w, h, data } = levels[lv], e = doc.edge || {}, key = [mask.id, e.soft, e.grow].join();
  if (masks[lv] && masks[lv].key === key) return masks[lv].data;
  const s = give(mask.data), i = give(data), o = E.mem(w * h);
  E.refine(s, mask.w, mask.h, i, o, w, h, Math.max(2, Math.max(mask.w, mask.h) / 160), (e.grow || 0) / 220, .08 + (e.soft || 0) / 45);
  const out = take(o, w * h);
  E.release(s); E.release(i); E.release(o);
  if (lv < 2) masks[lv] = { key, data: out };
  return out;
}

/* another picture, as large as needed to cover this one */
function cover(pic, w, h) {
  const c = new OffscreenCanvas(w, h).getContext('2d', { willReadFrequently: true }), k = Math.max(w / pic.width, h / pic.height);
  c.imageSmoothingQuality = 'high';
  c.drawImage(pic, (w - pic.width * k) / 2, (h - pic.height * k) / 2, pic.width * k, pic.height * k);
  return c.getImageData(0, 0, w, h).data;
}

function run(p, w, h, list) {
  let points = [];
  const n = w * h * 4;
  const flush = () => {
    if (!points.length) return;
    let used = 0;
    const ops = E.mem(points.length * 64), f = new Float32Array(points.length * 16);
    points.forEach((o, i) => {
      f[i * 16] = o.op; f[i * 16 + 1] = o.amount ?? 1;
      if (o.lut) {
        const at = E.lut(used) >> 2, t = new Float32Array(E.memory.buffer);
        o.lut.forEach((fn, c) => { for (let x = 0; x <= LUT_SIZE; x++) t[at + c * (LUT_SIZE + 1) + x] = fn(x / LUT_SIZE); });
        f[i * 16 + 2] = used++;
      } else f.set(o.v, i * 16 + 2);
    });
    new Float32Array(E.memory.buffer).set(f, ops >> 2);
    E.points(p, w, h, ops, points.length);
    E.release(ops); points = [];
  };
  for (const s of list) {
    if (!Array.isArray(s)) { points.push(s); if (points.filter((o) => o.lut).length === 15) flush(); continue; }
    flush();
    const [name, ...v] = s;
    if (['denoise', 'lens_blur', 'motion', 'paint', 'lines', 'remap'].includes(name)) {
      const q = E.mem(n);
      E[name](p, q, w, h, ...v); E.release(p); p = q;
    } else E[name](p, w, h, ...v);
  }
  flush();
  return p;
}

function render(doc, lv) {
  const { w, h, data } = levels[lv], n = w * h * 4, nodes = steps(doc, Math.max(w, h));
  const first = 'photo' + JSON.stringify([(doc.hid || {}).bg ? 0 : doc.bg, mask && mask.id, doc.edge]), keys = [first];
  nodes.forEach(([k]) => keys.push(keys[keys.length - 1] + '|' + k));
  const old = kept[lv] || {}, now = {};
  let i = keys.length - 1;
  while (i >= 0 && !old[keys[i]]) i--;
  let p = give(i < 0 ? data : old[keys[i]]);
  if (i < 0) { background(p, doc, lv); i = 0; if (lv < 2) now[first] = take(p, n); }
  for (let j = i; j < nodes.length; j++) {
    p = run(p, w, h, nodes[j][1]);
    /* the last ones are changed the most */
    if (lv < 2 && j >= nodes.length - 5) now[keys[j + 1]] = take(p, n);
  }
  if (lv < 2) { for (const k of keys) if (old[k] && !now[k]) now[k] = old[k]; kept[lv] = now; }
  const out = take(p, n);
  E.release(p);
  return { w, h, data: out };
}

function thumbs(size) {
  const { w, h, data } = levels[0], f = Math.max(w, h) / size, W = Math.max(1, Math.round(w / f)), H = Math.max(1, Math.round(h / f)), s = new Uint8Array(W * H * 4);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) s.set(data.subarray(4 * (Math.floor((y + .5) * f) * w + Math.floor((x + .5) * f))).subarray(0, 4), 4 * (y * W + x));
  return { w: W, h: H, list: LOOKS.map((_, i) => { const p = run(give(s), W, H, [{ op: 4, v: [i] }]), o = take(p, s.length); E.release(p); return o; }) };
}

onmessage = async ({ data: m }) => {
  await engine;
  try {
    let r = {};
    if (m.do === 'load') { levels = m.levels; kept = {}; masks = {}; mask = other = null; }
    else if (m.do === 'mask') { mask = m.mask; if (!mask || !masks[1] || !masks[1].key.startsWith(mask.id + ',')) masks = {}; }
    else if (m.do === 'other') { other = m.picture; kept = {}; }
    else if (m.do === 'render') r = render(m.doc, m.level);
    else if (m.do === 'cut') r = { ...levels[m.level], data: null, mask: soft(m.doc, m.level) };
    else if (m.do === 'thumbs') r = thumbs(m.size);
    else if (m.do === 'histogram') { const { w, h } = levels[1], x = render({ ...m.doc }, 1), p = give(x.data), b = E.mem(4096); E.histogram(p, w, h, b); r = { bins: new Uint32Array(E.memory.buffer.slice(b, b + 4096)) }; E.release(p); E.release(b); }
    postMessage({ id: m.id, ...r }, [r.data, r.mask].filter((x) => x && m.do === 'render').map((x) => x.buffer));
  } catch (e) {
    /* the engine stops when there is no memory left: a new one has all of it again */
    if (e instanceof WebAssembly.RuntimeError) { await start(); e = new Error('memory'); }
    postMessage({ id: m.id, error: String(e && e.message || e) });
  }
};
