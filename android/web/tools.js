/* tools.js — Every tool that changes the photo: its settings, and what the engine does.
 *
 * exports: TOOLS, LOOKS, EASY, BENDS, steps(), autoAdjust(), curveLut()
 * used_by: worker.js, app.js, sheets.js
 * rules:   Sizes are parts of the long side L of the picture that is calculated,
 *          never pixels: the preview has to look like the saved photo.
 *          A tool has "p" (name, least, most, at the start) and "run" (v, L), which
 *          returns steps: [engine function, ...arguments], or a point operation.
 *          The names are the ones of the desktop, so its translations fit.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */

export const LOOKS = ['Bright', 'Pastel', 'Rose', 'Golden hour', 'Light leak', 'Film', 'Vintage', 'Moody', 'Black & white'];

const N = 1024, clamp = (x, a = 0, b = 1) => Math.min(Math.max(x, a), b);

/* point operations, see engine.c */
const lut = (r, g = r, b = g) => ({ op: 1, lut: [r, g, b] });
const matrix = (m, amount = 1) => ({ op: 2, amount, v: m });
const hsl = (h, s, l) => ({ op: 3, v: [h, s, l] });
const vignette = (dark, size, soft, round) => ({ op: 5, v: [dark, size, soft, round] });
const EACH = ['Red', 'Orange', 'Yellow', 'Green', 'Cyan', 'Blue', 'Purple', 'Pink'].map((n) => [n, -100, 100, 0]);
const mixer = (mode) => ({ p: EACH, run: (v) => [{ op: 9, v: [mode, ...v.map((x) => x / 100)] }] });
const GRAY = [.3, .59, .11, 0];
const gray = (amount = 1) => matrix([...GRAY, ...GRAY, ...GRAY], amount);
const saturate = (s) => { const k = 1 - s, [r, g, b] = [.3 * k, .59 * k, .11 * k]; return matrix([r + s, g, b, 0, r, g + s, b, 0, r, g, b + s, 0]); };

const gamma = (v) => (x) => Math.pow(x, Math.pow(2, -v));
const contrast = (v) => (x) => v >= 0 ? x + v * 2.4 * x * (1 - x) * (x - .5) * 2 : .5 + (x - .5) * (1 + v * .7);
const both = (f, g) => (x) => g(f(x));
const same = (x) => x;

/* a smooth curve through the points that never swings over them (Fritsch and Carlson) */
export function curveLut(points) {
  const n = points.length, d = [], m = [];
  for (let i = 0; i < n - 1; i++) d.push((points[i + 1][1] - points[i][1]) / (points[i + 1][0] - points[i][0]));
  m.push(d[0]);
  for (let i = 1; i < n - 1; i++) m.push(d[i - 1] * d[i] <= 0 ? 0 : 2 / (1 / d[i - 1] + 1 / d[i]));
  m.push(d[n - 2]);
  return (x) => {
    let i = 0;
    while (i < n - 2 && x > points[i + 1][0]) i++;
    const h = points[i + 1][0] - points[i][0], t = clamp((x - points[i][0]) / h), t2 = t * t, t3 = t2 * t;
    return clamp((2 * t3 - 3 * t2 + 1) * points[i][1] + (t3 - 2 * t2 + t) * h * m[i] + (3 * t2 - 2 * t3) * points[i + 1][1] + (t3 - t2) * h * m[i + 1]);
  };
}
export const curvePoints = (v) => [[0, clamp(v[0] / 200)], [.25, clamp(.25 + v[1] / 400)], [.5, clamp(.5 + v[2] / 300)], [.75, clamp(.75 + v[3] / 400)], [1, clamp(1 + v[4] / 200)]];

const levels = (lo, g, hi, from = 0, to = 1) => (x) => from + (to - from) * Math.pow(clamp((x - lo) / Math.max(hi - lo, .01)), 1 / g);
const hue = (h, s = .75, l = .5) => { const f = (n) => { const k = (n + h * 12) % 12; return l - s * Math.min(l, 1 - l) * Math.max(-1, Math.min(k - 3, 9 - k, 1)); }; return [f(0), f(8), f(4)]; };

/* where the darkest and the lightest part of the pixels begin */
function range(bins, c, cut = .004) {
  const b = bins.subarray(c * 256, c * 256 + 256), sum = b.reduce((x, y) => x + y, 0);
  let lo = 0, hi = 255, s = 0;
  while (lo < 254 && (s += b[lo]) < sum * cut) lo++;
  s = 0;
  while (hi > lo + 1 && (s += b[hi]) < sum * cut) hi--;
  return [lo / 255, hi / 255];
}
const mean = (bins, c) => { let s = 0, n = 0; for (let i = 0; i < 256; i++) { s += i * bins[c * 256 + i]; n += bins[c * 256 + i]; } return s / n / 255; };

const HOW = [['How much', 0, 100, 50]];

export const TOOLS = {
  /* light */
  'Levels': { p: [['Black point', 0, 100, 0], ['Middle', -100, 100, 0], ['White point', 0, 100, 100], ['Darkest', 0, 100, 0], ['Lightest', 0, 100, 100]], run: (v) => [lut(levels(v[0] / 100, Math.pow(2, v[1] / 60), Math.max(v[2], v[0] + 1) / 100, v[3] / 100, v[4] / 100))] },
  'Curves': { p: [['Black', 0, 100, 0], ['Shadows', -100, 100, 0], ['Middle', -100, 100, 0], ['Highlights', -100, 100, 0], ['White', -100, 0, 0]], run: (v) => [lut(curveLut(curvePoints(v)))] },
  'Exposure': { p: [['Exposure', -100, 100, 20], ['Black level', -50, 50, 0]], run: (v) => { const k = Math.pow(2, v[0] / 40), b = v[1] / 500; return [lut((x) => Math.pow(clamp((Math.pow(x, 2.2) - b) * k), 1 / 2.2))]; } },
  'Brightness-Contrast': { p: [['Brightness', -100, 100, 10], ['Contrast', -100, 100, 10]], run: (v) => [lut(both(gamma(v[0] / 100), contrast(v[1] / 100)))] },
  'Shadows-Highlights': { p: [['Shadows', 0, 100, 50], ['Highlights', 0, 100, 30], ['Radius', 1, 100, 40]], run: (v, L) => [['shadows', L * v[2] / 1500, v[0] / 100, -v[1] / 100]] },
  'White Balance': { auto: (b) => [0, 1, 2].flatMap((c) => range(b, c, .006)), run: (v) => [lut(...[0, 1, 2].map((c) => levels(v[c * 2], 1, v[c * 2 + 1])))] },
  'Stretch Contrast': { auto: (b) => { const r = [0, 1, 2].map((c) => range(b, c, .002)); return [Math.min(...r.map((x) => x[0])), Math.max(...r.map((x) => x[1]))]; }, run: (v) => [lut(levels(v[0], 1, v[1]))] },
  'Equalize': { auto: (b) => { const l = b.subarray(768), n = l.reduce((x, y) => x + y, 0), out = [0]; let s = 0; for (let i = 0; i < 256; i++) { s += l[i]; if (i % 16 === 15) out.push(+(s / n).toFixed(4)); } return out; }, run: (v) => [lut((x) => { const i = Math.min(Math.floor(x * 16), 15), t = x * 16 - i; return v[i] + (v[i + 1] - v[i]) * t; })] },
  'Threshold': { p: [['Low', 0, 100, 50], ['High', 0, 100, 100]], run: (v) => [{ op: 7, v: [v[0] / 100, v[1] / 100 + .001] }] },
  'Posterize': { p: [['Colors', 2, 24, 5]], run: (v) => [lut((x) => Math.round(x * (v[0] - 1)) / (v[0] - 1))] },
  /* color */
  'Strength of each color': mixer(0), 'Shift each color': mixer(1), 'Brightness of each color': mixer(2),
  /* x: what look_of() has measured in the other photo */
  'Look of another photo': { p: [['How much', 0, 100, 65]], run: (v, L, x) => (x ? [['take_look', v[0] / 100, ...x]] : []) },
  'Hue-Saturation': { p: [['Hue', -180, 180, 20], ['Saturation', -100, 100, 10], ['Lightness', -100, 100, 0]], run: (v) => [hsl(v[0] / 360, v[1] / 100, v[2] / 100)] },
  'Color Balance': { p: [['Cyan or red', -100, 100, 15], ['Magenta or green', -100, 100, 0], ['Yellow or blue', -100, 100, 0]], run: (v) => [lut(...v.map((c) => gamma(c / 130)))] },
  'Color Temperature': { p: [['Cooler or warmer', -100, 100, 30]], run: (v) => warm(v[0] * 1.6) },
  'Colorize': { p: [['Hue', 0, 360, 25], ['Saturation', 0, 100, 40], ['Lightness', -100, 100, 0]], run: (v) => [{ op: 8, v: [v[0] / 360, v[1] / 100, v[2] / 100] }] },
  'Mono Mixer': { p: [['Red', -100, 200, 33], ['Green', -100, 200, 33], ['Blue', -100, 200, 34]], run: (v) => { const m = [...v.map((x) => x / 100), 0]; return [matrix([...m, ...m, ...m])]; } },
  'Color Enhance': { p: HOW, run: (v) => [hsl(0, v[0] / 60, 0)] },
  'Desaturate': { p: [['How much', 0, 100, 100]], run: (v) => [gray(v[0] / 100)] },
  'Sepia': { p: [['How much', 0, 100, 100]], run: (v) => [matrix([.393, .769, .189, 0, .349, .686, .168, 0, .272, .534, .131, 0], v[0] / 100)] },
  'Gradient Map': { p: [['Dark color', 0, 360, 250], ['Light color', 0, 360, 45], ['How much', 0, 100, 100]], run: (v) => { const a = hue(v[0] / 360, .7, .2), b = hue(v[1] / 360, .9, .82), k = v[2] / 100; return [gray(k), { ...lut(...a.map((x, c) => (t) => x + (b[c] - x) * t)), amount: k }]; } },
  'Invert': { run: () => [lut((x) => 1 - x)] },
  /* details */
  'Sharpen (Unsharp Mask)': { p: [['Radius', 1, 100, 15], ['Amount', 0, 100, 50], ['Threshold', 0, 50, 0]], run: (v, L) => [['unsharp', L * v[0] / 20000, v[1] / 40, v[2]]] },
  'Noise Reduction': { p: HOW, run: (v) => [['denoise', 3, 2 + v[0] / 2.5]] },
  'High Pass': { p: [['Radius', 1, 100, 30], ['Contrast', 0, 100, 30]], run: (v, L) => [['glow', L * v[0] / 4000, v[1] / 100, 2]] },
  /* effects */
  'Dark corners': { p: [['How much', 0, 100, 60]], run: (v) => [vignette(v[0] / 100, .25, .8, 0)] },
  'Spotlight': { p: [['How much', 0, 100, 80], ['Size', 0, 100, 40]], run: (v) => [vignette(v[0] / 100, v[1] / 160, .32, 1)] },
  'Tilt-shift': { p: [['Blur', 0, 100, 50], ['Place', 0, 100, 50], ['Height', 0, 100, 20]], run: (v, L) => [hsl(0, .12, 0), ['tilt', L * v[0] / 9000, v[1] / 100, v[2] / 100]] },
  'Lomo': { p: HOW, run: (v) => { const k = v[0] / 100; return [lut(contrast(k), contrast(k * .8), (x) => clamp(x * (1 - k * .16) + k * .08)), saturate(1 + k * .7), vignette(k * 1.1, .2, .8, .3)]; } },
  'Cross process': { p: HOW, run: (v) => { const k = v[0] / 100; return [lut(contrast(k * 1.3), contrast(k * .7), (x) => clamp(x * (1 - k * .42) + k * .2)), lut(same, gamma(k * .22), same), saturate(1 + k * .25)]; } },
  'Faux HDR': { p: HOW, run: (v, L) => { const k = v[0] / 100; return [['shadows', L / 40, k * .9, -k * .7], ['unsharp', L / 90, k * .9, 0], hsl(0, k * .5, 0)]; } },
  'Matte': { p: HOW, run: (v) => { const k = v[0] / 100; return [lut((x) => k * .22 + x * (1 - k * .3)), saturate(1 - k * .3)]; } },
  'Pencil sketch': { p: HOW, run: (v, L) => [['glow', L / 220, v[0] / 100, 1]] },
  'Old photo': { p: HOW, run: (v, L) => { const k = v[0] / 100; return [matrix([.393, .769, .189, 0, .349, .686, .168, 0, .272, .534, .131, 0], .4 + k * .6), lut((x) => .1 * k + x * (1 - .18 * k)), { op: 6, v: [.09 * k, 0] }, vignette(.7 * k, .3, .8, 0)]; } },
  'Soft glow': { p: HOW, run: (v, L) => [['glow', L / 70, v[0] / 130, 0], lut(contrast(v[0] / 400))] },
  'Cartoon': { p: HOW, run: (v, L) => [['paint', Math.max(1, Math.round(L / 420))], lut((x) => { const n = 9 - v[0] / 25, q = x * n, i = Math.floor(q), t = clamp((q - i - .5) * 4 + .5); return clamp((i + t) / n); }), saturate(1.25), ['lines', Math.max(1, Math.round(L / 1100)), .3 + v[0] / 140, 0, 3]] },
  'Oil painting': { p: HOW, run: (v, L) => [['paint', Math.max(1, Math.round(L * (6 + v[0] / 3) / 4200))], saturate(1.12)] },
  'Big pixels': { p: HOW, run: (v, L) => { const n = Math.max(2, Math.round(L * (4 + v[0]) / 2000)); return [['pixelize', n, n]]; } },
  'Blur': { p: HOW, run: (v, L) => [['gauss', L * v[0] / 5000, 1]] },
  /* blur */
  'Lens Blur': { p: [['Radius', 1, 100, 30], ['Highlights', 0, 100, 40]], run: (v, L) => [['lens_blur', Math.max(1, Math.round(L * v[0] / 5500)), v[1] / 100]] },
  'Linear Motion Blur': { p: [['Length', 1, 100, 30], ['Angle', -90, 90, 0]], run: (v, L) => [['motion', L * v[0] / 1000, v[1] * Math.PI / 180, 0]] },
  'Circular Motion Blur': { p: [['Angle', 1, 100, 20]], run: (v, L) => [['motion', L * v[0] / 700, 0, 1]] },
  'Zoom Motion Blur': { p: [['How much', 1, 100, 30]], run: (v, L) => [['motion', L * v[0] / 500, 0, 2]] },
  'Pixelize': { p: [['Block width', 2, 100, 16], ['Block height', 2, 100, 16]], run: (v, L) => [['pixelize', Math.max(1, Math.round(L * v[0] / 1600)), Math.max(1, Math.round(L * v[1] / 1600))]] },
  /* light and art */
  'Bloom': { p: [['Strength', 0, 100, 50], ['Radius', 1, 100, 40]], run: (v, L) => [['glow', L * v[1] / 2500, v[0] / 100, 0]] },
  'Vignette': { p: [['Strength', 0, 100, 60], ['Softness', 1, 100, 70], ['Size', 0, 100, 30], ['Roundness', 0, 100, 0]], run: (v) => [vignette(v[0] / 100, v[2] / 100, v[1] / 100, v[3] / 100)] },
  'Newsprint': { p: [['Size', 1, 100, 20], ['In color', 0, 1, 1]], run: (v, L) => [['newsprint', Math.max(2, L * (4 + v[0]) / 2400), v[1]]] },
  'Neon': { p: HOW, run: (v, L) => [['lines', Math.max(1, Math.round(L / 1000)), v[0] / 100, 0, 1]] },
  'Edge': { p: HOW, run: (v, L) => [['lines', Math.max(1, Math.round(L / 1200)), v[0] / 100, 0, 0]] },
  'Emboss': { p: [['Depth', 0, 100, 40], ['Angle', -180, 180, 45]], run: (v, L) => [['lines', Math.max(1, Math.round(L / 1200)), v[0] / 100, v[1] * Math.PI / 180, 2], gray()] },
  'RGB Noise': { p: [['How much', 0, 100, 25], ['In color', 0, 1, 1]], run: (v) => [{ op: 6, v: [v[0] / 220, v[1]] }] },
  /* shape */
  'Whirl and Pinch': { p: [['Whirl', -180, 180, 60], ['Pinch', -100, 100, 0], ['Radius', 10, 200, 100]], run: (v) => [['remap', 0, v[0] * Math.PI / 90, v[1] / 100, v[2] / 100]] },
  'Spherize': { p: [['How much', -100, 100, 70]], run: (v) => [['remap', 3, v[0] / 100, 0, 0]] },
  'Lens Distortion': { p: [['How much', -100, 100, 40]], run: (v) => [['remap', 4, v[0] / 250, 1, 0]] },
  'Ripple': { p: [['Amplitude', 0, 100, 25], ['Length', 1, 100, 30], ['Both ways', 0, 1, 1]], run: (v) => [['remap', 1, v[0] / 2500, .01 + v[1] / 300, v[2]]] },
  'Waves': { p: [['Amplitude', 0, 100, 25], ['Length', 1, 100, 30]], run: (v) => [['remap', 2, v[0] / 2500, .01 + v[1] / 300, 0]] },
  'Kaleidoscope': { p: [['Mirrors', 2, 16, 6], ['Angle', -180, 180, 0]], run: (v) => [['remap', 5, Math.PI * 2 / v[0], v[1] * Math.PI / 180, 0]] },
  'Little Planet': { p: [['Size', 20, 200, 90], ['Angle', -180, 180, 0]], run: (v) => [['remap', 6, v[0] / 100, v[1] / 360, 0]] },
  'Polar Coordinates': { p: [['Size', 20, 200, 100]], run: (v) => [['remap', 9, 100 / v[0], 0, 0]] },
  'Glass Tile': { p: [['Tile size', 1, 100, 25], ['Strength', 0, 100, 50]], run: (v) => [['remap', 7, .01 + v[0] / 500, v[1] / 100, 0]] },
  'Perspective': { p: [['Up and down', -100, 100, 0], ['To the sides', -100, 100, 0]], run: (v) => [['remap', 10, v[0] / 260, v[1] / 260, 0]] },
  'Two halves': { p: [['Side', 0, 1, 0]], run: (v) => [['remap', 8, v[0], 0, 0]] }
};

function warm(v) { const k = v / 100; return [lut((x) => clamp(x * (1 + k * .13)), (x) => clamp(x * (1 + k * .015)), (x) => clamp(x * (1 - k * .16)))]; }

/* the sliders of the page "Easy" */
export const EASY = { 'Brightness': 'light', 'Contrast': 'contrast', 'Rescue dark areas': 'dark', 'Stronger or softer colors': 'color', 'Warmer or cooler': 'warm', 'Make it sharper': 'sharp', 'Remove grain': 'grain' };

function easy(a, L) {
  const s = [];
  if (a.grain) s.push(['denoise', 3, 2 + a.grain / 3]);
  if (a.dark) s.push(['shadows', L / 38, a.dark / 100, 0]);
  if (a.light || a.contrast) s.push(lut(both(gamma((a.light || 0) / 100), contrast((a.contrast || 0) / 100))));
  if (a.color) s.push(hsl(0, a.color / 100, 0));
  if (a.warm) s.push(...warm(a.warm));
  if (a.bw) s.push(gray());
  if (a.sharp) s.push(['unsharp', Math.max(.6, L / 2600), a.sharp / 55, 1.5]);
  return s;
}

/* what one click does to a photo that is too dark, too light or too flat */
export function autoAdjust(bins) {
  const [lo, hi] = range(bins, 3, .01), m = mean(bins, 3), r = Math.round;
  let dark = 0, n = 0;
  for (let i = 0; i < 256; i++) { n += bins[768 + i]; if (i < 45) dark += bins[768 + i]; }
  return { auto: 1, light: r(clamp((.46 - m) * 110, -18, 34)), contrast: r(clamp((1 - (hi - lo)) * 70 + 6, 0, 36)), dark: r(clamp((dark / n - .12) * 70, 0, 34)), color: 14 };
}

/* All steps of a document, as nodes that can be kept: [key, steps] */
export function steps(doc, L) {
  const out = [], hid = doc.hid || {}, a = doc.adj || {};
  if (!hid.adj && Object.keys(a).some((k) => k !== 'auto' && a[k])) out.push([JSON.stringify(a), easy(a, L)]);
  for (const t of doc.tools || []) if (!t.h && TOOLS[t.n]) out.push([JSON.stringify([t.n, t.v, t.x]), TOOLS[t.n].run(t.v || [], L, t.x)]);
  if (doc.look && !hid.look) out.push(['look' + doc.look + doc.lookAmt, [{ op: 4, amount: doc.lookAmt / 100, v: [LOOKS.indexOf(doc.look)] }]]);
  return out;
}
/* these move everything in the photo: a finger would paint next to the place it touches,
 * so they are not shown while one works on parts of the photo */
export const BENDS = ['Whirl and Pinch', 'Spherize', 'Lens Distortion', 'Ripple', 'Waves', 'Kaleidoscope', 'Little Planet', 'Polar Coordinates', 'Glass Tile', 'Two halves', 'Perspective'];
export const LUT_SIZE = N;
