/* retouch.js — The topic Retouch: brushes that repair, and taking things away.
 *
 * exports: RETOUCH (its cards), pickFix(), fixSheet(), fixMode(), paintFix(), tapFix(),
 *          heal(), redEyes(), moved(), moveTo(), dropMoved()
 * used_by: sheets.js, people.js
 * related: worker.js fix(), remove() — how they are calculated
 * rules:   Every fix is a line in doc.fix: { k: kind, key, ... }. The key changes when
 *          the fix does. Strokes are { w, p: [x, y, ...] } in pixels of the photo.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android retouch | created
 */
import { P, put, settle, save, addBlob, removeThing, moveThing, newId } from './photo.js';
import { V } from './view.js';
import { net } from './phone.js';
import { frame } from './faces.js';
import { D } from './icons.js';
import * as F from './finder.js';
import { U, group, range } from './sheets.js';

export const RETOUCH = {
  'Remove': ['Remove something small', 'Remove a person', 'Move it somewhere else', 'Erase a shadow'],
  'Repair': ['Fix small spots', 'Copy from another place', 'Copy and blend in', 'Remove red eyes'],
  'Lighten, darken': ['Make a place lighter', 'Make a place darker', 'More color', 'Less color'],
  'Soften, push': ['Blur a place', 'Sharpen a place', 'Smudge', 'Push into shape', 'Make a place larger', 'Make a place smaller'],
  'Erase': ['Erase', 'Bring back']
};
const FIX = {
  'Remove something small': { size: 34, heal: true, hint: 'Paint over what should go' },
  'Remove a person': { tap: true, hint: 'Tap on a person or a thing' },
  'Move it somewhere else': { tap: true, move: true, hint: 'Tap on a person or a thing' }, 'Erase a shadow': { size: 70, k: 'shade', v: 85, hint: 'Paint over the whole shadow, and a little more' },
  'Fix small spots': { size: 24, heal: true, hint: 'Tap on a spot' },
  'Copy from another place': { size: 50, k: 'copy' }, 'Copy and blend in': { size: 50, k: 'copy', blend: true },
  'Remove red eyes': { size: 30, k: 'red', hint: 'Tap on a red eye' },
  'Make a place lighter': { size: 60, k: 'light', v: 55, hint: 'Paint over the place' }, 'Make a place darker': { size: 60, k: 'dark', v: 50, hint: 'Paint over the place' },
  'More color': { size: 60, k: 'color', v: 60, hint: 'Paint over the place' }, 'Less color': { size: 60, k: 'gray', v: 100, hint: 'Paint over the place' },
  'Blur a place': { size: 50, k: 'blur', v: 40, hint: 'Paint over the place' }, 'Sharpen a place': { size: 50, k: 'sharp', v: 50, hint: 'Paint over the place' },
  'Smudge': { size: 40, k: 'smudge', v: 70, hint: 'Pull the colors with your finger' },
  'Push into shape': { size: 110, push: 0, hint: 'Push gently with your finger' }, 'Make a place larger': { size: 120, push: 1, hint: 'Hold your finger on it' }, 'Make a place smaller': { size: 120, push: -1, hint: 'Hold your finger on it' },
  'Erase': { size: 50, k: 'erase', hint: 'Paint over what should be transparent' }, 'Bring back': { size: 50, k: 'back', hint: 'Paint over what should come back' }
};
const at = {}, sizes = {}, force = {};
const now = () => at[group()] || RETOUCH[group()][0];
const say = (s) => U.ui.toast(s);
const add = (f) => put({ fix: [...P.doc.fix, { key: newId('k'), ...f }] });

const fill = async (need) => { await save(); const r = await net('fill', need).catch(() => ({})); return r.picture || null; };
/* what was put somewhere else, as things that can be moved */
export const moved = () => (now() === 'Move it somewhere else' ? P.doc.fix.filter((f) => f.k === 'moved').map((f) => ({ id: 'fx:mv:' + f.m, k: 'fx', fx: true, x: f.x, y: f.y, r: f.r, size: f.size, high: f.size * f.high })) : []);
export const moveTo = (id, { x, y, r, size }, quick) => put({ fix: P.doc.fix.map((f) => ('fx:mv:' + f.m === id ? { ...f, x, y, r, size, key: newId('k') } : f)) }, quick);
export const dropMoved = (id) => { put({ fix: P.doc.fix.filter((f) => 'fx:mv:' + f.m !== id) }); V.sel = ''; };
/* takes away what the strokes or the mask cover */
export const heal = (what, words = 'Taking it away…') => U.ui.work(words, async () => {
  /* the network needs a lot of memory: what was done so far is safe before it starts. It is
   * not there, or does not work on this phone: what is built in does it */
  const f = await removeThing(what, fill);
  if (f) add(f); else say('That is too large, or outside of the photo');
});
export function redEyes() {
  const s = (P.faces || []).flatMap((f) => [0, 1].map((i) => ({ w: frame(f).size * .34, p: [f[936 + 2 * i], f[937 + 2 * i]] })));
  if (s.length) add({ k: 'red', s });
  return s.length;
}

export async function pickFix(n) {
  const t = FIX[n]; at[Object.keys(RETOUCH).find((g) => RETOUCH[g].includes(n))] = n; U.knob = '';
  if (t.k === 'copy') V.from = null;
  if (t.tap) F.ready().catch(() => {});
  if (n === 'Remove red eyes' && !P.doc.fix.some((f) => f.k === 'red')) { await U.ui.faces(); if (redEyes()) say('Done. Tap on an eye that is still red.'); }
}
/* how one finger works now: the mode, the size of the brush, and whether it works while it is held */
export function fixMode(n = now()) {
  const t = FIX[n]; V.brush = sizes[n] || t.size || V.brush; V.hold = t.push ? 1 : 0; V.over = t.k === 'copy' || t.k === 'red' ? 'rgba(255,255,255,.4)' : undefined;
  if (t.move && V.sel) return 'move';
  return t.tap || (t.k === 'copy' && !V.from) ? 'tap' : 'push' in t ? 'push' : 'paint';
}
export function fixSheet(cards, n = now()) {
  const t = FIX[n], last = P.doc.fix[P.doc.fix.length - 1], out = [...cards]; let slider = null;
  if (t.move) {
    const f = P.doc.fix.find((q) => q.k === 'moved' && 'fx:mv:' + q.m === V.sel), most = Math.max(P.w, P.h);
    if (V.sel) out.push({ n: 'Move another one', d: D.tap, pick: () => { V.sel = ''; } });
    return { cards: out, slider: f ? range('Size', Math.round(Math.sqrt(f.size / most) * 100), (v) => moveTo(V.sel, { ...f, size: most * v * v / 1e4 }, true), 8, 140) : null, hint: f ? 'Drag it, or turn it with the corner' : t.hint };
  }
  if (t.v && t.size) out.push(...['Brush size', 'Strength'].map((k) => ({ n: k, d: k === 'Strength' ? D.levels : D.spot, on: (U.knob || 'Brush size') === k, val: '' + (k === 'Strength' ? force[n] ?? t.v : Math.round(sizes[n] || t.size)), pick: () => { U.knob = k; } })));
  if (t.k === 'copy' && V.from) out.push({ n: 'Another source', d: D.pick, pick: () => { V.from = null; } });
  if (t.v && U.knob === 'Strength') slider = range('Strength', force[n] ?? t.v, (v) => { force[n] = v; const a = P.doc.fix, l = a[a.length - 1]; if (l && l.k === t.k) put({ fix: [...a.slice(0, -1), { ...l, v, key: newId('k') }] }, true); }, 5);
  else if (t.size) slider = range('Brush size', Math.round(sizes[n] || t.size), (v) => { sizes[n] = V.brush = v; }, 8, 180);
  const hint = t.k === 'copy' ? (V.from ? 'Now paint where it should go' : 'Tap on the place to copy from') : last && last.k === (t.k || 'patch') ? '' : t.hint;
  return { cards: out, slider, hint };
}
export const isFix = (n) => now() === n;

export function paintFix(stroke, n = now()) {
  const t = FIX[n], a = P.doc.fix, last = a[a.length - 1];
  if (t.heal) return heal({ strokes: [stroke] });
  if (t.k === 'copy') {
    const dx = V.from[0] - stroke.p[0], dy = V.from[1] - stroke.p[1];
    /* the source goes along with the brush */
    V.from = [V.from[0] + stroke.p[stroke.p.length - 2] - stroke.p[0], V.from[1] + stroke.p[stroke.p.length - 1] - stroke.p[1]];
    return add({ k: 'copy', dx, dy, blend: !!t.blend, s: [stroke] });
  }
  if (t.k === 'erase' || t.k === 'back') {
    const i = a.findIndex((f) => f.k === 'erase'), s = { ...stroke, a: t.k === 'erase' ? 1 : 0 };
    if (i < 0) return t.k === 'erase' ? add({ k: 'erase', s: [s] }) : say('Nothing was erased yet');
    return put({ fix: a.map((f, j) => (j === i ? { ...f, s: [...f.s, s], key: newId('k') } : f)) });
  }
  if (last && last.k === t.k) return put({ fix: [...a.slice(0, -1), { ...last, s: [...last.s, stroke], key: newId('k') }] });
  add({ k: t.k, v: force[n] ?? t.v, s: [stroke] });
}
export async function tapFix(x, y) {
  if (FIX[now()].k === 'copy') { V.from = [x, y]; return U.ui.sheet(); }
  if (FIX[now()].move) {
    /* one that was moved before is only taken again */
    const old = moved().find((m) => Math.abs(x - m.x) < m.size / 2 && Math.abs(y - m.y) < m.high / 2); if (old) { V.sel = old.id; return U.ui.sheet(); }
    const m = await U.ui.work('Looking at the photo…', () => F.tapAt(x, y)); if (!m) return say('Nothing was found there');
    return U.ui.work('Taking it out…', async () => { const f = await moveThing(m, fill); if (!f) return say('That is too large, or outside of the photo'); put({ fix: [...P.doc.fix, ...f] }); V.sel = 'fx:mv:' + f[1].m; });
  }
  const area = await U.ui.work('Looking at the photo…', () => F.tapAt(x, y));
  if (area) await heal({ area }); else say('Nothing was found there');
}

/* pushing: how far every place moved, in a coarse grid over the photo. It is one fix as
 * long as nothing else comes between */
let live = null;
Object.assign(V.on, {
  pushStart() {
    const a = P.doc.fix, l = a[a.length - 1], b = l && l.k === 'push' && P.blobs.get(l.id), w = P.w >= P.h ? 240 : Math.max(8, Math.round(240 * P.w / P.h)), h = P.w >= P.h ? Math.max(8, Math.round(240 * P.h / P.w)) : 240;
    live = { rest: b ? a.slice(0, -1) : a, w, h, data: b ? b.data : new Float32Array(2 * w * h), id: null };
  },
  pushed(a, b, width) {
    if (!live) return;
    const { w, h, data } = live, k = w / P.w, r = width * k / 2, cx = b[0] * k, cy = b[1] * k, how = (FIX[U.topic === 'retouch' ? now() : 'Push into shape'].push || 0) * .035, out = data.slice();
    let mx = (b[0] - a[0]) * k, my = (b[1] - a[1]) * k; const l = Math.hypot(mx, my), most = r * .35; if (!l && !how) return;
    if (l > most) { mx *= most / l; my *= most / l; }
    const read = (x, y, c) => { x = Math.min(Math.max(x, 0), w - 1.001); y = Math.min(Math.max(y, 0), h - 1.001); const ix = Math.floor(x), iy = Math.floor(y), fx = x - ix, fy = y - iy, i = 2 * (iy * w + ix) + c; return (data[i] * (1 - fx) + data[i + 2] * fx) * (1 - fy) + (data[i + 2 * w] * (1 - fx) + data[i + 2 * w + 2] * fx) * fy; };
    for (let y = Math.max(0, Math.floor(cy - r)); y <= Math.min(h - 1, cy + r); y++) for (let x = Math.max(0, Math.floor(cx - r)); x <= Math.min(w - 1, cx + r); x++) {
      const d = ((x + .5 - cx) ** 2 + (y + .5 - cy) ** 2) / r / r; if (d >= 1) continue;
      const f = (1 - d) ** 2, ex = how ? (cx - x - .5) * how * f : -mx * f, ey = how ? (cy - y - .5) * how * f : -my * f, i = 2 * (y * w + x);
      for (let c = 0; c < 2; c++) out[i + c] = read(x + ex, y + ey, c) + (c ? ey : ex) / w;
    }
    live.data = out; live.id = addBlob({ w, h, data: out }, live.id || 'none');
    put({ fix: [...live.rest, { k: 'push', key: live.id, id: live.id }] }, true);
  },
  pushStop() { live = null; settle(); U.ui.sheet(); }
});
