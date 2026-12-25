/* sheets.js — What is on the cards of every topic. A new tool is one line here.
 *
 * exports: TOPICS, NAMES, U (state of the interface), groups(), sheet(), useTool(),
 *          handMode(), and some of people.js
 * used_by: app.js
 * related: retouch.js, people.js — the cards of these topics
 * rules:   sheet() returns { cards, slider, hint }, nothing is kept in the cards.
 *          A card is { n: name, on, val, pick } and one of d, img, sw, st, art.
 *          The search uses the same cards, so every card needs its own name.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */
import { TOOLS, LOOKS, EASY, autoAdjust } from './tools.js';
import { P, put, histogram, DB, addPicture, cutPicture, lean, lookOf, cutOther } from './photo.js';
import { V, change, pageSize, toPage, CROPS, recenter } from './view.js';
import { TITLES, FONTS } from './items.js';
import { WEAR, STICK, BALLOONS } from './stickers.js';
import { icon, D } from './icons.js';
import { RETOUCH, pickFix, fixSheet, fixMode, isFix, paintFix, tapFix, moved } from './retouch.js';
import * as M from './people.js';
import * as F from './finder.js';

export const U = { topic: 'adjust', prev: 'adjust', grp: {}, tool: '', par: 0, easy: 'Brightness', edge: 'Soft edge', cut: 'Tap on a thing', ink: 3, thumbs: {}, fxThumbs: {}, kept: [], who: -1, job: '', fx: '', paint: '', ui: {} };
export const NAMES = { adjust: 'Adjust', looks: 'Looks', cutout: 'Cut Out', retouch: 'Retouch', portrait: 'Portrait', faces: 'Fun Faces', size: 'Crop & Size', text: 'Text', stick: 'Stickers', draw: 'Draw', layers: 'Layers', share: 'Save and share' };
export const TOPICS = ['adjust', 'looks', 'cutout', 'retouch', 'portrait', 'faces', 'size', 'text', 'stick', 'draw'];
export const INK = ['#FFFFFF', '#000000', '#5F6368', '#D93025', '#F57C00', '#FBC02D', '#2E7D32', '#00ACC1', '#1A73E8', '#5E35B1', '#D81B60', '#795548'];
const PAPER = { 'White': '#FFFFFF', 'Black': '#1C1C1E', 'Cream': '#F3E9DC', 'Rose': '#F7D6DC', 'Lilac': '#DCD2EE', 'Sky blue': '#CFE3F2', 'Mint': '#D5E8D4', 'Gray': '#7D8590', 'Berry': '#C25B6E', 'Violet': '#5A4A8A', 'Blue': '#2F5F8F', 'Green': '#4D7A5A' };

const G = {
  adjust: { 'Easy': ['Improve automatically', ...Object.keys(EASY).slice(0, 5), 'Black and white', 'Make it sharper', 'Remove grain'], 'Light': ['Levels', 'Curves', 'Exposure', 'Brightness-Contrast', 'Shadows-Highlights', 'White Balance', 'Stretch Contrast', 'Equalize', 'Threshold', 'Posterize'], 'Color': ['Strength of each color', 'Shift each color', 'Brightness of each color', 'Hue-Saturation', 'Color Balance', 'Color Temperature', 'Color Enhance', 'Colorize', 'Gradient Map', 'Mono Mixer', 'Desaturate', 'Sepia', 'Invert'], 'Detail': ['Sharpen (Unsharp Mask)', 'Noise Reduction', 'High Pass'] },
  looks: { 'Looks': ['Original', ...LOOKS, 'Look of another photo'], 'Effects': ['Dark corners', 'Spotlight', 'Tilt-shift', 'Lomo', 'Cross process', 'Faux HDR', 'Matte', 'Pencil sketch', 'Old photo', 'Soft glow', 'Cartoon', 'Oil painting', 'Big pixels', 'Blur'], 'Blur': ['Lens Blur', 'Linear Motion Blur', 'Circular Motion Blur', 'Zoom Motion Blur', 'Pixelize'], 'Artistic': ['Bloom', 'Vignette', 'Newsprint', 'Neon', 'Edge', 'Emboss', 'RGB Noise'], 'Distort': ['Whirl and Pinch', 'Spherize', 'Lens Distortion', 'Ripple', 'Waves', 'Kaleidoscope', 'Little Planet', 'Polar Coordinates', 'Glass Tile', 'Two halves'] },
  cutout: { 'Choose': ['Main subject', 'Tap on a thing', 'Paint over it', 'Rub away', 'Draw a box', 'Choose the rest instead', 'Choose nothing'], 'What to do': ['Keep only this', 'Blur the rest', 'Color splash', 'Keep as a sticker', 'Copy it'], 'Background': ['Remove the background', 'Blur the background', 'Another background', ...Object.keys(PAPER), 'Original background'], 'Edges': ['Soft edge', 'Larger or smaller'] },
  retouch: RETOUCH, portrait: M.PORTRAIT, faces: M.FACES,
  size: { 'Crop': ['Free', 'Square', 'Portrait post', 'Story', 'Wide', '3:2'], 'Turn': ['Turn left', 'Turn right', 'Mirror', 'Upside down', 'Straighten', 'Straighten automatically', 'Perspective'] },
  text: { 'Titles': Object.keys(TITLES), 'Color': ['*color'], 'Fonts': Object.keys(FONTS), 'Arrange': ['Opacity', 'Level it', 'To the middle', 'Bring to front', 'Send back'] },
  stick: { 'Word balloons': BALLOONS, 'Stickers': Object.keys(STICK).filter((n) => !BALLOONS.includes(n)), 'Props': Object.keys(WEAR).filter((n) => !/^(Cat|Dog|Bunny|Freckles|Doll|Beard|Clown)/.test(n)), 'My cut-outs': ['Someone from another photo', 'Add a picture', 'Make a new cut-out', '*kept'], 'Color': ['*color'], 'Arrange': ['Opacity', 'Flip it', 'Level it', 'Bring to front', 'Send back'] },
  draw: { 'Tools': ['Brush', 'Pencil', 'Marker', 'Neon pen', 'Erase'], 'Color': ['*ink'] },
  layers: { 'Order': ['Bring forward', 'Send back', 'Make a copy', 'Delete'] },
  share: { 'Shape': ['Original', 'Square', 'Portrait post', 'Story', 'Wide'], 'Border': ['No border', 'White border', 'Instant photo'], 'File type': ['JPG', 'PNG', 'WebP'], 'Size': ['Full size', '2048', '1080'], 'More photos': ['Same look on more photos'] }
};
export const groups = (t) => Object.keys(G[t]);
export const names = (t, g) => G[t][g].filter((n) => n[0] !== '*');
export const group = () => groups(U.topic)[U.grp[U.topic] || 0];
export const go = (topic, g) => { if (topic !== U.topic && !['layers', 'share'].includes(U.topic)) U.prev = U.topic; U.topic = topic; if (topic === 'cutout') F.ready().catch(() => {}); if (g) U.grp[topic] = groups(topic).indexOf(g); U.tool = U.job = U.paint = ''; U.pick = false; V.from = null; };

const item = () => P.doc.items.find((i) => i.id === V.sel);
const long = () => Math.max(P.w, P.h), sign = (v) => (v > 0 ? '+' : '') + v, newId = () => 'i' + Date.now().toString(36) + Math.random().toString(36).slice(2, 5);
export const range = (label, v, set, min = 0, max = 100, unit = '') => ({ label, v, min, max, set, show: max === 1 ? (v ? U.ui.T('On') : U.ui.T('Off')) : (min < 0 ? sign(v) : v) + unit });

/* a new item stands upright in the middle of what can be seen */
export function add(it) {
  const g = P.doc.geo, m = toPage(), [w, h] = pageSize(), c = g.crop || [0, 0, 1, 1], p = m.inverse().transformPoint(new DOMPoint((c[0] + c[2] / 2) * w, (c[1] + c[3] * (it.at || .5)) * h)), n = { id: newId(), x: p.x, y: p.y, r: -(g.rot * 90 + g.angle), ...it };
  delete n.at; put({ items: [...P.doc.items, n] }); V.sel = n.id; return n;
}
export const seen = () => { const c = P.doc.geo.crop || [0, 0, 1, 1], [w, h] = pageSize(); return Math.min(w * c[2], h * c[3] * 1.4); };

export async function useTool(n) {
  const t = TOOLS[n], has = P.doc.tools.some((x) => x.n === n);
  if (!has) { const v = t.p ? t.p.map((p) => p[3]) : t.auto ? t.auto(await histogram()) : []; put({ tools: [...P.doc.tools, { n, v }] }); }
  else if (!t.p) put({ tools: P.doc.tools.filter((x) => x.n !== n) });
  if (t.p) { U.tool = n; U.par = 0; }
}

/* selecting */
let working = null;
Object.assign(V.on, {
  maskStart() { const m = P.doc.mask || F.empty(); working = { ...F.maskFrom(m.data.slice(), m.w, m.h) }; },
  maskPaint(a, b, width, add) { F.stroke(working, a, b, width, add); U.ui.mask(working); },
  maskStop(ok) { const m = working; working = null; if (ok) put({ mask: m }); U.ui.mask(P.doc.mask); U.ui.sheet(); },
  tap: (x, y) => { if (U.pick) return U.ui.pickColor(x, y); if (U.topic === 'retouch') return tapFix(x, y); if (U.topic === 'portrait') return M.tapJob(x, y); return U.ui.work('Looking at the photo…', async () => {
    const m = P.doc.mask, k = m ? m.w / P.w : 0, inside = m && m.data[Math.floor(y * k) * m.w + Math.floor(x * k)] > 127, r = await F.tapAt(x, y);
    if (!r) return U.ui.toast('Nothing was found there');
    put({ mask: F.combine(m, r, !inside) });
  }); },
  painted: async (s) => { await (U.topic === 'retouch' ? paintFix(s) : M.paintJob(s)); U.ui.sheet(); },
  touch: (x, y) => { if (['portrait', 'faces'].includes(U.topic)) M.touch(x, y); },
  box: (b) => U.ui.work('Looking at the photo…', async () => put({ mask: F.combine(P.doc.mask, await F.boxAt(b), true) }))
});
/* what is behind the subject. Without a selection the main subject is found first */
export async function behind(bg) {
  if (!P.doc.mask) await U.ui.work('Looking for the main subject…', async () => { const m = await F.subject(); if (m) put({ mask: m }); else U.ui.toast('No subject was found. Tap on it.'); });
  if (P.doc.mask) put({ bg });
}
const KIND = { blur: 0, splash: 1, color: 2, picture: 3, clear: 4 };
const isBg = (kind, color) => P.doc.bg && P.doc.bg.kind === KIND[kind] && (color === undefined || P.doc.bg.color === color);
const toggle = (kind, more) => behind(isBg(kind, more && more.color) ? null : { kind: KIND[kind], amount: 50, ...more });
const pickAnother = () => U.ui.choose(async (files) => { const id = await addPicture(files[0]); await behind({ kind: KIND.picture, amount: 100, pic: id }); });
async function sticker(keepIt) {
  if (!P.doc.mask) return U.ui.toast('Tap on something first');
  await U.ui.work('Cutting it out…', async () => {
    const r = await cutPicture(); if (!r) return;
    const id = await addPicture(await r.canvas.convertToBlob({ type: 'image/png' }), keepIt ? { keep: true, time: Date.now() } : {});
    const it = { id: newId(), k: 'pic', pic: id, x: r.x, y: r.y, r: 0, size: r.w, f: 1 };
    if (keepIt) { U.kept = await U.ui.kept(); U.ui.toast('It is in Stickers, under My cut-outs'); } else { put({ items: [...P.doc.items, it] }); V.sel = it.id; go('stick', 'Arrange'); }
  });
}
export function setCrop(ratio) {
  const g = P.doc.geo, [w, h] = pageSize(), r = CROPS[ratio]; let c = g.crop;
  if (r) { const cw = Math.min(w, h * r), ch = cw / r; c = [(w - cw) / 2 / w, (h - ch) / 2 / h, cw / w, ch / h]; } else if (g.ratio === 'Free') c = null;
  put({ geo: { ...g, ratio, crop: c } }); recenter();
}
export function turn(n) {
  const g = P.doc.geo, c = g.crop, q = { ...g };
  if (n === 'Turn right') { q.rot = (g.rot + 1) % 4; if (c) q.crop = [1 - c[1] - c[3], c[0], c[3], c[2]]; }
  if (n === 'Turn left') { q.rot = (g.rot + 3) % 4; if (c) q.crop = [c[1], 1 - c[0] - c[2], c[3], c[2]]; }
  if (n === 'Upside down') { q.rot = (g.rot + 2) % 4; if (c) q.crop = [1 - c[0] - c[2], 1 - c[1] - c[3], c[2], c[3]]; }
  if (n === 'Mirror') { q.flip = -g.flip; q.rot = (4 - g.rot) % 4; q.angle = -g.angle; if (c) q.crop = [1 - c[0] - c[2], c[1], c[2], c[3]]; }
  if (CROPS[g.ratio] && g.rot % 2 !== q.rot % 2) q.ratio = 'Free';
  /* drawings follow the photo, letters stay readable */
  put({ geo: q, items: n === 'Mirror' ? P.doc.items.map((i) => (i.k === 'draw' ? i : { ...i, r: -(i.r || 0), f: -(i.f || 1) })) : P.doc.items });
}
export function order(id, how) {
  const a = [...P.doc.items], i = a.findIndex((x) => x.id === id); if (i < 0) return;
  const [it] = a.splice(i, 1), to = { 'Bring forward': i + 1, 'Send back': U.topic === 'layers' ? i - 1 : 0, 'Bring to front': a.length }[how];
  a.splice(Math.min(Math.max(to, 0), a.length), 0, it); put({ items: a });
}
export const remove = (id) => { if (id.startsWith('fx:')) return M.takeOff(id); put({ items: P.doc.items.filter((i) => i.id !== id) }); if (V.sel === id) V.sel = ''; };
export const copy = (id) => { const i = P.doc.items.find((x) => x.id === id), d = long() * .03, n = { ...i, id: newId(), x: i.x + d, y: i.y + d }; if (i.k === 'draw') { n.x = n.y = 0; } put({ items: [...P.doc.items, n] }); V.sel = n.id; };
V.on.remove = remove; V.on.copy = copy;
V.on.drawId = () => { const a = P.doc.items, l = a[a.length - 1]; if (l && l.k === 'draw' && !l.h) return l.id; const n = { id: newId(), k: 'draw', x: 0, y: 0, strokes: [] }; P.doc = { ...P.doc, items: [...a, n] }; U.fresh = a; return n.id; };
V.on.drawStop = () => { if (U.fresh) { P.doc = { ...P.doc, items: U.fresh }; U.fresh = null; } };
V.on.drawn = ({ id, stroke }) => { const now = P.doc.items; if (U.fresh) { P.doc = { ...P.doc, items: U.fresh }; U.fresh = null; } put({ items: now.map((i) => (i.id === id ? { ...i, strokes: [...i.strokes, stroke] } : i)) }); };

const arrange = (n, it) => {
  if (!it) return U.ui.toast('Tap something on the photo first');
  if (n === 'Flip it') change(it.id, (i) => ({ f: -(i.f || 1) }));
  if (n === 'Level it') change(it.id, () => ({ r: -(P.doc.geo.rot * 90 + P.doc.geo.angle) }));
  if (n === 'To the middle') { const c = P.doc.geo.crop || [0, 0, 1, 1], [w, h] = pageSize(), p = toPage().inverse().transformPoint(new DOMPoint((c[0] + c[2] / 2) * w, (c[1] + c[3] / 2) * h)); change(it.id, () => ({ x: p.x, y: p.y })); }
  if (n === 'Bring to front' || n === 'Send back') order(it.id, n);
};
const colors = (now, set) => [...INK.map((c) => ({ sw: c, on: now === c, pick: () => set(c) })), { n: 'Any color', d: D.pick, pick: () => U.ui.anyColor(now || '#38A4FF', set) }];
const title = (n) => { const it = item(); if (it && it.k === 'text') change(it.id, () => ({ style: n, font: undefined, color: undefined })); else { add({ k: 'text', style: n, t: U.ui.T('Your title'), size: seen() * .13, at: .8 }); U.ui.edit(V.sel, true); } };
const stick = (n) => add({ k: 'stick', n, f: 1, size: seen() * (BALLOONS.includes(n) ? .48 : .3), at: BALLOONS.includes(n) ? .22 : .5, ...(BALLOONS.includes(n) ? { t: U.ui.T(n === 'Shout' ? 'WOW!' : 'Hello!') } : {}) });

/* what a tap on a card does: also from the search */
export async function pick(topic, n) {
  const d = P.doc, a = d.adj, it = item();
  if (n === 'Look of another photo' && !d.tools.some((t) => t.n === n)) return U.ui.choose((f) => U.ui.work('Looking at the photo…', async () => { const b = await createImageBitmap(f[0]), x = await lookOf(b); b.close(); put({ tools: [...P.doc.tools.filter((t) => t.n !== n), { n, v: [65], x }] }); go('looks', 'Looks'); U.tool = n; U.par = 0; }));
  if (TOOLS[n]) return useTool(n);
  if (topic === 'adjust') {
    if (n === 'Improve automatically') { const old = { ...a, auto: 0, light: 0, contrast: 0, dark: 0, color: 0 }; return put({ adj: a.auto ? old : { ...a, ...autoAdjust(await histogram({ ...d, adj: {}, tools: [], look: '' })) } }); }
    if (n === 'Black and white') return put({ adj: { ...a, bw: a.bw ? 0 : 1 } });
    U.easy = n;
  } else if (topic === 'retouch') return pickFix(n);
  else if (topic === 'portrait') return M.pickJob(n);
  else if (topic === 'faces') return M.pickFun(n);
  else if (topic === 'looks') put({ look: n === 'Original' || d.look === n ? '' : n });
  else if (topic === 'cutout') {
    if (n === 'Main subject') { await U.ui.work('Looking for the main subject…', async () => { const m = await F.subject(); if (m) put({ mask: m }); else U.ui.toast('No subject was found. Tap on it.'); }); if (P.doc.mask) U.grp.cutout = 1; return; }
    if (n === 'Choose the rest instead') return d.mask ? put({ mask: F.invert(d.mask) }) : U.ui.toast('Tap on something first');
    if (n === 'Choose nothing') return put({ mask: null, bg: null });
    if (names('cutout', 'Choose').includes(n)) { U.cut = n; if (n === 'Tap on a thing' || n === 'Draw a box') F.ready().catch(() => {}); return; }
    if (n === 'Keep only this') return behind({ kind: 4 });
    if (n === 'Remove the background') return toggle('clear');
    if (n === 'Blur the rest' || n === 'Blur the background') return toggle('blur');
    if (n === 'Color splash') return toggle('splash', { amount: 100 });
    if (n === 'Keep as a sticker') return sticker(true);
    if (n === 'Copy it') return sticker(false);
    if (n === 'Another background') return pickAnother();
    if (n === 'Original background') return put({ bg: null });
    if (PAPER[n]) return toggle('color', { color: parseInt(PAPER[n].slice(1), 16) });
    U.edge = n;
  } else if (topic === 'size') { if (n in CROPS) setCrop(n); else if (n === 'Straighten automatically') { const v = await lean(); if (!v) return U.ui.toast('It is straight, or has no clear lines'); put({ geo: { ...d.geo, angle: -v * d.geo.flip } }); } else if (n !== 'Straighten') turn(n); }
  else if (topic === 'text') { if (TITLES[n]) return title(n); if (!it || it.k !== 'text') return U.ui.toast('Tap a title on the photo first'); if (FONTS[n]) return change(it.id, () => ({ font: n })); arrange(n, it); }
  else if (topic === 'stick') {
    if (STICK[n] || WEAR[n]) return stick(n);
    if (n === 'Someone from another photo') return U.ui.choose((f) => U.ui.work('Cutting it out…', async () => {
      const b = await createImageBitmap(f[0]), m = await F.inPicture(b, () => F.subject()), c = m && await cutOther(b, m); b.close(); if (!c) return U.ui.toast('No subject was found there');
      const id = await addPicture(await c.convertToBlob({ type: 'image/png' })); add({ k: 'pic', pic: id, f: 1, size: seen() * .6 }); go('stick', 'Arrange');
    }));
    if (n === 'Add a picture') return U.ui.choose(async (f) => { const id = await addPicture(f[0]); add({ k: 'pic', pic: id, f: 1, size: seen() * .55 }); });
    if (n === 'Make a new cut-out') { go('cutout', 'Choose'); return U.ui.toast('Tap on something, then Keep as a sticker'); }
    arrange(n, it);
  } else if (topic === 'draw') V.pen = { ...V.pen, n };
  else if (topic === 'layers') { if (!it) return U.ui.toast('Tap a layer first'); if (n === 'Delete') remove(it.id); else if (n === 'Make a copy') copy(it.id); else order(it.id, n); }
  else if (topic === 'share') {
    if (n === 'Same look on more photos') return U.ui.many();
    const o = { ...d.out };
    if (G.share.Shape.includes(n)) o.shape = n; else if (G.share.Border.includes(n)) o.border = n === 'No border' ? '' : n; else if (G.share['File type'].includes(n)) o.type = n; else o.size = +n || 0;
    put({ out: o });
  }
}

const ON = {
  adjust: (n) => { const a = P.doc.adj; return n === 'Improve automatically' ? !!a.auto : n === 'Black and white' ? !!a.bw : U.easy === n; },
  looks: (n) => (n === 'Original' ? !P.doc.look : P.doc.look === n),
  cutout: (n) => (PAPER[n] ? isBg('color', parseInt(PAPER[n].slice(1), 16)) : { 'Keep only this': isBg('clear'), 'Remove the background': isBg('clear'), 'Blur the rest': isBg('blur'), 'Blur the background': isBg('blur'), 'Color splash': isBg('splash'), 'Another background': isBg('picture') }[n] ?? (U.cut === n || U.edge === n)),
  size: (n) => P.doc.geo.ratio === n || n === 'Straighten' && !!P.doc.geo.angle,
  retouch: isFix, portrait: M.jobOn, faces: M.funOn,
  text: (n) => { const i = item(); return !!i && i.k === 'text' && (i.style === n || (i.font || (TITLES[i.style] || {}).font) === n); },
  stick: () => false, draw: (n) => V.pen.n === n, layers: () => false,
  share: (n) => { const o = P.doc.out; return n === o.shape || n === (o.border || 'No border') || n === o.type || n === (o.size ? String(o.size) : 'Full size'); }
};

export function sheet() {
  const t = U.topic, g = group(), d = P.doc, it = item(); let slider = null, hint = '';
  if (t === 'portrait' && U.job) return M.jobSheet();
  if (U.tool) {
    const T = TOOLS[U.tool], i = d.tools.findIndex((x) => x.n === U.tool);
    if (i < 0) U.tool = '';
    else {
      const v = d.tools[i].v, p = T.p[U.par], set = (x) => put({ tools: d.tools.map((q, j) => (j === i ? { ...q, v: q.v.map((y, k) => (k === U.par ? x : y)) } : q)) }, true);
      return { cards: T.p.map((q, j) => ({ n: q[0], d: icon(q[0], t), on: j === U.par, val: q[2] === 1 ? U.ui.T(v[j] ? 'On' : 'Off') : q[1] < 0 ? sign(v[j]) : '' + v[j], pick: () => { U.par = j; } })), slider: range(p[0], v[U.par], set, p[1], p[2]), hint };
    }
  }
  let cards = G[t][g].flatMap((n) => {
    if (n === '*color') return colors(it && it.color, (c) => { if (!item()) return U.ui.toast('Tap something on the photo first'); change(V.sel, () => ({ color: c })); });
    if (n === '*ink') return [...colors(V.pen.c, (c) => { V.pen = { ...V.pen, c }; if (V.pen.n === 'Erase') V.pen.n = 'Brush'; }), { n: 'From the photo', d: D.tap, on: U.pick, pick: () => { U.pick = !U.pick; } }];
    if (n === '*kept') return U.kept.map((k) => ({ n: '', img: k.url, clear: true, pick: async () => { const id = await U.ui.useKept(k); add({ k: 'pic', pic: id, f: 1, size: seen() * .5 }); } }));
    const c = { n, d: icon(n, t), on: TOOLS[n] ? d.tools.some((x) => x.n === n) : ON[t](n), pick: () => pick(t, n) };
    if (t === 'looks' && g === 'Looks' && !TOOLS[n]) { c.img = U.thumbs[n]; delete c.d; }
    if (t === 'text' && g === 'Titles') { c.title = n; delete c.d; }
    if (t === 'text' && g === 'Fonts') { c.font = FONTS[n]; delete c.d; }
    if (t === 'stick' && (STICK[n] || WEAR[n])) { c.art = STICK[n] || WEAR[n]; delete c.d; }
    if (PAPER[n]) { c.sw = PAPER[n]; delete c.d; }
    if (t === 'size' || t === 'share') c.d = { Free: D.size, Original: D.r45, Square: D.r11, 'Portrait post': D.r45, Story: D.r916, Wide: D.r169, '3:2': D.orig }[n] || c.d;
    if (EASY[n] && d.adj[EASY[n]]) c.val = sign(d.adj[EASY[n]]);
    return [c];
  });
  if (t === 'adjust' && g === 'Easy') { const k = EASY[U.easy], one = ['dark', 'sharp', 'grain'].includes(k); slider = range(U.easy, d.adj[k] || 0, (v) => put({ adj: { ...P.doc.adj, [k]: v, auto: 0 } }, true), one ? 0 : -100); }
  if (t === 'looks' && g === 'Looks' && d.look) slider = range('How much', d.lookAmt, (v) => put({ lookAmt: v }, true));
  if (t === 'retouch') return fixSheet(cards);
  if (t === 'faces') return M.funSheet(cards, g);
  if (t === 'portrait' && (P.faces || []).length > 1 && !d.port.length) hint = 'Tap on the person you want to change';
  if (t === 'cutout') {
    if (g === 'Choose') { hint = { 'Tap on a thing': 'Tap a person, an animal or a thing', 'Paint over it': 'Paint over what you want', 'Rub away': 'Rub over what does not belong', 'Draw a box': 'Draw a box around it' }[U.cut]; if (/Paint|Rub/.test(U.cut)) slider = range('Brush size', V.brush, (v) => { V.brush = v; }, 6, 120); }
    else if (g === 'Edges') { const k = U.edge === 'Soft edge' ? 'soft' : 'grow'; slider = range(U.edge, d.edge[k], (v) => put({ edge: { ...P.doc.edge, [k]: v } }, true), k === 'soft' ? 0 : -100); if (!d.mask) hint = 'Choose something first'; }
    else if (d.bg && (d.bg.kind === 0 || d.bg.kind === 1)) slider = range('How much', d.bg.amount, (v) => put({ bg: { ...P.doc.bg, amount: v } }, true));
    else if (d.bg) hint = 'Nothing is deleted, undo any time';
  }
  if (t === 'size') slider = range('Straighten', d.geo.angle, (v) => put({ geo: { ...P.doc.geo, angle: v } }, true), -45, 45, '°');
  if (t === 'text' || t === 'stick') {
    if (it && it.k !== 'draw') slider = g === 'Arrange' ? range('Opacity', it.o ?? 100, (v) => change(it.id, () => ({ o: v }), true), 5) : range('Size', Math.round(Math.sqrt(it.size / long()) * 100), (v) => change(it.id, () => ({ size: long() * v * v / 1e4 }), true), 12, 140);
    if (t === 'text' && !it) hint = 'Tap a style and type';
  }
  if (t === 'draw') { slider = range('Brush size', Math.round(Math.sqrt(V.pen.w) * 10), (v) => { V.pen = { ...V.pen, w: Math.max(1, v * v / 100) }; }, 10, 100); hint = U.pick ? 'Tap a color in the photo' : d.items.some((i) => i.k === 'draw') ? '' : 'One finger draws, two move the photo'; }
  if (t === 'layers' && it) slider = range('Opacity', it.o ?? 100, (v) => change(it.id, () => ({ o: v }), true), 5);
  if (t === 'share') { const o = d.out; if (g === 'File type' && o.type !== 'PNG') slider = range('Quality', o.quality, (v) => put({ out: { ...P.doc.out, quality: v } }, true), 40); }
  return { cards, slider, hint };
}

/* the list of layers, the top one first */
export function layers() {
  const d = P.doc, hid = d.hid, out = d.items.map((i) => ({ id: i.id, n: i.k === 'text' ? i.t.replace(/\n/g, ' ') : i.k === 'draw' ? U.ui.T('Drawing') : i.k === 'pic' ? U.ui.T('Picture') : i.t ? i.t : U.ui.T(i.n), own: i.k !== 'stick' || !!i.t, d: { text: D.text, draw: D.draw, pic: D.pic, stick: D.stick }[i.k], h: i.h, eye: () => change(i.id, (x) => ({ h: !x.h })) })).reverse();
  const flag = (k) => () => put({ hid: { ...P.doc.hid, [k]: !P.doc.hid[k] } });
  if (d.look) out.push({ n: U.ui.T('Look') + ': ' + U.ui.T(d.look), img: U.thumbs[d.look], h: hid.look, eye: flag('look'), del: () => put({ look: '' }), open: () => go('looks', 'Looks') });
  d.tools.map((t, i) => out.push({ i, n: U.ui.T(t.n), d: icon(t.n, 'looks'), h: t.h, eye: () => put({ tools: P.doc.tools.map((x) => (x.n === t.n ? { ...x, h: !x.h } : x)) }), del: () => put({ tools: P.doc.tools.filter((x) => x.n !== t.n) }), open: () => { const k = ['adjust', 'looks'].find((q) => groups(q).some((g) => names(q, g).includes(t.n))); go(k, groups(k).find((g) => names(k, g).includes(t.n))); if (TOOLS[t.n].p) { U.tool = t.n; U.par = 0; } } }));
  if (Object.entries(d.adj).some(([k, v]) => k !== 'auto' && v)) out.push({ n: U.ui.T('Light and colors'), d: D.adjust, h: hid.adj, eye: flag('adj'), del: () => put({ adj: {} }), open: () => go('adjust', 'Easy') });
  if (Object.values(d.fun).some((o) => Object.values(o.a).some((v) => v))) out.push({ n: U.ui.T(Object.values(d.fun).some((o) => Object.keys(o.a).some((n) => o.a[n] && !n.startsWith('Gaze'))) ? 'Fun Faces' : 'Eye direction'), d: D.faces, h: hid.fun, eye: flag('fun'), del: () => put({ fun: {} }), open: () => go('faces', 'Dress up') });
  if (d.port.length) out.push({ n: U.ui.T('Portrait') + ': ' + [...new Set(d.port.map((o) => U.ui.T(o.n)))].join(', '), d: D.portrait, h: hid.port, eye: flag('port'), del: () => put({ port: [] }), open: () => go('portrait', 'Skin') });
  if (d.bg) out.push({ n: U.ui.T('Background'), d: D.cutout, h: hid.bg, eye: flag('bg'), del: () => put({ bg: null }), open: () => go('cutout', 'Background') });
  if (d.fix.length) out.push({ n: U.ui.T('Retouch'), d: D.retouch, h: hid.fix, eye: flag('fix'), del: () => put({ fix: [] }), open: () => go('retouch', 'Repair') });
  out.push({ n: U.ui.T('Photo'), img: U.thumbs.Original });
  return out;
}

/* how one finger works in the topics with people */
export const handMode = () => (U.topic === 'retouch' ? fixMode() : U.topic === 'portrait' && U.job ? M.jobMode() : 'move');
export const parts = () => (U.topic === 'faces' ? M.wearables() : U.topic === 'retouch' ? moved() : []);
export const { look, strip, areaLine, jobOn, choose, ring, resetJob, dropJob, forgetFaces } = M;
