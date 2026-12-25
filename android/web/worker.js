/* worker.js — Runs the engine beside the interface, so that nothing gets stuck.
 *
 * exports: messages: load, mask, other, faces, blob, render, cut, histogram, thumbs,
 *          previews, box, part, remove, removed, piece, edge, look, lean
 * used_by: photo.js
 * related: engine/people.c, engine/fix.c
 * rules:   levels: 0 while a finger moves, 1 the preview, 2 every pixel.
 *          What was calculated before the tool that is being changed is kept.
 *          Memory of the engine can grow and move: never keep a view of it.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */
import { steps, LOOKS, LUT_SIZE } from './tools.js';
import { FX, JOBS, areaOf, frame } from './faces.js';

let E, levels = [], kept = {}, mask = null, masks = {}, other = null, faces = [], blobs = new Map(), necks = {}, job = null;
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

const floats = (data) => { const p = E.mem(data.length * 4); new Float32Array(E.memory.buffer).set(data, p >> 2); return p; };
const scale = (lv) => levels[lv].w / levels[2].w;

/* What a brush went over, as a mask of only that part: { x, y, w, h, data }.
 * soft: how much of the width of the brush is blurred. base: a mask to begin with */
function brushed(strokes, k, W, H, soft, base) {
  let x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
  for (const s of strokes) { const r = s.w * k * (.5 + soft) + 2; for (let i = 0; i < s.p.length; i += 2) { x0 = Math.min(x0, s.p[i] * k - r); x1 = Math.max(x1, s.p[i] * k + r); y0 = Math.min(y0, s.p[i + 1] * k - r); y1 = Math.max(y1, s.p[i + 1] * k + r); } }
  if (base) { x0 = Math.min(x0, base.x); y0 = Math.min(y0, base.y); x1 = Math.max(x1, base.x + base.w); y1 = Math.max(y1, base.y + base.h); }
  x0 = Math.max(0, Math.floor(x0)); y0 = Math.max(0, Math.floor(y0)); x1 = Math.min(W, Math.ceil(x1)); y1 = Math.min(H, Math.ceil(y1));
  if (x1 <= x0 || y1 <= y0) return null;
  const w = x1 - x0, h = y1 - y0, c = new OffscreenCanvas(w, h).getContext('2d', { willReadFrequently: true }), data = new Uint8Array(w * h);
  if (base) { const i = new ImageData(base.w, base.h); for (let n = 0; n < base.data.length; n++) i.data[4 * n + 3] = base.data[n]; c.putImageData(i, base.x - x0, base.y - y0); }
  c.lineCap = c.lineJoin = 'round'; c.translate(-x0, -y0); c.scale(k, k);
  for (const s of strokes) {
    c.globalCompositeOperation = s.a === 0 ? 'destination-out' : 'source-over'; c.lineWidth = Math.max(s.w * (1 - soft), .8 / k); c.filter = soft * s.w * k > 1 ? `blur(${soft * s.w * k / 2}px)` : 'none';
    c.beginPath(); c.moveTo(s.p[0], s.p[1]); for (let i = 2; i < s.p.length; i += 2) c.lineTo(s.p[i], s.p[i + 1]); if (s.p.length < 4) c.lineTo(s.p[0] + .01, s.p[1]); c.stroke();
  }
  const a = c.getImageData(0, 0, w, h).data; for (let n = 0; n < data.length; n++) data[n] = a[4 * n + 3];
  return { x: x0, y: y0, w, h, data };
}

/* retouching: one after the other, each sees what the ones before it did */
const MARKS = { light: 0, dark: 1, color: 2, gray: 3, blur: 4, sharp: 5, erase: 6, red: 7 };
function fix(p, f, lv) {
  const { w, h } = levels[lv], k = scale(lv), L = Math.max(w, h);
  if (f.k === 'patch') { const b = blobs.get(f.id); if (!b) return p; const q = give(b.data); E.stamp(p, w, h, q, b.w, b.h, f.x * k, f.y * k, f.s * k); E.release(q); return p; }
  if (f.k === 'moved') { const m = turned(f, k, w, h); if (m) { const q = give(m.data); E.stamp(p, w, h, q, m.w, m.h, m.x, m.y, 1); E.release(q); } return p; }
  if (f.k === 'push') { const b = blobs.get(f.id); if (!b) return p; const q = E.mem(w * h * 4), d = floats(b.data); E.push(p, q, w, h, d, b.w, b.h); E.release(d); E.release(p); return q; }
  if (f.k === 'smudge') { for (const s of f.s) { const q = floats(s.p.map((v) => v * k)); E.smudge(p, w, h, q, s.p.length / 2, s.w * k / 2, .5 + f.v / 205); E.release(q); } return p; }
  const m = brushed(f.s, k, w, h, f.k === 'shade' ? .15 : f.k === 'red' ? .15 : f.k === 'copy' ? .22 : f.k === 'erase' ? .1 : .3); if (!m) return p;
  /* the light of a new place is measured around it */
  if (f.k === 'copy' && f.blend) { const n = Math.ceil(L / 130), x = Math.max(0, m.x - n), y = Math.max(0, m.y - n), W = Math.min(w, m.x + m.w + n) - x, H = Math.min(h, m.y + m.h + n) - y, d = new Uint8Array(W * H); for (let r = 0; r < m.h; r++) d.set(m.data.subarray(r * m.w, (r + 1) * m.w), (r + m.y - y) * W + m.x - x); Object.assign(m, { x, y, w: W, h: H, data: d }); }
  const q = give(m.data);
  if (f.k === 'copy') E.copy(p, w, h, q, m.x, m.y, m.w, m.h, Math.round(f.dx * k), Math.round(f.dy * k), f.blend ? 1 : 0);
  /* three times, the rim of the shadow is not gone at once */
  else if (f.k === 'shade') for (let i = 0; i < 3; i++) E.unshade(p, w, h, q, m.x, m.y, m.w, m.h, f.v / 100, i);
  else E.mark(p, w, h, q, m.x, m.y, m.w, m.h, MARKS[f.k], f.k === 'red' ? .4 : f.v / 100, f.k === 'blur' ? Math.max(.6, L * f.v / 6000) : Math.max(.7, L / 1500));
  E.release(q);
  return p;
}

/* something that was cut out and put somewhere else: its middle, its width and its turn */
const canvases = new Map();
function turned(f, k, W, H) {
  const b = blobs.get(f.id); if (!b) return null;
  if (!canvases.has(f.id)) { const c = new OffscreenCanvas(b.w, b.h); c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(b.data), b.w, b.h), 0, 0); canvases.set(f.id, c); if (canvases.size > 4) canvases.delete(canvases.keys().next().value); }
  const z = f.size / b.w * k, a = f.r * Math.PI / 180, co = Math.abs(Math.cos(a)), si = Math.abs(Math.sin(a)), rw = (b.w * co + b.h * si) * z / 2 + 1, rh = (b.w * si + b.h * co) * z / 2 + 1;
  const x = Math.max(0, Math.floor(f.x * k - rw)), y = Math.max(0, Math.floor(f.y * k - rh)), w = Math.min(W, Math.ceil(f.x * k + rw)) - x, h = Math.min(H, Math.ceil(f.y * k + rh)) - y; if (w < 1 || h < 1) return null;
  const c = new OffscreenCanvas(w, h).getContext('2d'); c.imageSmoothingQuality = 'high'; c.translate(f.x * k - x, f.y * k - y); c.rotate(a); c.scale(z, z); c.drawImage(canvases.get(f.id), -b.w / 2, -b.h / 2);
  return { x, y, w, h, data: c.getImageData(0, 0, w, h).data };
}
/* what is in a mask, cut out of the photo as it is now */
function piece({ doc, area: m }) {
  const { w, h, data } = levels[2]; let p = give(data); if (!(doc.hid || {}).fix) for (const f of doc.fix || []) p = fix(p, f, 2);
  const s = give(m.data), t = E.mem(w * h); E.refine(s, m.w, m.h, p, t, w, h, Math.max(2, Math.max(m.w, m.h) / 160), 0, .16);
  const a = take(t, w * h); E.release(s); E.release(t); const r = crop(take(p, w * h * 4), a, w, h); E.release(p); return r;
}
function crop(rgb, a, w, h) {
  let x0 = w, y0 = h, x1 = -1, y1 = -1; for (let y = 0, i = 0; y < h; y++) for (let x = 0; x < w; x++, i++) if (a[i] > 12) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; y1 = y; }
  if (x1 < 0) return {}; const W = x1 - x0 + 1, H = y1 - y0 + 1, out = new Uint8Array(W * H * 4);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) { const i = (y + y0) * w + x + x0, o = 4 * (y * W + x); out[o] = rgb[4 * i]; out[o + 1] = rgb[4 * i + 1]; out[o + 2] = rgb[4 * i + 2]; out[o + 3] = a[i] < 13 ? 0 : a[i]; }
  return { x: x0, y: y0, w: W, h: H, data: out };
}
/* How much the horizon or the walls lean, in degrees: most lines of a photo should be level or
 * upright. 0 if there is no clear answer */
function lean() {
  const { w, h, data } = levels[0], n = w * h, g = new Float32Array(n), J = [0, 1, 2].map(() => new Float32Array(n)), bins = new Float64Array(301); for (let i = 0; i < n; i++) g[i] = .3 * data[4 * i] + .59 * data[4 * i + 1] + .11 * data[4 * i + 2];
  for (let y = 1; y < h - 1; y++) for (let x = 1; x < w - 1; x++) {
    const i = y * w + x, dx = g[i + 1 - w] + 2 * g[i + 1] + g[i + 1 + w] - g[i - 1 - w] - 2 * g[i - 1] - g[i - 1 + w], dy = g[i + w - 1] + 2 * g[i + w] + g[i + w + 1] - g[i - w - 1] - 2 * g[i - w] - g[i - w + 1];
    J[0][i] = dx * dx; J[1][i] = dy * dy; J[2][i] = dx * dy;
  }
  /* lines go on for a while, grass and hair do not: only places count where all neighbors agree */
  const r = Math.max(3, Math.round(Math.max(w, h) / 120)), sum = J.map((p) => { const t = new Float64Array((w + 1) * (h + 1)); for (let y = 0; y < h; y++) { let q = 0; for (let x = 0; x < w; x++) { q += p[y * w + x]; t[(y + 1) * (w + 1) + x + 1] = t[y * (w + 1) + x + 1] + q; } } return (x, y) => t[(y + r + 1) * (w + 1) + x + r + 1] - t[(y - r) * (w + 1) + x + r + 1] - t[(y + r + 1) * (w + 1) + x - r] + t[(y - r) * (w + 1) + x - r]; }), m = (2 * r + 1) ** 2;
  let all = 0;
  for (let y = r; y < h - r - 1; y += 2) for (let x = r; x < w - r - 1; x += 2) {
    const a = sum[0](x, y) / m, b = sum[1](x, y) / m, c = sum[2](x, y) / m, d = Math.hypot(a - b, 2 * c), same = d / (a + b + 1); if (a + b < 900 || same < .8) continue;
    let t = .5 * Math.atan2(2 * c, a - b) * 180 / Math.PI; t -= Math.round(t / 90) * 90; const v = (same - .8) * Math.min(Math.sqrt(a + b), 250); all += v; if (Math.abs(t) <= 14.5) bins[Math.round(t * 10) + 150] += v;
  }
  const soft = bins.map((_, i) => { let s = 0; for (let d = -8; d <= 8; d++) s += (bins[i + d] || 0) * (9 - Math.abs(d)) / 9; return s; }), top = soft.indexOf(Math.max(...soft)), v = (top - 150) / 10;
  /* a tenth of all lines within a degree is no chance */
  return all && soft[top] > all * .065 && Math.abs(v) > .15 && Math.abs(v) < 13 ? v : 0;
}

/* a mask that was found or painted, with the edges that are in the photo */
function area(o, lv) {
  const { w, h, data } = levels[lv], b = blobs.get(o.area), n = Math.min(1, 1024 / Math.max(levels[2].w, levels[2].h)), sw = b ? b.w : Math.round(levels[2].w * n), sh = b ? b.h : Math.round(levels[2].h * n);
  let small = b ? b.data : new Uint8Array(sw * sh);
  if (o.s && o.s.length) small = brushed(o.s, sw / levels[2].w, sw, sh, 0, { x: 0, y: 0, w: sw, h: sh, data: small }).data;
  const s = give(small), i = give(data), t = E.mem(w * h);
  E.refine(s, sw, sh, i, t, w, h, Math.max(2, Math.max(sw, sh) / 160), 0, .16);
  const out = take(t, w * h); E.release(s); E.release(i); E.release(t);
  return { x: 0, y: 0, w, h, data: out };
}
/* what the user has changed about it: [to the right, down, size, soft edge], from -1 to 1 */
function changed(m, ar, unit, w, h) {
  if (!ar || !ar.some((v) => v)) return m;
  let l = m.w, r = -1, t = m.h, b = -1;
  for (let y = 0, i = 0; y < m.h; y++) for (let x = 0; x < m.w; x++, i++) if (m.data[i]) { if (x < l) l = x; if (x > r) r = x; if (y < t) t = y; b = y; }
  if (r < l) return m;
  const reach = E.mask_reach(...ar, unit, Math.max(r - l, b - t) + 1), x = Math.max(0, m.x + l - reach), y = Math.max(0, m.y + t - reach), W = Math.min(w, m.x + r + 1 + reach) - x, H = Math.min(h, m.y + b + 1 + reach) - y, big = new Uint8Array(W * H);
  for (let j = t; j <= b; j++) big.set(m.data.subarray(j * m.w + l, j * m.w + r + 1), (j + m.y - y) * W + l + m.x - x);
  const q = give(big); E.move_mask(q, W, H, ...ar, unit); const data = take(q, W * H); E.release(q);
  return { x, y, w: W, h: H, data };
}
function portrait(p, o, lv, where) {
  const { w, h, data } = levels[lv], k = scale(lv), f = faces[o.f] && faces[o.f].map((v) => v * k), n = o.n === 'Color of clothes' ? 8 : JOBS.indexOf(o.n);
  let m, radius = Math.min(levels[2].w, levels[2].h) / 90, color = o.color ? parseInt(o.color.slice(1), 16) : -1;
  if (o.f === -2) m = area(o, lv);
  else if (f) {
    const [x, y, W, H] = areaOf(f, w, h), a = floats(f), t = E.mem(Math.max(1, W * H)); if (W < 1 || H < 1) return p;
    E.part_mask(a, n, t, x, y, W, H); m = { x, y, w: W, h: H, data: take(t, W * H) }; E.release(t); E.release(a);
    if (o.s && o.s.length) m = brushed(o.s, k, w, h, .5, m);
    radius = Math.min(Math.max(.06 * frame(faces[o.f]).size, 2), 80);
  } else if (o.s && o.s.length) m = brushed(o.s, k, w, h, .5);
  if (!m) return p;
  { const g = f || (faces[o.p] && faces[o.p].map((v) => v * k)); m = changed(m, o.ar, g ? frame(g).size : Math.min(w, h) / 5, w, h); }
  if (where) return m;
  if (n === 11 && f) { if (!(o.f in necks)) { const l = levels[1], q = give(l.data), a = floats(faces[o.f].map((v) => v * scale(1))); necks[o.f] = E.neck(q, l.w, l.h, a); E.release(q); E.release(a); } color = necks[o.f]; }
  const q = give(m.data);
  E.portrait(p, w, h, q, m.x, m.y, m.w, m.h, n, Math.max(1, Math.round(radius * k)), o.v / 100, color);
  E.release(q);
  return p;
}
function funny(p, w, h, k, face, o) {
  const amounts = new Float32Array(FX.length), places = new Float32Array(FX.length * 4);
  for (const n in o.a) amounts[FX.indexOf(n)] = o.a[n] / 100;
  for (const n in o.p || {}) places.set(o.p[n], FX.indexOf(n) * 4);
  const f = floats(face.map((v) => v * k)), a = floats(amounts), q = floats(places);
  E.face_fx(p, w, h, f, a, q); E.release(f); E.release(a); E.release(q);
}

/* all that is done to the photo, one after the other: [name to keep it by, how, keep it always] */
function nodes(doc, lv) {
  const { w, h } = levels[lv], hid = doc.hid || {}, out = [];
  if (!hid.fix) (doc.fix || []).forEach((f, i, a) => out.push([f.key, (p) => fix(p, f, lv), i === a.length - 1]));
  if (doc.bg && mask && !hid.bg) out.push([JSON.stringify([doc.bg, mask.id, doc.edge]), (p) => { background(p, doc, lv); return p; }, true]);
  if (!hid.port) (doc.port || []).forEach((o, i, a) => out.push([JSON.stringify([o.n, o.f, o.v, o.color, o.area, o.ar, o.key]), (p) => portrait(p, o, lv), i === a.length - 1]));
  const fun = Object.entries(doc.fun || {}).filter(([i, o]) => faces[i] && Object.values(o.a).some((v) => v));
  if (fun.length && !hid.fun) out.push([JSON.stringify(fun), (p) => { for (const [i, o] of fun) funny(p, w, h, scale(lv), faces[i], o); return p; }, true]);
  return [...out, ...steps(doc, Math.max(w, h)).map(([k, list]) => [k, (p) => run(p, w, h, list)])];
}
function render(doc, lv) {
  const { w, h, data } = levels[lv], n = w * h * 4, all = nodes(doc, lv), keys = ['photo'];
  all.forEach(([k]) => keys.push(keys[keys.length - 1] + '|' + k));
  const old = kept[lv] || {}, now = {};
  let i = keys.length - 1;
  while (i > 0 && !old[keys[i]]) i--;
  let p = give(i ? old[keys[i]] : data);
  for (let j = i; j < all.length; j++) {
    p = all[j][1](p);
    /* the last ones are changed the most */
    if (lv < 2 && (all[j][2] || j >= all.length - 4)) now[keys[j + 1]] = take(p, n);
  }
  if (lv < 2) { for (const k of keys) if (old[k] && !now[k]) now[k] = old[k]; const have = keys.filter((k) => now[k]); while (have.length > 8) delete now[have.shift()]; kept[lv] = now; }
  const out = take(p, n);
  E.release(p);
  return { w, h, data: out };
}

/* Takes something away. First the part around it, for the network, then the patch.
 * What was drawn is small, the fine detail comes from the photo */
function remove({ doc, strokes, area: found }) {
  const { w, h, data } = levels[2]; let x0, y0, x1, y1, small = null;
  let p = give(data); if (!(doc.hid || {}).fix) for (const f of doc.fix || []) p = fix(p, f, 2);
  if (found) {
    const m = give(found.data), k = found.w / w;
    E.grow(m, found.w, found.h, Math.max(2, Math.max(found.w, found.h) / 180) + (E.smeared(p, w, h) ? 7 * k : 0));
    const d = take(m, found.w * found.h), i = new ImageData(found.w, found.h); E.release(m); x0 = y0 = 1e9; x1 = y1 = -1;
    for (let y = 0, n = 0; y < found.h; y++) for (let x = 0; x < found.w; x++, n++) if (d[n]) { i.data[4 * n + 3] = 255; x0 = Math.min(x0, x); x1 = Math.max(x1, x + 1); y0 = Math.min(y0, y); y1 = Math.max(y1, y + 1); }
    small = new OffscreenCanvas(found.w, found.h); small.getContext('2d').putImageData(i, 0, 0);
    [x0, y0, x1, y1] = [x0 / k, y0 / k, x1 / k, y1 / k];
  } else { const b = brushed(strokes, 1, w, h, 0); if (b) { x0 = b.x; y0 = b.y; x1 = b.x + b.w; y1 = b.y + b.h; } }
  if (!(x1 > x0)) { E.release(p); return {}; }
  const long = Math.max(x1 - x0, y1 - y0), tiny = long < 90, wanted = tiny ? long * 3 + 48 : Math.max(long * 2, Math.min(512, w, h)), span = (a, b, most) => { const n = Math.round(Math.min(wanted, most)); return [Math.round(Math.min(Math.max((a + b - n) / 2, 0), most - n)), n]; };
  const [x, cw] = span(x0, x1, w), [y, ch] = span(y0, y1, h), q = Math.min(1, 1800 / Math.max(cw, ch)), W = Math.max(8, Math.round(cw * q)), H = Math.max(8, Math.round(ch * q));
  const piece = (dw, dh) => { const o = E.mem(dw * dh * 4); E.cut(p, w, h, x, y, cw, ch, o, dw, dh); const r = take(o, dw * dh * 4); E.release(o); return r; };
  const hole = (dw, dh) => {
    const c = new OffscreenCanvas(dw, dh).getContext('2d', { willReadFrequently: true }), out = new Uint8Array(dw * dh); c.scale(dw / cw, dh / ch); c.translate(-x, -y);
    if (small) c.drawImage(small, 0, 0, w, h);
    else { c.lineCap = c.lineJoin = 'round'; for (const s of strokes) { c.lineWidth = Math.max(s.w, 1.2 * cw / dw); c.beginPath(); c.moveTo(s.p[0], s.p[1]); for (let i = 2; i < s.p.length; i += 2) c.lineTo(s.p[i], s.p[i + 1]); if (s.p.length < 4) c.lineTo(s.p[0] + .01, s.p[1]); c.stroke(); } }
    const a = c.getImageData(0, 0, dw, dh).data; for (let i = 0; i < out.length; i++) out[i] = a[4 * i + 3] > 90 ? 1 : 0;
    return out;
  };
  const few = Math.min(1, 420 / Math.max(cw, ch)), fw = Math.max(8, Math.round(cw * few)), fh = Math.max(8, Math.round(ch * few));
  job = { x, y, s: cw / W, W, H, data: piece(W, H), hole: hole(W, H), fw, fh, few: piece(fw, fh), fewHole: hole(fw, fh) };
  if (job.fewHole.every((v) => v)) { E.release(p); job = null; return {}; }
  let need = null;
  if (!tiny) { const a = piece(512, 512), m = hole(512, 512); need = new Uint8Array(4 * 512 * 512); for (let i = 0; i < 512 * 512; i++) { for (let c = 0; c < 3; c++) need[c * 512 * 512 + i] = a[4 * i + c]; need[3 * 512 * 512 + i] = m[i] * 255; } }
  E.release(p);
  return { found: true, need };
}
function removed({ out }) {
  const j = job, n = 512 * 512; let d, dw = 512, dh = 512; job = null;
  if (out) { d = new Uint8Array(4 * n); for (let i = 0; i < n; i++) { for (let c = 0; c < 3; c++) d[4 * i + c] = out[c * n + i]; d[4 * i + 3] = 255; } d = give(d); }
  else { d = give(j.few); dw = j.fw; dh = j.fh; const m = give(j.fewHole); E.heal(d, m, dw, dh); E.release(m); }
  const p = give(j.data), m = give(j.hole); E.finish(p, m, j.W, j.H, d, dw, dh);
  const r = { x: j.x, y: j.y, s: j.s, w: j.W, h: j.H, data: take(p, j.W * j.H * 4) }; E.release(p); E.release(m); E.release(d);
  return r;
}

/* small pictures of one face, dressed up in every way */
function previews({ face, names, size }) {
  const { w, h, data } = levels[1], k = scale(1), f = faces[face].map((v) => v * k), F = frame(f), side = Math.round(Math.min(4.5 * F.size, w, h)), at = (c, most) => Math.round(Math.min(Math.max(c - side / 2, 0), most - side));
  const x = at(F.x - .3 * F.d[0], w), y = at(F.y - .3 * F.d[1], h), i = give(data), o = E.mem(size * size * 4); E.cut(i, w, h, x, y, side, side, o, size, size); E.release(i);
  const plain = take(o, size * size * 4), z = size / side, g = f.map((v, n) => (v - (n % 2 ? y : x)) * z); E.release(o);
  return { list: names.map(([n, v]) => { const p = give(plain); if (n) funny(p, size, size, 1, g, { a: { [n]: v } }); const r = take(p, plain.length); E.release(p); return r; }) };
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
    if (m.do === 'load') { levels = m.levels; kept = {}; masks = {}; necks = {}; faces = []; blobs = new Map(); canvases.clear(); mask = other = job = null; }
    else if (m.do === 'mask') { mask = m.mask; if (!mask || !masks[1] || !masks[1].key.startsWith(mask.id + ',')) masks = {}; }
    else if (m.do === 'other') { other = m.picture; kept = {}; }
    else if (m.do === 'faces') { faces = m.list; necks = {}; }
    else if (m.do === 'blob') { if (m.instead) blobs.delete(m.instead); blobs.set(m.name, m.blob); }
    else if (m.do === 'remove') r = remove(m);
    else if (m.do === 'removed') r = removed(m);
    else if (m.do === 'piece') r = piece(m);
    else if (m.do === 'lean') r = { angle: lean() };
    else if (m.do === 'look') { const p = give(m.data), o = E.mem(24); E.look_of(p, m.w, m.h, o); r = { look: Array.from(new Float32Array(E.memory.buffer, o, 6)) }; E.release(p); E.release(o); }
    else if (m.do === 'edge') { const s = give(m.mask.data), i = give(m.data), t = E.mem(m.w * m.h); E.refine(s, m.mask.w, m.mask.h, i, t, m.w, m.h, Math.max(2, Math.max(m.mask.w, m.mask.h) / 160), 0, .16); const a = take(t, m.w * m.h); E.release(s); E.release(i); E.release(t); r = crop(m.data, a, m.w, m.h); }
    else if (m.do === 'previews') r = previews(m);
    else if (m.do === 'part') { const f = faces[m.face], [x, y, w, h] = areaOf(f, levels[2].w, levels[2].h), a = floats(f), t = E.mem(Math.max(1, w * h)); r = { there: !!E.part_mask(a, JOBS.indexOf(m.name), t, x, y, w, h) }; E.release(a); E.release(t); }
    /* the line around the effects, for the moment when they are moved */
    else if (m.do === 'where') {
      const { w, h } = levels[1], data = new Uint8Array(w * h);
for (const o of m.list) { const a = portrait(0, o, 1, true); if (a && a.data) for (let y = 0, i = 0; y < a.h; y++) for (let x = 0; x < a.w; x++, i++) { const q = (y + a.y) * w + x + a.x; if (a.data[i] > data[q]) data[q] = a.data[i]; } }
      r = { line: { w, h, data, line: true } };
    }
    else if (m.do === 'eyes') { const { w, h, data } = levels[1], p = give(data), k = scale(1), a = floats(faces[m.face].map((v) => v * k)); r = { open: E.eyes_open(p, w, h, a) }; E.release(p); E.release(a); }
    else if (m.do === 'box') { const a = floats(faces[m.face]), o = E.mem(24), ok = E.fx_box(a, FX.indexOf(m.name), m.amount / 100, o); r = { box: ok ? Array.from(new Float32Array(E.memory.buffer, o, 6)) : null }; E.release(a); E.release(o); }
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
