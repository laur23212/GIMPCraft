/* photo.js — The photo that is open: its pixels, its document, undo and saving.
 *
 * exports: P (state), doc(), put(), undo(), redo(), openBlob(), openProject(),
 *          preview(), full(), thumbs(), histogram(), cutPicture(),
 *          faces(), addBlob(), removeThing(), moveThing(), previews(), wearBox(), hasPart(), eyesOpen(), whereIs(),
 *          lean(), lookOf(), cutOther(), DB
 * used_by: app.js, view.js, sheets.js, finder.js
 * rules:   A document is never changed, always replaced: undo keeps the old ones.
 *          The photo itself is never changed, all steps are in the document.
 *          Nothing is written to the phone while "Continue" is off.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */
import { forget, pictures } from './items.js';
import { BENDS } from './tools.js';

export const EMPTY = { fix: [], port: [], fun: {}, adj: {}, tools: [], look: '', lookAmt: 80, items: [], geo: { rot: 0, flip: 1, angle: 0, crop: null, ratio: 'Free' }, mask: null, bg: null, edge: { soft: 0, grow: 0 }, hid: {}, out: { shape: 'Original', border: '', type: 'JPG', quality: 95, size: 0 } };
export const P = { open: false, id: '', w: 0, h: 0, doc: EMPTY, past: [], next: [], canvas: null, version: 0, faces: null, blobs: new Map(), on: {} };
const MOST = 40e6, tell = (what, x) => P.on[what] && P.on[what](x);

/* the engine */
const worker = new Worker('worker.js', { type: 'module' }), wait = new Map();
let ids = 0;
worker.onmessage = ({ data }) => { const w = wait.get(data.id); wait.delete(data.id); if (w) data.error ? w[1](new Error(data.error)) : w[0](data); };
const ask = (m, transfer) => new Promise((ok, no) => { wait.set(++ids, [ok, no]); worker.postMessage({ ...m, id: ids }, transfer || []); });
/* functions and pictures can't be sent, and the engine does not need them */
const plain = (d) => ({ fix: d.fix, port: d.port, fun: d.fun, adj: d.adj, tools: d.tools, look: d.look, lookAmt: d.lookAmt, bg: d.bg && { kind: d.bg.kind, amount: d.bg.amount, color: d.bg.color, pic: d.bg.pic }, edge: d.edge, hid: d.hid });

const pixels = (img, w, h) => { const c = new OffscreenCanvas(w, h), x = c.getContext('2d', { willReadFrequently: true }); x.imageSmoothingQuality = 'high'; x.drawImage(img, 0, 0, w, h); return { w, h, data: new Uint8Array(x.getImageData(0, 0, w, h).data.buffer) }; };
const fit = (w, h, most) => { const k = Math.min(1, most / Math.max(w, h)); return [Math.max(1, Math.round(w * k)), Math.max(1, Math.round(h * k))]; };

async function load(bitmap) {
  let { width: w, height: h } = bitmap, smaller = false;
  if (w * h > MOST) { const k = Math.sqrt(MOST / w / h); w = Math.floor(w * k); h = Math.floor(h * k); smaller = true; }
  const levels = [pixels(bitmap, ...fit(w, h, 720)), pixels(bitmap, ...fit(w, h, 1800)), pixels(bitmap, w, h)];
  Object.assign(P, { w, h, version: 0, shown: 0 });
  P.canvas = new OffscreenCanvas(levels[1].w, levels[1].h);
  P.canvas.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(levels[1].data), levels[1].w, levels[1].h), 0, 0);
  P.before = await createImageBitmap(P.canvas);
  bitmap.close(); forget();
  await ask({ do: 'load', levels }, [levels[2].data.buffer]);
  return smaller;
}

/* the preview: only the newest document counts, and a smaller one while a finger moves */
const shown = (d) => plain(P.flat ? { ...d, tools: d.tools.filter((t) => !BENDS.includes(t.n)) } : d);
let busy = false, again = 0, sharp = 0, sent = '';
export async function preview(quick) {
  clearTimeout(sharp);
  if (quick) sharp = setTimeout(() => preview(), 160);
  const key = JSON.stringify([shown(P.doc), P.doc.mask && P.doc.mask.id]);
  if (key + !!quick === sent) return;
  if (busy) { again = quick ? again || 1 : 2; return; }
  busy = true; sent = key + !!quick;
  try {
    const r = await ask({ do: 'render', doc: shown(P.doc), level: quick ? 0 : 1 });
    if (P.canvas.width !== r.w || P.canvas.height !== r.h) P.canvas = new OffscreenCanvas(r.w, r.h);
    P.canvas.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(r.data.buffer), r.w, r.h), 0, 0);
    P.shown = Date.now(); tell('draw');
  } catch (e) { tell('error', e); }
  busy = false;
  if (again) { const a = again; again = 0; preview(a === 1); }
}
export const full = async () => { const r = await ask({ do: 'render', doc: plain(P.doc), level: 2 }), c = new OffscreenCanvas(r.w, r.h); c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(r.data.buffer), r.w, r.h), 0, 0); return c; };
export const thumbs = (size) => ask({ do: 'thumbs', size });
export const histogram = async (d = P.doc) => (await ask({ do: 'histogram', doc: plain(d) })).bins;

/* what is selected, cut out of the photo: a canvas and where it was */
export async function cutPicture() {
  const r = await ask({ do: 'cut', doc: plain(P.doc), level: 2 }), W = r.w, H = r.h, m = r.mask;
  let x0 = W, y0 = H, x1 = 0, y1 = 0;
  for (let y = 0, i = 0; y < H; y++) for (let x = 0; x < W; x++, i++) if (m[i] > 12) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; y1 = y; }
  if (x1 < x0) return null;
  const d = { ...P.doc, bg: null, tools: [], adj: {}, look: '' }, f = await ask({ do: 'render', doc: plain(d), level: 2 }), w = x1 - x0 + 1, h = y1 - y0 + 1, img = new ImageData(w, h);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const a = 4 * ((y + y0) * W + x + x0), b = 4 * (y * w + x); img.data[b] = f.data[a]; img.data[b + 1] = f.data[a + 1]; img.data[b + 2] = f.data[a + 2]; img.data[b + 3] = m[(y + y0) * W + x + x0]; }
  const c = new OffscreenCanvas(w, h); c.getContext('2d').putImageData(img, 0, 0);
  return { canvas: c, x: x0 + w / 2, y: y0 + h / 2, w };
}

/* what is too large for the document: patches, masks and how things were pushed. They
 * are never changed, the document only has their names */
export const newId = (k = 'i') => k + Date.now().toString(36) + Math.random().toString(36).slice(2, 6);
export function addBlob(blob, instead) {
  const id = newId('b'); P.blobs.set(id, blob);
  if (instead) { P.blobs.delete(instead); blobsSent.delete(instead); blobsSent.add(id); ask({ do: 'blob', name: id, blob, instead }); }
  return id;
}
/* the faces, found once for every photo. look: gives them */
export async function faces(look) {
  if (P.faces) return P.faces;
  const list = await look(P.before, P.w); await ask({ do: 'faces', list }); P.faces = list; P.version++;
  return list;
}
export async function removeThing(what, fill) {
  const doc = plain(P.doc), r = await ask({ do: 'remove', doc, ...what }); if (!r.found) return null;
  const out = r.need ? await fill(r.need) : null, { x, y, s, w, h, data } = await ask({ do: 'removed', out });
  return { k: 'patch', key: newId('k'), id: addBlob({ w, h, data }), x, y, s };
}
/* the thing is cut out, the place behind it is filled, and it can go somewhere else */
export async function moveThing(area, fill) {
  const c = await ask({ do: 'piece', doc: plain(P.doc), area }); if (!c.data) return null;
  const gap = await removeThing({ area }, fill); if (!gap) return null;
  return [gap, { k: 'moved', m: newId('m'), key: newId('k'), id: addBlob({ w: c.w, h: c.h, data: c.data }), x: c.x + c.w / 2, y: c.y + c.h / 2, size: c.w, high: c.h / c.w, r: 0 }];
}
export const lean = async () => (await ask({ do: 'lean' })).angle;
export const lookOf = async (bitmap) => (await ask({ do: 'look', ...pixels(bitmap, ...fit(bitmap.width, bitmap.height, 500)) })).look;
/* what the mask covers in another picture, as a canvas */
export async function cutOther(bitmap, mask) {
  const r = await ask({ do: 'edge', ...pixels(bitmap, ...fit(bitmap.width, bitmap.height, 2400)), mask: { w: mask.w, h: mask.h, data: mask.data } }); if (!r.data) return null;
  const c = new OffscreenCanvas(r.w, r.h); c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(r.data.buffer), r.w, r.h), 0, 0); return c;
}
export const previews = async (face, names, size) => (await ask({ do: 'previews', face, names, size })).list;
export const wearBox = async (face, name, amount) => (await ask({ do: 'box', face, name, amount })).box;
export const whereIs = async (list) => (await ask({ do: 'where', list })).line;
export const eyesOpen = async (face) => (await ask({ do: 'eyes', face })).open;
export const hasPart = async (face, name) => (await ask({ do: 'part', face, name })).there;

/* the document */
let maskSent = null, picSent = null, blobsSent = new Set();
function sync(quick) {
  const d = P.doc, pic = d.bg && d.bg.kind === 3 ? d.bg.pic : null;
  if (d.mask !== maskSent) { maskSent = d.mask; ask({ do: 'mask', mask: d.mask }); }
  if (pic && pic !== picSent && pictures.get(pic)) { picSent = pic; ask({ do: 'other', picture: pictures.get(pic) }); }
  for (const id of [...d.fix.map((f) => f.id), ...d.port.map((o) => o.area)]) if (id && !blobsSent.has(id) && P.blobs.has(id)) { blobsSent.add(id); ask({ do: 'blob', name: id, blob: P.blobs.get(id) }); }
  preview(quick);
}
/* quick: a finger is still moving, all of it becomes one step of undo */
let before = null;
export function put(change, quick) {
  const old = P.doc;
  P.doc = { ...old, ...change };
  if (quick) before = before || old;
  else { P.past.push(before || old); if (P.past.length > 60) P.past.shift(); P.next = []; before = null; later(); }
  P.version++; sync(quick); tell('draw');
}
export const settle = () => { if (before) { P.past.push(before); P.next = []; before = null; later(); tell('undo'); } };
const swap = (from, to) => { settle(); if (!from.length) return false; to.push(P.doc); P.doc = from.pop(); P.version++; sync(); later(); tell('draw'); return true; };
export const undo = () => swap(P.past, P.next);
export const redo = () => swap(P.next, P.past);

/* what is kept on the phone */
const db = new Promise((ok, no) => { const r = indexedDB.open('gimpcraft', 1); r.onupgradeneeded = () => { r.result.createObjectStore('projects', { keyPath: 'id' }); r.result.createObjectStore('pictures', { keyPath: 'id' }); }; r.onsuccess = () => ok(r.result); r.onerror = () => no(r.error); });
const store = async (name, how, f) => { const t = (await db).transaction(name, how), r = f(t.objectStore(name)); return new Promise((ok, no) => { t.oncomplete = () => ok(r && r.result); t.onerror = t.onabort = () => no(t.error); }); };
export const DB = {
  all: (n) => store(n, 'readonly', (s) => s.getAll()), get: (n, id) => store(n, 'readonly', (s) => s.get(id)),
  put: (n, x) => store(n, 'readwrite', (s) => s.put(x)), del: (n, id) => store(n, 'readwrite', (s) => s.delete(id)), clear: (n) => store(n, 'readwrite', (s) => s.clear())
};
export const keep = { get on() { try { return localStorage.recent !== 'off'; } catch (e) { return true; } }, set on(v) { try { localStorage.recent = v ? 'on' : 'off'; } catch (e) {} } };

let timer = 0;
const later = () => { clearTimeout(timer); timer = setTimeout(save, 900); };
export async function save() {
  clearTimeout(timer);
  if (!P.open || !keep.on || !(P.past.length || P.next.length || P.saved)) return;
  P.saved = true;
  const thumb = P.on.thumb ? await P.on.thumb() : null;
  try { await DB.put('projects', { id: P.id, time: Date.now(), w: P.w, h: P.h, photo: P.blob, doc: P.doc, faces: P.faces, blobs: [...P.blobs].filter(([id]) => P.doc.fix.some((f) => f.id === id) || P.doc.port.some((o) => o.area === id)), thumb }); } catch (e) { tell('error', e); }
}
/* pictures that no photo uses anymore, except the cut-outs that were kept */
export async function tidy() {
  const used = new Set((await DB.all('projects')).flatMap((p) => [...p.doc.items.map((i) => i.pic), p.doc.bg && p.doc.bg.pic]));
  for (const p of await DB.all('pictures')) if (!p.keep && !used.has(p.id) && !(P.open && pictures.has(p.id))) await DB.del('pictures', p.id);
}
export async function addPicture(blob, more = {}) {
  const id = 'p' + Date.now().toString(36) + Math.random().toString(36).slice(2, 6);
  pictures.set(id, await createImageBitmap(blob));
  if (keep.on || more.keep) await DB.put('pictures', { id, blob, ...more });
  return id;
}

export async function openBlob(blob, doc = {}, more = {}) {
  await close();
  /* the file itself can be gone later, like a photo that was just taken */
  blob = new Blob([await blob.arrayBuffer()], { type: blob.type });
  const smaller = await load(await createImageBitmap(blob));
  Object.assign(P, { open: true, id: 'f' + Date.now().toString(36), blob, doc: { ...EMPTY, ...doc }, past: [], next: [], saved: false, faces: more.faces || null, blobs: new Map(more.blobs || []) });
  if (P.faces) ask({ do: 'faces', list: P.faces });
  maskSent = picSent = null; blobsSent = new Set(); sent = ''; sync();
  return smaller;
}
export async function openProject(id) {
  const p = await DB.get('projects', id);
  for (const n of [...p.doc.items.map((i) => i.pic), p.doc.bg && p.doc.bg.pic]) if (n && !pictures.has(n)) { const x = await DB.get('pictures', n); if (x) pictures.set(n, await createImageBitmap(x.blob)); }
  await openBlob(p.photo, p.doc, p);
  P.id = p.id; P.saved = true;
}
export async function close() {
  if (!P.open) return;
  settle(); await save(); P.open = false; before = null; pictures.clear();
  await tidy().catch(() => {});
}
