/* finder.js — Selects things: by tapping, with a box, or the main subject.
 *
 * exports: ready(), tapAt(), pointsAt(), boxAt(), subject(), maskFrom(), combine(), inPicture(), brush
 * used_by: app.js
 * rules:   A mask is { id, w, h, data }, its long side has 1024 pixels at most. It is
 *          never changed after it was given to the document, undo needs it.
 *          The engine moves its edge to the edge in the photo, see refine() there.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */
import { P } from './photo.js';
import { findStart, findAt } from './phone.js';

const S = 256;
/* the photo that is open, or for a moment another one */
let other = null;
const of = () => other || P;
export async function inPicture(bitmap, f) { other = { before: bitmap, w: bitmap.width, h: bitmap.height }; try { return await f(); } finally { other = seen = null; } }
let seen = null, looking = null, ids = 0;
export function ready() {
  if (seen === of().before) return looking;
  seen = of().before;
  looking = (async () => { const c = new OffscreenCanvas(1024, 1024), x = c.getContext('2d'); x.imageSmoothingQuality = 'high'; x.drawImage(of().before, 0, 0, 1024, 1024); await findStart(await c.convertToBlob({ type: 'image/jpeg', quality: .95 })); })();
  looking.catch(() => { seen = null; });
  return looking;
}
const size = () => { const k = Math.min(1, 1024 / Math.max(of().w, of().h)); return [Math.max(1, Math.round(of().w * k)), Math.max(1, Math.round(of().h * k))]; };
export const maskFrom = (data, w, h) => ({ id: 'm' + (++ids) + Date.now().toString(36), w, h, data });
export const empty = () => { const [w, h] = size(); return maskFrom(new Uint8Array(w * h), w, h); };

/* from 256 x 256 numbers to a mask, without small holes and crumbs */
function grow(low) {
  const [w, h] = size(), out = new Uint8Array(w * h);
  for (let y = 0, i = 0; y < h; y++) {
    const fy = Math.min(Math.max((y + .5) / h * S - .5, 0), S - 1.001), iy = Math.floor(fy), ty = fy - iy;
    for (let x = 0; x < w; x++, i++) {
      const fx = Math.min(Math.max((x + .5) / w * S - .5, 0), S - 1.001), ix = Math.floor(fx), tx = fx - ix, a = iy * S + ix;
      const v = (low[a] * (1 - tx) + low[a + 1] * tx) * (1 - ty) + (low[a + S] * (1 - tx) + low[a + S + 1] * tx) * ty;
      out[i] = Math.min(Math.max(127.5 + v * 7, 0), 255);
    }
  }
  return maskFrom(out, w, h);
}
function clean(low) {
  const on = Array.from(low, (v) => v > 0), id = new Int32Array(S * S), out = Int8Array.from(low), areas = [0], stack = [];
  let total = 0;
  for (let i = 0; i < S * S; i++) {
    if (id[i]) continue;
    const n = areas.length, v = on[i], all = []; stack.push(i); id[i] = n;
    while (stack.length) { const p = stack.pop(), x = p % S; all.push(p); for (const q of [x ? p - 1 : -1, x < S - 1 ? p + 1 : -1, p - S, p + S]) if (q >= 0 && q < S * S && !id[q] && on[q] === v) { id[q] = n; stack.push(q); } }
    areas.push(all); all.on = v; if (v) total += all.length;
  }
  for (const a of areas.slice(1)) if (a.on ? a.length < total * .02 : a.length < total * .006) for (const p of a) out[p] = a.on ? -20 : 20;
  return out;
}
const area = (m) => { let n = 0; for (const v of m) if (v > 0) n++; return n / m.length; };

/* A point on a sleeve may mean the sleeve, the jacket or the man. The best score wins,
 * a larger one wins if it is nearly as good. */
function choose({ scores, masks }) {
  const all = scores.map((s, i) => { const m = masks.subarray(i * S * S, (i + 1) * S * S); return { s, m, a: area(m) }; }).filter((x) => x.a > .0004);
  if (!all.length) return null;
  const top = Math.max(...all.map((x) => x.s));
  return all.filter((x) => x.s > top - .07 && x.a < .92).sort((a, b) => b.a - a.a)[0] || all.sort((a, b) => b.s - a.s)[0];
}
export async function tapAt(x, y) { await ready(); const r = choose(await findAt([[x / of().w, y / of().h, 1]])); return r && grow(clean(r.m)); }
/* points: [[x, y, 1 it belongs to it | 0 it does not]], in the photo */
export async function pointsAt(list) { await ready(); const r = choose(await findAt(list.map(([x, y, k]) => [x / of().w, y / of().h, k]))); return r && grow(clean(r.m)); }
export async function boxAt([x0, y0, x1, y1]) { await ready(); const r = await findAt([[x0 / of().w, y0 / of().h, 2], [x1 / of().w, y1 / of().h, 3]]), i = r.scores.indexOf(Math.max(...r.scores)); return grow(clean(r.masks.subarray(i * S * S, (i + 1) * S * S))); }

/* how much it looks like what the photo is about: large, compact, near the middle,
 * and not running out of the photo */
function rate(m, sure) {
  const X = new Uint32Array(S), Y = new Uint32Array(S); let n = 0, cx = 0, cy = 0, rim = 0;
  for (let p = 0; p < S * S; p++) if (m[p] > 0) { const x = p % S, y = p >> 8; n++; X[x]++; Y[y]++; cx += x; cy += y; if (x < 2 || x > S - 3 || y < 2) rim++; }
  const a = n / S / S; if (a < .015 || a > .85) return null;
  const ends = (h) => { let i = 0, j = S - 1, s = 0; while ((s += h[i]) < n * .02) i++; s = 0; while ((s += h[j]) < n * .02) j--; return [i, j]; }, [x0, x1] = ends(X), [y0, y1] = ends(Y);
  const full = Math.min(a * S * S / ((x1 - x0 + 1) * (y1 - y0 + 1)) * 1.05, 1), far = Math.hypot(cx / n / S - .5, (cy / n / S - .5) * .8);
  return { m, n, sure, box: [x0, y0, x1, y1], score: sure * Math.pow(a, .4) * (1 - 1.1 * far) * (1 - .8 * Math.min(rim / (S * 1.6), 1)) * full };
}
/* Asks at many places what is there, then draws boxes around the best answers */
export async function subject() {
  await ready();
  let found = [];
  const look = async (points, more) => { const r = await findAt(points); r.scores.forEach((s, i) => { const f = rate(r.masks.slice(i * S * S, (i + 1) * S * S), s); if (f) { f.score *= more; found.push(f); } }); };
  for (const y of [.25, .42, .58, .76]) for (const x of [.2, .4, .6, .8]) if (!found.some((f) => f.sure > .9 && f.m[Math.floor(y * S) * S + Math.floor(x * S)] > 0)) await look([[x, y, 1]], 1);
  const boxes = found.sort((a, b) => b.score - a.score).slice(0, 4).map((f) => f.box.map((v) => v / S)).concat([[.08, .08, .92, .92], [.2, .15, .8, .9], [.05, .25, .95, .95]]);
  for (const [a, b, c, d] of boxes) await look([[a, b, 2], [c, d, 3]], 1.05);
  found = found.sort((a, b) => b.score - a.score);
  if (!found.length) return null;
  /* what stands on it or in it belongs to it, like the cup on a saucer */
  const best = found[0], sum = Int8Array.from(best.m), [x0, y0, x1, y1] = best.box;
  for (const f of found.slice(1)) {
    if (f.sure < .72 || f.n > best.n * 1.2 || f.n < best.n * .08) continue;
    let fresh = 0, inside = 0, near = 0;
    for (let p = 0; p < S * S; p++) if (f.m[p] > 0) { const x = p % S, y = p >> 8; if (sum[p] <= 0) { fresh++; if (x > 1 && x < S - 2 && y > 1 && y < S - 2 && (sum[p - 2] > 0 || sum[p + 2] > 0 || sum[p - 2 * S] > 0 || sum[p + 2 * S] > 0)) near++; } if (x >= x0 && x <= x1 && y >= y0 && y <= y1) inside++; }
    if (fresh > f.n * .5 && inside > f.n * .55 && near > 12) for (let p = 0; p < S * S; p++) if (f.m[p] > 0) sum[p] = Math.max(sum[p], f.m[p]);
  }
  return grow(clean(sum));
}
export function combine(a, b, add) {
  if (!a) return add ? b : null;
  const d = new Uint8Array(a.data.length);
  for (let i = 0; i < d.length; i++) d[i] = add ? Math.max(a.data[i], b.data[i]) : Math.min(a.data[i], 255 - b.data[i]);
  return maskFrom(d, a.w, a.h);
}
export const invert = (a) => maskFrom(a.data.map((v) => 255 - v), a.w, a.h);
/* paints into a copy, from one point of the photo to another */
export function stroke(m, a, b, width, add) {
  const k = m.w / of().w, r = Math.max(width * k / 2, .7), [x0, y0, x1, y1] = [a[0] * k, a[1] * k, b[0] * k, b[1] * k], dx = x1 - x0, dy = y1 - y0, l = dx * dx + dy * dy;
  for (let y = Math.max(0, Math.floor(Math.min(y0, y1) - r - 1)); y <= Math.min(m.h - 1, Math.max(y0, y1) + r + 1); y++)
    for (let x = Math.max(0, Math.floor(Math.min(x0, x1) - r - 1)); x <= Math.min(m.w - 1, Math.max(x0, x1) + r + 1); x++) {
      const t = l ? Math.min(Math.max(((x - x0) * dx + (y - y0) * dy) / l, 0), 1) : 0, v = Math.min(Math.max((r - Math.hypot(x - x0 - t * dx, y - y0 - t * dy) + .5) * 255, 0), 255), i = y * m.w + x;
      m.data[i] = add ? Math.max(m.data[i], v) : Math.min(m.data[i], 255 - v);
    }
}
