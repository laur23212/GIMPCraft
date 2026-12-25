/* view.js — Shows the photo, and everything that is done to it with the fingers.
 *
 * exports: V (state), setup(), draw(), compose(), pageSize(), toPage(), hitZoom(),
 *          clear()
 * used_by: app.js, sheets.js
 * rules:   Three spaces: the photo (its own pixels), the page (turned and mirrored),
 *          the screen. Items are stored in the photo, the crop in the page.
 *          Without straightening and resizing a saved photo has to have exactly the
 *          pixels of the original: only whole numbers, no smoothing.
 *          What a face wears (V.fx) is moved like an item, but belongs to the face.
 *          One finger works, two fingers move and zoom, always.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */
import { P, put, settle, undo, redo } from './photo.js';
import { drawItem, itemSize, ink } from './items.js';

export const V = { mode: 'move', sel: '', zoom: 1, x: 0, y: 0, compare: false, brush: 40, pen: { n: 'Brush', c: '#D93025', w: 12 }, on: {}, busy: false, fx: null, ring: null, from: null };
let canvas, c, W = 0, H = 0, R = 1, asked = 0, overlay = null, live = null, loupe = null, box = null, guides = [];

/* can one look through it? */
export const clear = (d = P.doc) => !!(d.bg && d.bg.kind === 4 && !(d.hid || {}).bg) || !(d.hid || {}).fix && d.fix.some((f) => f.k === 'erase');
export function pageSize(g = P.doc.geo) { return g.rot % 2 ? [P.h, P.w] : [P.w, P.h]; }
const COS = [1, 0, -1, 0], SIN = [0, 1, 0, -1];
export function toPage(g = P.doc.geo) {
  const [pw, ph] = pageSize(g), a = g.angle * Math.PI / 180, r = ((g.rot % 4) + 4) % 4, co = Math.abs(Math.cos(a)), si = Math.abs(Math.sin(a));
  const turn = new DOMMatrix([COS[r] * g.flip, SIN[r] * g.flip, -SIN[r], COS[r], 0, 0]);
  const m = new DOMMatrix().translate(pw / 2, ph / 2);
  if (a) m.rotateSelf(g.angle).scaleSelf(Math.max((co * pw + si * ph) / pw, (si * pw + co * ph) / ph));
  return m.multiply(turn).translate(-P.w / 2, -P.h / 2);
}
const cropRect = (d = P.doc) => { const [w, h] = pageSize(d.geo), k = d.geo.crop; return k ? [Math.round(k[0] * w), Math.round(k[1] * h), Math.max(1, Math.round(k[2] * w)), Math.max(1, Math.round(k[3] * h))] : [0, 0, w, h]; };
const fitted = () => { const r = V.mode === 'crop' ? [0, 0, ...pageSize()] : cropRect(), pad = V.mode === 'crop' ? 26 : 8; return { r, k: Math.min((W - 2 * pad) / r[2], (H - 2 * pad) / r[3]) }; };
function toScreen() {
  const { r, k } = fitted(), z = k * V.zoom;
  return new DOMMatrix([z, 0, 0, z, W / 2 + V.x - (r[0] + r[2] / 2) * z, H / 2 + V.y - (r[1] + r[3] / 2) * z]);
}
const pt = (m, x, y) => { const p = m.transformPoint(new DOMPoint(x, y)); return [p.x, p.y]; };
const size = (m) => Math.hypot(m.a, m.b);

function drawItems(x, d, m, w, h, exact) {
  const f = d.geo.flip, z = size(m);
  for (const it of d.items) {
    if (it.h) continue;
    x.save(); x.globalAlpha = (it.o ?? 100) / 100;
    if (it.k === 'draw') { x.setTransform(1, 0, 0, 1, 0, 0); x.drawImage(drawing(it, w, h, m, exact), 0, 0); }
    else { x.setTransform(m.translate(it.x, it.y).scale(f, 1).rotate(it.r || 0)); drawItem(x, it, z, exact); }
    x.restore();
  }
}
let inkKept = {};
function drawing(it, w, h, m, exact) {
  const key = [it.id, it.strokes.length, w, h, m.a, m.b, m.e, m.f].join();
  if (exact || live && live.id === it.id) return ink(live && live.id === it.id ? [...it.strokes, live.stroke] : it.strokes, w, h, m);
  if (inkKept.key !== key || inkKept.s !== it.strokes) inkKept = { key, s: it.strokes, o: ink(it.strokes, w, h, m) };
  return inkKept.o;
}

/* the photo with all that lies on it, "m" leads from the page to the canvas */
function content(x, d, photo, m, w, h, exact) {
  const all = m.multiply(toPage(d.geo)), k = P.w / photo.width;
  x.save();
  const t = all.scale(k, P.h / photo.height), whole = !d.geo.angle && [t.a, t.b, t.c, t.d].every((v) => Number.isInteger(v));
  x.imageSmoothingEnabled = !whole; x.imageSmoothingQuality = 'high';
  x.setTransform(t); x.drawImage(photo, 0, 0); x.restore();
  drawItems(x, d, all, w, h, exact);
}

const RATIO = { Square: 1, 'Portrait post': 4 / 5, Story: 9 / 16, Wide: 16 / 9 };
/* the finished picture: shape, border and size. "most" makes it smaller, for the preview */
export function compose(photo, most = 0) {
  const d = P.doc, o = d.out, [cx, cy, cw, ch] = cropRect(d), r = RATIO[o.shape], big = Math.max(cw, ch);
  let fw = cw, fh = ch;
  if (r) { if (cw / ch > r) fh = Math.round(cw / r); else fw = Math.round(ch * r); }
  const side = o.border ? Math.round(big * (o.border === 'White border' ? .045 : .055)) : 0, foot = o.border === 'Instant photo' ? Math.round(big * .19) : side;
  const tw = fw + 2 * side, th = fh + side + foot, limit = most || o.size, s = limit ? Math.min(1, limit / Math.max(tw, th)) : 1;
  const w = Math.max(1, Math.round(tw * s)), h = Math.max(1, Math.round(th * s)), can = new OffscreenCanvas(w, h), x = can.getContext('2d');
  const at = (k, l, t) => new DOMMatrix([k, 0, 0, k, l - cx * k, t - cy * k]), through = clear(d);
  if (o.border) { x.fillStyle = '#fff'; x.fillRect(0, 0, w, h); }
  const L = Math.round((side + Math.round((fw - cw) / 2)) * s), T = Math.round((side + Math.round((fh - ch) / 2)) * s);
  if (r && !through && (fw > cw || fh > ch)) {
    const n = 240 / Math.max(fw, fh), a = new OffscreenCanvas(Math.max(1, Math.round(fw * n)), Math.max(1, Math.round(fh * n))), y = a.getContext('2d'), k = Math.max(fw / cw, fh / ch) * n * 1.12;
    y.filter = 'blur(7px) brightness(.82)';
    const q = new OffscreenCanvas(a.width, a.height); content(q.getContext('2d'), d, photo, at(k, (a.width - cw * k) / 2, (a.height - ch * k) / 2), a.width, a.height, true);
    y.drawImage(q, 0, 0); x.imageSmoothingQuality = 'high';
    x.drawImage(a, 0, 0, a.width, a.height, side * s, side * s, fw * s, fh * s);
  }
  x.save(); x.beginPath(); x.rect(L, T, Math.round(cw * s), Math.round(ch * s)); x.clip();
  content(x, d, photo, at(s, L, T), w, h, !most);
  x.restore();
  return can;
}

export function draw() { if (!asked) asked = requestAnimationFrame(paint); }
function paint() {
  asked = 0;
  if (!P.open || !W) return;
  c.setTransform(1, 0, 0, 1, 0, 0); c.clearRect(0, 0, canvas.width, canvas.height); c.setTransform(R, 0, 0, R, 0, 0);
  if (V.mode === 'share') {
    const o = compose(P.canvas, Math.round(Math.max(W, H) * R)), k = Math.min((W - 24) / o.width, (H - 24) / o.height);
    c.imageSmoothingQuality = 'high'; checker(c, (W - o.width * k) / 2, (H - o.height * k) / 2, o.width * k, o.height * k);
    c.drawImage(o, (W - o.width * k) / 2, (H - o.height * k) / 2, o.width * k, o.height * k);
    return;
  }
  const d = P.doc, s = toScreen(), r = V.mode === 'crop' ? [0, 0, ...pageSize()] : cropRect(), [x0, y0] = pt(s, r[0], r[1]), k = size(s), dev = new DOMMatrix([R, 0, 0, R, 0, 0]).multiply(s);
  c.save(); c.beginPath(); c.rect(x0, y0, r[2] * k, r[3] * k); c.clip();
  if (V.compare) { c.imageSmoothingQuality = 'high'; const m = dev.multiply(toPage()).scale(P.w / P.before.width, P.h / P.before.height); c.setTransform(m); c.drawImage(P.before, 0, 0); c.restore(); return; }
  if (clear(d)) checker(c, x0, y0, r[2] * k, r[3] * k);
  content(c, d, P.canvas, dev, canvas.width, canvas.height);
  if (overlay && V.showMask) { c.setTransform(dev.multiply(toPage()).scale(P.w / overlay.width, P.h / overlay.height)); c.drawImage(overlay, 0, 0); }
  if (V.ring) { const m = dev.multiply(toPage()), [x, y, a, b, t] = V.ring; c.setTransform(m); c.beginPath(); c.ellipse(x, y, a, b, t, 0, 7); c.lineWidth = 2 * R / size(m); c.strokeStyle = 'rgba(56,164,255,.85)'; c.setLineDash([8 * R / size(m), 6 * R / size(m)]); c.stroke(); c.setLineDash([]); }
  if (live && live.over) { c.setTransform(dev.multiply(toPage())); c.lineCap = c.lineJoin = 'round'; c.lineWidth = live.stroke.w; c.strokeStyle = live.over; const p = live.stroke.p; c.beginPath(); c.moveTo(p[0], p[1]); for (let i = 2; i < p.length; i += 2) c.lineTo(p[i], p[i + 1]); if (p.length < 4) c.lineTo(p[0] + .01, p[1]); c.stroke(); }
  c.restore(); c.setTransform(R, 0, 0, R, 0, 0);
  if (V.from) { const p = pt(s.multiply(toPage()), V.from[0] + (live && live.over ? live.stroke.p.at(-2) - live.stroke.p[0] : 0), V.from[1] + (live && live.over ? live.stroke.p.at(-1) - live.stroke.p[1] : 0)); for (const [w, col] of [[4, 'rgba(0,0,0,.55)'], [2, '#fff']]) { c.lineWidth = w; c.strokeStyle = col; c.beginPath(); c.arc(...p, 11, 0, 7); c.moveTo(p[0] - 17, p[1]); c.lineTo(p[0] + 17, p[1]); c.moveTo(p[0], p[1] - 17); c.lineTo(p[0], p[1] + 17); c.stroke(); } }
  if (V.mode === 'crop') drawCrop(s);
  else if (V.sel && V.mode === 'move') drawHandles(s);
  c.strokeStyle = '#38A4FF'; c.lineWidth = 1;
  for (const [a, b, e, f] of guides) { c.beginPath(); c.moveTo(a, b); c.lineTo(e, f); c.stroke(); }
  if (box) { c.setLineDash([7, 5]); c.lineWidth = 2; c.strokeStyle = '#fff'; c.strokeRect(...box); c.setLineDash([]); }
  if (loupe) drawLoupe();
}
function checker(x, l, t, w, h) {
  x.save(); x.beginPath(); x.rect(l, t, w, h); x.clip(); x.fillStyle = '#fff'; x.fillRect(l, t, w, h); x.fillStyle = '#DDE3E8';
  for (let j = 0; j * 12 < h; j++) for (let i = j % 2; i * 12 < w; i += 2) x.fillRect(l + i * 12, t + j * 12, 12, 12);
  x.restore();
}
function drawLoupe() {
  const n = 62, [x, y] = loupe, left = x > W / 2, X = left ? n + 12 : W - n - 12, Y = n + 12, z = 2.2;
  c.save(); c.beginPath(); c.arc(X, Y, n, 0, 7); c.fillStyle = '#06090D'; c.fill(); c.clip();
  c.drawImage(canvas, (x - n / z) * R, (y - n / z) * R, 2 * n / z * R, 2 * n / z * R, X - n, Y - n, 2 * n, 2 * n); c.restore();
  c.lineWidth = 3; c.strokeStyle = '#fff'; c.beginPath(); c.arc(X, Y, n, 0, 7); c.stroke();
  c.lineWidth = 1.5; c.beginPath(); c.arc(X, Y, Math.min(V.brush / 2 * z, n - 4), 0, 7); c.stroke();
}

/* what is selected, in blue */
export function showMask(mask) {
  if (!mask) { overlay = null; draw(); return; }
  const { w, h, data } = mask, img = new ImageData(w, h), p = img.data;
  for (let y = 0, i = 0; y < h; y++) for (let x = 0; x < w; x++, i++) {
    if (data[i] < 128) continue;
    const edge = x < 2 || y < 2 || x > w - 3 || y > h - 3 || data[i - 2] < 128 || data[i + 2] < 128 || data[i - 2 * w] < 128 || data[i + 2 * w] < 128;
    if (mask.line && !edge) continue;
    p[4 * i] = edge ? 90 : 56; p[4 * i + 1] = edge ? 190 : 164; p[4 * i + 2] = 255; p[4 * i + 3] = edge ? 255 : 92;
  }
  overlay = overlay && overlay.width === w && overlay.height === h ? overlay : new OffscreenCanvas(w, h);
  overlay.getContext('2d').putImageData(img, 0, 0); draw();
}

/* items */
const things = () => V.fx || P.doc.items, item = () => things().find((i) => i.id === V.sel), flipOf = (it) => (it.fx ? 1 : P.doc.geo.flip), sizeOf = (it) => (it.fx ? [it.size, it.high] : itemSize(it));
export const change = (id, f, quick) => (V.fx && id.startsWith('fx:') ? V.on.wear(id, { ...item(), ...f(item()) }, quick) : change_(id, f, quick));
const change_ = (id, f, quick) => put({ items: P.doc.items.map((i) => (i.id === id ? { ...i, ...f(i) } : i)) }, quick);
const itemMatrix = (it, s) => s.multiply(toPage()).translate(it.x, it.y).scale(flipOf(it), 1).rotate(it.r || 0);
const corners = (it, s) => { const m = itemMatrix(it, s), z = size(m), [w, h] = sizeOf(it), a = w / 2 + 10 / z, b = h / 2 + 10 / z; return [[-a, -b], [a, -b], [a, b], [-a, b]].map(([x, y]) => pt(m, x, y)); };
const SIGN = { x: 'M-5-5L5 5M5-5L-5 5', turn: 'M-5-1V-5H-1M5 1V5H1M-5-5L5 5', edit: 'M-5 5l1-4 6-6 3 3-6 6z', copy: 'M-2-2h7v7h-7zM-5 2v-7h7' };
const spots = (it, s) => { const q = corners(it, s), sg = ['x', it.k === 'text' || it.t !== undefined ? 'edit' : '', 'turn', it.fx ? '' : 'copy']; return q.map((p, i) => ({ p, n: sg[i] })).filter((a) => a.n); };
function drawHandles(s) {
  const it = item(); if (!it || it.k === 'draw' || it.h) return;
  const q = corners(it, s);
  c.strokeStyle = '#38A4FF'; c.lineWidth = 2; c.beginPath(); q.forEach((p, i) => c[i ? 'lineTo' : 'moveTo'](...p)); c.closePath(); c.stroke();
  for (const { p, n } of spots(it, s)) { c.save(); c.translate(...p); c.beginPath(); c.arc(0, 0, 15, 0, 7); c.fillStyle = '#fff'; c.fill(); c.strokeStyle = n === 'x' ? '#C5221F' : '#1467B8'; c.lineWidth = 2; c.lineCap = 'round'; c.stroke(new Path2D(SIGN[n])); c.restore(); }
}
const hit = (x, y, s) => [...things()].reverse().find((it) => { if (it.h || it.k === 'draw') return false; const m = itemMatrix(it, s), z = size(m), [a, b] = pt(m.inverse(), x, y), [w, h] = sizeOf(it), pad = 12 / z; return Math.abs(a) < Math.max(w / 2, 20 / z) + pad && Math.abs(b) < Math.max(h / 2, 20 / z) + pad; });

/* crop */
export const CROPS = { Free: 0, Square: 1, 'Portrait post': 4 / 5, Story: 9 / 16, Wide: 16 / 9, '3:2': 3 / 2 };
function drawCrop(s) {
  const [x, y, w, h] = cropRect(), [l, t] = pt(s, x, y), [r, b] = pt(s, x + w, y + h), a = [r - l, b - t];
  c.fillStyle = 'rgba(4,8,12,.66)'; c.beginPath(); c.rect(0, 0, W, H); c.rect(l, t, ...a); c.fill('evenodd');
  c.strokeStyle = 'rgba(255,255,255,.5)'; c.lineWidth = 1; c.beginPath();
  for (const i of [1, 2]) { c.moveTo(l + a[0] * i / 3, t); c.lineTo(l + a[0] * i / 3, b); c.moveTo(l, t + a[1] * i / 3); c.lineTo(r, t + a[1] * i / 3); }
  c.stroke(); c.strokeStyle = '#fff'; c.lineWidth = 2; c.strokeRect(l, t, ...a); c.lineWidth = 6; c.lineCap = 'square';
  const n = Math.min(26, a[0] / 3, a[1] / 3); c.beginPath();
  for (const [X, Y, i, j] of [[l, t, 1, 1], [r, t, -1, 1], [r, b, -1, -1], [l, b, 1, -1]]) { c.moveTo(X + i * n, Y); c.lineTo(X, Y); c.lineTo(X, Y + j * n); }
  c.stroke();
}
function grabCrop(x, y, s) {
  const [a, b, w, h] = cropRect(), [l, t] = pt(s, a, b), [r, d] = pt(s, a + w, b + h), near = 30, k = { l: Math.abs(x - l) < near, r: Math.abs(x - r) < near, t: Math.abs(y - t) < near, b: Math.abs(y - d) < near };
  if (x < l - near || x > r + near || y < t - near || y > d + near) return null;
  if (k.l && k.r) k[x < (l + r) / 2 ? 'r' : 'l'] = false;
  if (k.t && k.b) k[y < (t + d) / 2 ? 'b' : 't'] = false;
  return { k: k.l || k.r || k.t || k.b ? k : { m: true }, from: [a, b, w, h] };
}
function moveCrop(g, dx, dy) {
  const [pw, ph] = pageSize(), [a, b, w, h] = g.from, ratio = CROPS[P.doc.geo.ratio], k = g.k, least = Math.max(16, Math.min(pw, ph) * .04);
  let l = a, t = b, r = a + w, d = b + h;
  if (k.m) { l = Math.min(Math.max(a + dx, 0), pw - w); t = Math.min(Math.max(b + dy, 0), ph - h); r = l + w; d = t + h; }
  else {
    if (k.l) l = Math.min(Math.max(a + dx, 0), r - least); if (k.r) r = Math.max(Math.min(a + w + dx, pw), l + least);
    if (k.t) t = Math.min(Math.max(b + dy, 0), d - least); if (k.b) d = Math.max(Math.min(b + h + dy, ph), t + least);
    if (ratio) {
      let nw = r - l, nh = d - t;
      if ((k.l || k.r) && !(k.t || k.b)) nh = nw / ratio; else if ((k.t || k.b) && !(k.l || k.r)) nw = nh * ratio; else if (nw / nh > ratio) nw = nh * ratio; else nh = nw / ratio;
      const mw = k.l ? r : k.r ? pw - l : 2 * Math.min((a + w / 2), pw - a - w / 2), mh = k.t ? d : k.b ? ph - t : 2 * Math.min(b + h / 2, ph - b - h / 2), q = Math.min(1, mw / nw, mh / nh);
      nw *= q; nh *= q;
      if (k.l) l = r - nw; else if (k.r) r = l + nw; else { l = a + w / 2 - nw / 2; r = l + nw; }
      if (k.t) t = d - nh; else if (k.b) d = t + nh; else { t = b + h / 2 - nh / 2; d = t + nh; }
    }
  }
  put({ geo: { ...P.doc.geo, crop: [l / pw, t / ph, (r - l) / pw, (d - t) / ph] } }, true);
}

/* fingers */
const fingers = new Map();
let g = null, two = null, tap = null;
const keepIn = () => { const { r, k } = fitted(), z = k * V.zoom, x = Math.max(0, (r[2] * z - W) / 2 + 40), y = Math.max(0, (r[3] * z - H) / 2 + 40); if (V.zoom <= 1.001) { V.zoom = 1; V.x = V.y = 0; } else { V.x = Math.min(Math.max(V.x, -x), x); V.y = Math.min(Math.max(V.y, -y), y); } };
const pos = (e) => { const r = canvas.getBoundingClientRect(); return [e.clientX - r.left, e.clientY - r.top]; };
const inPhoto = (x, y) => pt(toScreen().multiply(toPage()).inverse(), x, y);
export const hitZoom = () => size(toScreen().multiply(toPage()));

function down(e) {
  if (!P.open || V.busy) return;
  try { canvas.setPointerCapture(e.pointerId); } catch (x) {}
  const p = pos(e); fingers.set(e.pointerId, p);
  if (fingers.size === 1) tap = { t: Date.now(), n: 1, moved: 0, p };
  if (tap) tap.n = Math.max(tap.n, fingers.size);
  if (fingers.size === 2) { abandon(); startTwo(); return; }
  if (fingers.size > 2) return;
  const s = toScreen(), it = item();
  if (V.mode === 'crop') { g = grabCrop(...p, s); if (g) g = { ...g, what: 'crop', p, z: size(s) }; }
  else if (V.mode === 'draw') { const q = inPhoto(...p), z = hitZoom(); live = { id: V.on.drawId(), stroke: { n: V.pen.n, c: V.pen.c, w: V.pen.w / z, p: [...q] } }; g = { what: 'draw', last: q, z }; draw(); }
  else if (V.mode === 'paint') { const q = inPhoto(...p), z = hitZoom(); live = { id: '', over: V.over || 'rgba(56,164,255,.5)', stroke: { w: V.brush / z, p: [...q] } }; g = { what: 'draw', last: q, z }; loupe = p; draw(); }
  else if (V.mode === 'push') { g = { what: 'push', last: inPhoto(...p), z: hitZoom() }; V.on.pushStart(); loupe = p; if (V.hold) { const f = () => { if (g && g.what === 'push') { V.on.pushed(g.last, g.last, V.brush / g.z); g.t = setTimeout(f, 60); } }; g.t = setTimeout(f, 120); } }
  else if (V.mode === 'aim') { const q = inPhoto(...p); g = { what: 'aim', last: q }; }
  else if (V.mode === 'mask+' || V.mode === 'mask-') { g = { what: 'mask', last: p }; V.on.maskStart(); brushMask(p, p); }
  else if (V.mode === 'box') g = { what: 'box', p };
  else if (V.mode === 'move') {
    const h = it && spots(it, s).find((a) => Math.hypot(a.p[0] - p[0], a.p[1] - p[1]) < 25);
    if (h) { const m = pt(itemMatrix(it, s), 0, 0); g = { what: h.n, it, m, d: Math.hypot(p[0] - m[0], p[1] - m[1]), a: Math.atan2(p[1] - m[1], p[0] - m[0]) }; return; }
    const o = hit(...p, s);
    /* on the pages for the photo, a tap chooses an item, but dragging does not take it along */
    g = o && V.items ? { what: 'item', it: o, from: inPhoto(...p), again: o.id === V.sel } : { what: 'pan', p, x: V.x, y: V.y, it: o };
  } else g = { what: 'pan', p, x: V.x, y: V.y };
}
function startTwo() {
  const [a, b] = [...fingers.values()], it = item(), m = [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2], s = toScreen();
  const on = it && V.items && V.mode === 'move' && [a, b, m].some((p) => { const h = hit(...p, s); return h && h.id === it.id; });
  two = { d: Math.hypot(a[0] - b[0], a[1] - b[1]), a: Math.atan2(b[1] - a[1], b[0] - a[0]), m, zoom: V.zoom, x: V.x, y: V.y, it: on ? it : null, at: on ? inPhoto(...m) : null };
}
function abandon() { if (live) { if (!live.over) V.on.drawStop(); live = null; } if (g && g.what === 'push') { clearTimeout(g.t); V.on.pushStop(); } if (g && g.what === 'mask') V.on.maskStop(false); else if (g && ['item', 'turn', 'crop', 'aim'].includes(g.what)) settle(); g = null; box = loupe = null; guides = []; draw(); }

function move(e) {
  if (!fingers.has(e.pointerId)) return;
  const p = pos(e); fingers.set(e.pointerId, p);
  if (tap) tap.moved = Math.max(tap.moved, Math.hypot(p[0] - tap.p[0], p[1] - tap.p[1]) * (fingers.size > 1 ? .5 : 1));
  if (two && fingers.size === 2) {
    const [a, b] = [...fingers.values()], d = Math.hypot(a[0] - b[0], a[1] - b[1]), m = [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2], k = d / Math.max(two.d, 1);
    if (Math.abs(d - two.d) < 7 && Math.hypot(m[0] - two.m[0], m[1] - two.m[1]) < 7 && !two.go) return;
    two.go = true;
    if (two.it) {
      const q = inPhoto(...m), t = (Math.atan2(b[1] - a[1], b[0] - a[0]) - two.a) * 180 / Math.PI;
      change(two.it.id, () => ({ size: clampSize(two.it.size * k), r: (two.it.r || 0) + t * (two.it.fx ? P.doc.geo.flip : 1), x: two.it.x + q[0] - two.at[0], y: two.it.y + q[1] - two.at[1] }), true);
    } else {
      const z = Math.min(Math.max(two.zoom * k, .8), 24), f = z / two.zoom;
      V.zoom = z; V.x = m[0] - W / 2 - (two.m[0] - W / 2 - two.x) * f; V.y = m[1] - H / 2 - (two.m[1] - H / 2 - two.y) * f; draw();
    }
    return;
  }
  if (!g || (tap && tap.moved < 4 && !['draw', 'mask', 'push'].includes(g.what))) return;
  if (g.what === 'item' && V.sel !== g.it.id) V.on.select(g.it.id);
  if (g.what === 'crop') moveCrop(g, (p[0] - g.p[0]) / g.z, (p[1] - g.p[1]) / g.z);
  else if (g.what === 'draw') {
    const all = e.getCoalescedEvents ? e.getCoalescedEvents() : [e];
    for (const x of all.length ? all : [e]) { const q = inPhoto(...pos(x)); if (Math.hypot(q[0] - g.last[0], q[1] - g.last[1]) * g.z > 1.5) { live.stroke.p.push(...q); g.last = q; } }
    if (live.over) loupe = p;
    draw();
  } else if (g.what === 'push') { const q = inPhoto(...p); if (!V.hold) V.on.pushed(g.last, q, V.brush / g.z); g.last = q; loupe = p; draw(); }
  else if (g.what === 'aim') { const q = inPhoto(...p); V.on.aim(q[0] - g.last[0], q[1] - g.last[1]); g.last = q; }
  else if (g.what === 'mask') { brushMask(g.last, p); g.last = p; }
  else if (g.what === 'box') { box = [Math.min(p[0], g.p[0]), Math.min(p[1], g.p[1]), Math.abs(p[0] - g.p[0]), Math.abs(p[1] - g.p[1])]; draw(); }
  else if (g.what === 'pan') { if (V.zoom > 1) { V.x = g.x + p[0] - g.p[0]; V.y = g.y + p[1] - g.p[1]; draw(); } }
  else if (g.what === 'turn') {
    const d = Math.hypot(p[0] - g.m[0], p[1] - g.m[1]), t = (Math.atan2(p[1] - g.m[1], p[0] - g.m[0]) - g.a) * 180 / Math.PI, seen = P.doc.geo.rot * 90 + P.doc.geo.angle;
    let r = (g.it.r || 0) + t * (g.it.fx ? P.doc.geo.flip : 1); const near = Math.round((r + seen) / 90) * 90 - seen; if (Math.abs(r - near) < 4 && !g.it.fx) r = near;
    change(g.it.id, () => ({ size: clampSize(g.it.size * d / Math.max(g.d, 1)), r }), true);
  } else if (g.what === 'item') {
    const q = inPhoto(...p); let x = g.it.x + q[0] - g.from[0], y = g.it.y + q[1] - g.from[1];
    /* sticks a little to the middle */
    const s = toScreen(), all = s.multiply(toPage()), [cx, cy, cw, ch] = cropRect(), mid = pt(s, cx + cw / 2, cy + ch / 2); let [sx, sy] = pt(all, x, y); guides = [];
    const [t, b] = [pt(s, cx, cy), pt(s, cx + cw, cy + ch)];
    if (Math.abs(sx - mid[0]) < 7) { sx = mid[0]; guides.push([sx, t[1], sx, b[1]]); }
    if (Math.abs(sy - mid[1]) < 7) { sy = mid[1]; guides.push([t[0], sy, b[0], sy]); }
    if (g.it.fx) guides = []; if (guides.length) [x, y] = pt(all.inverse(), sx, sy);
    change(g.it.id, () => ({ x, y }), true);
  }
}
const clampSize = (n) => Math.min(Math.max(n, Math.max(P.w, P.h) * .012), Math.max(P.w, P.h) * 4);
function brushMask(a, b) { const z = hitZoom(); V.on.maskPaint(inPhoto(...a), inPhoto(...b), V.brush / z, V.mode === 'mask+'); loupe = b; draw(); }

let lastTap = 0;
function up(e) {
  if (!fingers.delete(e.pointerId)) return;
  const p = pos(e), quick = tap && Date.now() - tap.t < 330 && tap.moved < 9;
  if (fingers.size) { if (two && fingers.size === 1) { two.ended = true; } return; }
  if (two) {
    const t = two; two = null;
    if (quick && !t.go) { const did = tap.n > 2 ? redo() : undo(); V.on.gesture(tap.n > 2 ? 'Redo' : 'Undo', did); }
    else if (t.it) settle(); else { keepIn(); draw(); }
    tap = null; V.on.changed(); return;
  }
  const h = g; g = null; loupe = null; guides = [];
  if (h && h.what === 'push') { clearTimeout(h.t); V.on.pushStop(); }
  if (e.type === 'pointercancel') { if (live && !live.over) V.on.drawStop(); live = box = null; if (h && h.what === 'mask') V.on.maskStop(false); settle(); draw(); return; }
  if (h && h.what === 'draw' && live) { const l = live; live = null; if (l.over) V.on.painted(l.stroke); else V.on.drawn(l); }
  else if (h && h.what === 'mask') V.on.maskStop(true);
  else if (h && h.what === 'box') { if (box && box[2] > 12 && box[3] > 12) { const q = [[box[0], box[1]], [box[0] + box[2], box[1]], [box[0] + box[2], box[1] + box[3]], [box[0], box[1] + box[3]]].map((a) => inPhoto(...a)); V.on.box([Math.min(...q.map((a) => a[0])), Math.min(...q.map((a) => a[1])), Math.max(...q.map((a) => a[0])), Math.max(...q.map((a) => a[1]))]); } box = null; }
  else if (quick && h && h.what === 'x') V.on.remove(h.it.id);
  else if (quick && h && h.what === 'copy') V.on.copy(h.it.id);
  else if (quick && h && (h.what === 'edit' || (h.what === 'item' && h.again))) V.on.edit(h.it.id);
  else if (quick && h && h.it && ['item', 'pan'].includes(h.what)) V.on.select(h.it.id);
  else if (quick && V.mode === 'aim' && V.on.touch) V.on.touch(...inPhoto(...p));
  else if (quick && V.mode === 'tap') { const q = inPhoto(...p); if (q[0] >= 0 && q[1] >= 0 && q[0] < P.w && q[1] < P.h) V.on.tap(...q); }
  else if (quick && h && h.what === 'pan') { if (Date.now() - lastTap < 320) { V.zoom = V.zoom > 1 ? 1 : 2.5; V.x = V.zoom > 1 ? (W / 2 - p[0]) * 1.5 : 0; V.y = V.zoom > 1 ? (H / 2 - p[1]) * 1.5 : 0; keepIn(); lastTap = 0; } else { lastTap = Date.now(); if (V.sel) V.on.select(''); else if (V.on.touch) V.on.touch(...inPhoto(...p)); } }
  settle(); tap = null; draw(); V.on.changed();
}

export function setup(el) {
  canvas = el; c = el.getContext('2d');
  new ResizeObserver(() => { const r = el.getBoundingClientRect(); W = r.width; H = r.height; R = Math.min(devicePixelRatio || 1, 3); if (!W || !H) return; el.width = Math.round(W * R); el.height = Math.round(H * R); V.w = W; V.h = H; keepIn(); draw(); }).observe(el);
  el.addEventListener('pointerdown', down); el.addEventListener('pointermove', move); el.addEventListener('pointerup', up); el.addEventListener('pointercancel', up);
  el.addEventListener('wheel', (e) => { const p = pos(e), z = Math.min(Math.max(V.zoom * Math.exp(-e.deltaY / 500), 1), 24), f = z / V.zoom; V.x = p[0] - W / 2 - (p[0] - W / 2 - V.x) * f; V.y = p[1] - H / 2 - (p[1] - H / 2 - V.y) * f; V.zoom = z; keepIn(); draw(); e.preventDefault(); }, { passive: false });
}
/* goes near to a place of the photo, so that something of this size can be seen well */
export function near(x, y, wide) {
  const z = Math.min(Math.max(V.zoom * W * .3 / (wide * hitZoom()), 1), 8); V.zoom = z; V.x = V.y = 0;
  const [sx, sy] = pt(toScreen().multiply(toPage()), x, y); V.x = W / 2 - sx; V.y = H * .5 - sy; keepIn(); draw();
}
export const recenter = () => { V.zoom = 1; V.x = V.y = 0; draw(); };
