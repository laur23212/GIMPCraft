/* items.js — Draws what lies on the photo: titles, stickers, pictures and drawings.
 *
 * exports: drawItem(), itemSize(), TITLES, FONTS, pictures, ink()
 * used_by: view.js, sheets.js, app.js
 * rules:   x and y are pixels of the photo, "size" is the height of a letter or the
 *          width of a sticker in pixels of the photo.
 *          The styles of the titles are the ones of app/operations/gimptitlestyle.c.
 *          An item is drawn once and kept as a picture until it changes.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */
import { WEAR, STICK, BALLOONS } from './stickers.js';

export const FONTS = { 'Montserrat Bold': 'gc-bold', 'Montserrat Black': 'gc-black', 'Montserrat Medium': 'gc-medium', 'Bebas Neue': 'gc-bebas', 'Bangers': 'gc-bangers', 'Coiny': 'gc-coiny', 'Sigmar': 'gc-sigmar', 'Kaushan Script': 'gc-kaushan', 'EB Garamond Medium': 'gc-garamond' };
/* font, size, space, color, then the tints: [turn of the hue, light from -1 to 1] */
export const TITLES = {
  'Clean': { font: 'Montserrat Bold', k: .85, sp: 0, color: '#ffffff', shadow: [.03, .16, .75] },
  'Pop': { font: 'Montserrat Black', k: .9, sp: 0, color: '#ffffff', line: [.07, [0, -1]], shadow: [.06, .12, .6] },
  'Neon': { font: 'Coiny', k: 1, sp: .02, color: '#ff39e4', fill: [[0, .88], [0, .8], [0, .7]], line: [.025, [0, 0]], glow: [.36, 1.25, [-18, 0]], shadow: [0, .55, .6] },
  'Gold': { font: 'EB Garamond Medium', k: 1.15, sp: .05, color: '#e2ab3f', fill: [[8, .78], [0, .12], [-6, -.2]], line: [.016, [-6, -.78]], glow: [.22, .4, [0, 0]], shadow: [.04, .12, .75] },
  'Sunset': { font: 'Sigmar', k: .9, sp: .02, color: '#ffb84d', fill: [[8, .3], [-18, .12], [-68, .2]], line: [.045, [-126, -.3]], deep: [.045, .085, [-126, -.45]], shadow: [.02, .12, .4] },
  'Comic': { font: 'Bangers', k: 1.2, sp: .02, color: '#ffd92e', fill: [[0, .15], [0, 0], [-14, 0]], line: [.035, [0, -1]], deep: [.055, .05, [0, -1]] },
  'Brush': { font: 'Kaushan Script', k: 1.15, sp: 0, color: '#2f8fd0', line: [.05, [0, 1]], shadow: [.04, .12, .5] },
  'Label': { font: 'Montserrat Bold', k: .75, sp: 0, color: '#ffe11a', shadow: [.04, .14, .35], box: .32 },
  'Movie': { font: 'Bebas Neue', k: 1.15, sp: .14, color: '#ffffff', fill: [[0, 0], [0, 0], [0, -.28]], shadow: [.02, .3, .85] },
  'Block': { font: 'Montserrat Black', k: .95, sp: .01, color: '#ff5547', fill: [[6, .3], [0, 0], [0, 0]], deep: [-.07, .1, [-6, -.52]], shadow: [.06, .16, .5] },
  'Bubble': { font: 'Coiny', k: 1, sp: .03, color: '#ff6fae', fill: [[0, .35], [0, 0], [14, 0]], line: [.05, [0, 1]], line2: [.045, [0, -.45]], shadow: [.05, .1, .35] },
  'Elegant': { font: 'EB Garamond Medium', k: 1.1, sp: .08, color: '#ffffff', shadow: [.02, .2, .8] },
  'Plain': { font: 'Montserrat Medium', k: .8, sp: 0, color: '#ffffff' }
};
export const pictures = new Map();  /* id of a picture -> ImageBitmap */

const rgb = (c) => [1, 3, 5].map((i) => parseInt(c.slice(i, i + 2), 16) / 255);
const bright = ([r, g, b]) => .3 * r + .59 * g + .11 * b;
const css = (c, a = 1) => `rgba(${c.map((x) => Math.round(Math.min(Math.max(x, 0), 1) * 255)).join()},${a})`;
function tint(color, [turn, light]) {
  const a = turn * Math.PI / 180, c = Math.cos(a), s = Math.sin(a) / Math.sqrt(3), k = (1 - c) / 3;
  return color.map((_, i) => { const v = Math.min(Math.max(color[i] * (c + k) + color[(i + 1) % 3] * (k - s) + color[(i + 2) % 3] * (k + s), 0), 1); return light > 0 ? v + (1 - v) * light : v * (1 + light); });
}
/* a black line around black letters would not be seen, nor white on white */
const lineTint = (color, [h, l]) => tint(color, [h, (l <= -1 && bright(color) < .22) || (l >= 1 && bright(color) > .85) ? -l : l]);

const probe = new OffscreenCanvas(8, 8).getContext('2d');
function lay(it, size) {
  const st = TITLES[it.style] || TITLES.Plain, font = `${size}px ${FONTS[it.font || st.font]}, sans-serif`;
  probe.font = font; probe.letterSpacing = st.sp * size + 'px';
  const rows = (it.t || ' ').split('\n'), w = Math.max(...rows.map((r) => probe.measureText(r).width - st.sp * size), size * .3), m = probe.measureText('ÂHg');
  const up = m.actualBoundingBoxAscent, down = m.actualBoundingBoxDescent, step = (up + down) * 1.12;
  return { st, font, rows, w, h: step * (rows.length - 1) + up + down, up, step };
}

/* width and height in pixels of the photo, without shadows */
export function itemSize(it) {
  if (it.k === 'text') { const l = lay(it, it.size * (TITLES[it.style] || TITLES.Plain).k), b = (l.st.box || .08) * it.size; return [l.w + 2 * b, l.h + 2 * b]; }
  if (it.k === 'stick') { const b = (STICK[it.n] || WEAR[it.n])[0]; return [it.size, it.size * b[3] / b[2]]; }
  if (it.k === 'pic') { const p = pictures.get(it.pic); return [it.size, it.size * (p ? p.height / p.width : 1)]; }
  return [0, 0];
}

function drawTitle(c, it, s) {
  const size = it.size * s * (TITLES[it.style] || TITLES.Plain).k, l = lay(it, size), st = l.st, e = it.size * s, color = rgb(it.color || st.color);
  const each = (f) => l.rows.forEach((r, i) => { probe.font = l.font; probe.letterSpacing = st.sp * size + 'px'; f(r, -(probe.measureText(r).width - st.sp * size) / 2, -l.h / 2 + l.up + i * l.step); });
  c.font = l.font; c.letterSpacing = st.sp * size + 'px'; c.lineJoin = 'round'; c.textBaseline = 'alphabetic';
  const line = st.line ? st.line[0] * e : 0, wide = line + (st.line2 ? st.line2[0] * e : 0);
  const body = () => { c.lineWidth = 2 * wide; each((r, x, y) => { if (wide) c.strokeText(r, x, y); c.fillText(r, x, y); }); };
  if (st.box) {
    const b = st.box * e;
    if (st.shadow) { c.shadowColor = css([0, 0, 0], st.shadow[2]); c.shadowBlur = st.shadow[1] * e; c.shadowOffsetY = st.shadow[0] * e; }
    c.fillStyle = css(color); c.beginPath(); c.roundRect(-l.w / 2 - b, -l.h / 2 - b, l.w + 2 * b, l.h + 2 * b, e * .14); c.fill();
    c.shadowColor = 'transparent'; c.fillStyle = bright(color) > .5 ? '#14161a' : '#ffffff';
    each((r, x, y) => c.fillText(r, x, y));
    return;
  }
  if (st.shadow) { c.save(); c.shadowColor = css([0, 0, 0], st.shadow[2]); c.shadowBlur = st.shadow[1] * e; c.shadowOffsetY = st.shadow[0] * e; c.fillStyle = c.strokeStyle = '#000'; body(); c.restore(); }
  if (st.glow) { c.save(); const g = tint(color, st.glow[2]); c.fillStyle = c.strokeStyle = css(g); c.shadowColor = css(g, Math.min(st.glow[1], 1)); for (const k of st.glow[1] > 1 ? [1.6, .8, .4] : [1]) { c.shadowBlur = st.glow[0] * e * k; body(); } c.restore(); }
  if (st.deep) {
    const n = Math.max(2, Math.ceil(Math.max(Math.abs(st.deep[0]), st.deep[1]) * e));
    c.fillStyle = c.strokeStyle = css(lineTint(color, st.deep[2]));
    for (let i = n; i > 0; i--) { c.save(); c.translate(st.deep[0] * e * i / n, st.deep[1] * e * i / n); body(); c.restore(); }
  }
  if (st.line2) { c.fillStyle = c.strokeStyle = css(lineTint(color, st.line2[1])); body(); }
  if (line) { c.strokeStyle = css(lineTint(color, st.line[1])); c.lineWidth = 2 * line; each((r, x, y) => c.strokeText(r, x, y)); }
  each((r, x, y) => {
    if (st.fill) { const g = c.createLinearGradient(0, y - l.up, 0, y + (l.step - l.up) * .3); st.fill.forEach((f, i) => g.addColorStop(i / 2, css(tint(color, f)))); c.fillStyle = g; } else c.fillStyle = css(color);
    c.fillText(r, x, y);
  });
}

function drawSticker(c, it, s) {
  const [box, ...parts] = STICK[it.n] || WEAR[it.n], k = it.size * s / box[2], h = box[3] * k;
  c.save(); c.scale(it.f || 1, 1); c.scale(k, k); c.translate(-box[0] - box[2] / 2, -box[1] - box[3] / 2); c.lineJoin = c.lineCap = 'round';
  for (const [d, fill, line, width, a] of parts) {
    const p = new Path2D(d);
    if (fill !== 'none') { c.globalAlpha = a ?? 1; c.fillStyle = it.color && BALLOONS.includes(it.n) ? it.color : fill; c.fill(p); c.globalAlpha = 1; }
    if (line && line !== 'none') { c.strokeStyle = line; c.lineWidth = width; c.stroke(p); }
  }
  c.restore();
  if (!it.t) return;
  /* the words: as large as they fit into the balloon */
  const W = it.size * s * .74, H = h * .46, words = it.t.split(/\s+/);
  let f = h * .3, rows;
  for (; f > 3; f *= .93) {
    c.font = `${f}px ${FONTS.Bangers}, sans-serif`; rows = [''];
    for (const w of words) { const t = rows[rows.length - 1]; if (t && c.measureText(t + ' ' + w).width > W) rows.push(w); else rows[rows.length - 1] = t ? t + ' ' + w : w; }
    if (rows.length * f * 1.08 <= H && rows.every((r) => c.measureText(r).width <= W)) break;
  }
  c.fillStyle = it.color && bright(rgb(it.color)) < .45 ? '#ffffff' : '#14202B'; c.textAlign = 'center'; c.textBaseline = 'middle';
  rows.forEach((r, i) => c.fillText(r, 0, -h * (it.n === 'Caption box' ? .014 : .056) + (i - (rows.length - 1) / 2) * f * 1.08));
}

/* lines drawn with the finger, "at" is the matrix from the photo to the canvas */
export function ink(strokes, w, h, at) {
  const o = new OffscreenCanvas(w, h), c = o.getContext('2d');
  c.setTransform(at); c.lineCap = c.lineJoin = 'round';
  for (const k of strokes) {
    const p = k.p, d = new Path2D();
    d.moveTo(p[0], p[1]);
    if (p.length < 5) d.lineTo(p[0] + .01, p[1]);
    for (let i = 2; i < p.length - 2; i += 2) d.quadraticCurveTo(p[i], p[i + 1], (p[i] + p[i + 2]) / 2, (p[i + 1] + p[i + 3]) / 2);
    if (p.length > 4) d.lineTo(p[p.length - 2], p[p.length - 1]);
    c.globalCompositeOperation = k.n === 'Erase' ? 'destination-out' : 'source-over';
    c.strokeStyle = k.c; c.lineWidth = k.w; c.globalAlpha = k.n === 'Marker' ? .45 : 1;
    const zoom = Math.hypot(at.a, at.b);
    if (k.n === 'Brush') { c.shadowBlur = k.w * zoom * .35; c.shadowColor = k.c; c.lineWidth = k.w * .72; }
    if (k.n === 'Neon pen') { c.shadowColor = k.c; for (const b of [1.6, .8]) { c.shadowBlur = k.w * zoom * b; c.stroke(d); } c.shadowBlur = 0; c.strokeStyle = '#fff'; c.lineWidth = k.w * .45; }
    c.stroke(d);
    c.shadowBlur = 0; c.shadowColor = 'transparent';
  }
  return o;
}

const kept = new Map();
export const forget = () => kept.clear();
/* draws an item around (0, 0), "zoom" is how large a pixel of the photo is there */
export function drawItem(c, it, zoom, exact) {
  const draw = (x, s) => (it.k === 'text' ? drawTitle(x, it, s) : drawSticker(x, it, s));
  if (it.k === 'pic') { const p = pictures.get(it.pic), [w, h] = itemSize(it); if (p) { c.save(); c.scale(it.f || 1, 1); c.imageSmoothingQuality = 'high'; c.drawImage(p, -w / 2, -h / 2, w, h); c.restore(); } return; }
  const key = JSON.stringify([it.k, it.n, it.t, it.style, it.color, it.font, it.size, it.f]);
  let e = kept.get(it.id);
  if (!e || e.key !== key || e.s < zoom * .7 || e.s > zoom * 3 || exact) {
    const [w, h] = itemSize(it), pad = it.k === 'text' ? it.size * .75 : it.size * .05, s = Math.min(exact ? zoom : zoom * 1.25, 4096 / (Math.max(w, h) + 2 * pad));
    const o = new OffscreenCanvas(Math.max(1, Math.ceil((w + 2 * pad) * s)), Math.max(1, Math.ceil((h + 2 * pad) * s))), x = o.getContext('2d');
    x.translate(o.width / 2, o.height / 2); draw(x, s);
    e = { key, s, o };
    if (!exact) { kept.set(it.id, e); if (kept.size > 40) kept.delete(kept.keys().next().value); }
  }
  c.imageSmoothingQuality = 'high';
  c.drawImage(e.o, -e.o.width / 2 / e.s, -e.o.height / 2 / e.s, e.o.width / e.s, e.o.height / e.s);
}
