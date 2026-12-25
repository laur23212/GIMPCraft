/* faces.js — Finds the faces in a photo, and where things to wear are on them.
 *
 * exports: findFaces(), frame(), areaOf(), wearAt(), placeOf(), nearest(), FX, JOBS
 * used_by: sheets.js, view.js (through sheets.js), worker.js (FX, JOBS, frame, areaOf)
 * related: app/core/gimpfacefinder.cc — the same steps with the same numbers
 * rules:   A face is 940 numbers: 468 points and two irises, like GimpFace. In pixels
 *          of the photo, sorted from left to right.
 *          The order of FX and JOBS is the one of GimpFaceEffect and GimpPortraitJob.
 *          Photos must be made smaller by averaging, or faces in poor ones are missed.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android faces | created
 */
const S = 640, M = 192, clamp = (x, a, b) => Math.min(Math.max(x, a), b);

export const FX = ['Nose length', 'Nose size', 'Eyes', 'Mouth', 'Lips', 'Face width', 'Chin', 'Forehead', 'Smile', 'Sad', 'Angry', 'Surprised', 'Smug', 'Liar’s nose', 'Tiny face', 'Big mouth', 'Bug eyes', 'Alien', 'Balloon', 'Swirl', 'Strong jaw', 'Anime', 'Cat', 'Dog', 'Bunny', 'Flower crown', 'Crown', 'Angel', 'Devil', 'Santa', 'Sunglasses', 'Heart eyes', 'Star eyes', 'In love', 'Crying', 'Clown', 'Freckles', 'Doll cheeks', 'Mustache', 'Beard', 'Party hat', 'Wizard', 'Top hat', 'Cowboy', 'Pirate', 'Graduate', 'Chef', 'Viking', 'Unicorn', 'Reindeer', 'Round glasses', 'Eye patch', 'Superhero', 'Butterflies', 'Bow tie', 'Gaze left', 'Gaze right'];
export const JOBS = ['Smooth skin', 'Less redness', 'Less shine', 'Fewer dark circles', 'Brighter eyes', 'Whiter teeth', 'Lip color', 'Blush', 'Hair color', 'Fewer wrinkles in clothes', 'Smudged mascara', 'Less foundation'];

/* a part of the photo in another size, by averaging: R, G, B from 0 to 1 */
function part({ data, width }, x, y, w, h, W, H) {
  const out = new Float32Array(W * H * 3), sx = w / W, sy = h / H;
  for (let j = 0, o = 0; j < H; j++) for (let i = 0; i < W; i++, o += 3) {
    const l = i * sx, r = l + sx, t = j * sy, b = t + sy; let n = 0;
    for (let v = Math.floor(t); v < b && v < h; v++) for (let u = Math.floor(l); u < r && u < w; u++) {
      const k = (Math.min(r, u + 1) - Math.max(l, u)) * (Math.min(b, v + 1) - Math.max(t, v)), p = 4 * ((y + v) * width + x + u), a = data[p + 3] / 255;
      if (k <= 0) continue;
      /* what was cut out is gray */
      for (let c = 0; c < 3; c++) out[o + c] += k * (data[p + c] / 255 * a + .5 * (1 - a));
      n += k;
    }
    for (let c = 0; c < 3; c++) out[o + c] /= n || 1;
  }
  return { w: W, h: H, p: out };
}
/* softens the squares of pixelated photos */
function soften({ w, h, p }, sigma) {
  const r = Math.ceil(sigma * 2.5), k = Array.from({ length: 2 * r + 1 }, (_, i) => Math.exp(-.5 * (i - r) ** 2 / sigma / sigma)), sum = k.reduce((a, b) => a + b);
  for (const [n, m, step, next] of [[w, h, 3, 3 * w], [h, w, 3 * w, 3]]) {
    const from = p.slice();
    for (let j = 0; j < m; j++) for (let i = 0; i < n; i++) for (let c = 0; c < 3; c++) { let v = 0; for (let q = -r; q <= r; q++) v += k[q + r] * from[j * next + clamp(i + q, 0, n - 1) * step + c]; p[j * next + i * step + c] = v / sum; }
  }
}
async function detect(net, { w, h, p }, scale, boxes) {
  const input = new Uint8Array(3 * S * S);
  /* blue is first */
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) for (let c = 0; c < 3; c++) input[((2 - c) * S + y) * S + x] = Math.round(255 * p[3 * (y * w + x) + c]);
  const out = await net('face-detector', input);
  for (const s of [8, 16, 32]) {
    const n = S / s, [cls, obj, bbox, kps] = ['cls_', 'obj_', 'bbox_', 'kps_'].map((k) => out[k + s]), u = s * scale;
    for (let i = 0; i < n * n; i++) {
      const score = Math.sqrt(clamp(cls[i], 0, 1) * clamp(obj[i], 0, 1)), X = i % n, Y = Math.floor(i / n); if (!(score > .6)) continue;
      const bw = Math.exp(bbox[4 * i + 2]) * u, bh = Math.exp(bbox[4 * i + 3]) * u;
      boxes.push({ score, w: bw, h: bh, x: (X + bbox[4 * i]) * u - bw / 2, y: (Y + bbox[4 * i + 1]) * u - bh / 2, eyes: [0, 1].map((e) => [(kps[10 * i + 2 * e] + X) * u, (kps[10 * i + 2 * e + 1] + Y) * u]) });
    }
  }
}
/* which points of the mesh the first ones of output_left_eye and output_right_eye are */
const EYES = [[33, 7, 163, 144, 145, 153, 154, 155, 133, 246, 161, 160, 159, 158, 157, 173, 130, 25, 110, 24, 23, 22, 26, 112, 243, 247, 30, 29, 27, 28, 56, 190], [263, 249, 390, 373, 374, 380, 381, 382, 362, 466, 388, 387, 386, 385, 384, 398, 359, 255, 339, 254, 253, 252, 256, 341, 463, 467, 260, 259, 257, 258, 286, 414]];
const overlap = (a, b) => { const w = Math.min(a.x + a.w, b.x + b.w) - Math.max(a.x, b.x), h = Math.min(a.y + a.h, b.y + b.h) - Math.max(a.y, b.y); return w > 0 && h > 0 ? w * h / (a.w * a.h + b.w * b.h - w * h) : 0; };

/* the box around the points, for a second look: the first one comes from another network,
 * and what this one tells is exact only when the face is where it expects it */
const around = (f) => {
  const a = Math.atan2(f[2 * 263 + 1] - f[67], f[2 * 263] - f[66]), dx = Math.cos(a), dy = Math.sin(a); let l = 1e9, r = -1e9, t = 1e9, b = -1e9;
  for (let i = 0; i < 468; i++) { const u = f[2 * i] * dx + f[2 * i + 1] * dy, v = f[2 * i + 1] * dx - f[2 * i] * dy; l = Math.min(l, u); r = Math.max(r, u); t = Math.min(t, v); b = Math.max(b, v); }
  const u = (l + r) / 2, v = (t + b) / 2, x = u * dx - v * dy, y = u * dy + v * dx, w = r - l, h = b - t;
  return { x: x - w / 2, y: y - h / 2, w, h, eyes: [[f[66], f[67]], [f[526], f[527]]] };
};

async function points(net, img, b) {
  const size = Math.max(b.w, b.h) * 1.5, a = Math.atan2(b.eyes[1][1] - b.eyes[0][1], b.eyes[1][0] - b.eyes[0][0]), dx = Math.cos(a), dy = Math.sin(a), cx = b.x + b.w / 2, cy = b.y + b.h / 2, reach = Math.ceil(size / 2 * (Math.abs(dx) + Math.abs(dy))) + 1;
  const x0 = Math.max(0, Math.floor(cx) - reach), y0 = Math.max(0, Math.floor(cy) - reach), pw = Math.min(img.width, Math.floor(cx) + reach + 1) - x0, ph = Math.min(img.height, Math.floor(cy) + reach + 1) - y0;
  if (pw < 4 || ph < 4) return null;
  const k = Math.min(1, M / size), q = part(img, x0, y0, pw, ph, Math.max(4, Math.round(pw * k)), Math.max(4, Math.round(ph * k))), input = new Uint8Array(3 * M * M);
  for (let y = 0; y < M; y++) for (let x = 0; x < M; x++) {
    const u = ((x + .5) / M - .5) * size, v = ((y + .5) / M - .5) * size, X = clamp((cx + u * dx - v * dy - x0) * q.w / pw - .5, 0, q.w - 1), Y = clamp((cy + u * dy + v * dx - y0) * q.h / ph - .5, 0, q.h - 1);
    const ix = Math.floor(X), iy = Math.floor(Y), jx = Math.min(ix + 1, q.w - 1), jy = Math.min(iy + 1, q.h - 1), fx = X - ix, fy = Y - iy, at = (i, j, c) => q.p[3 * (j * q.w + i) + c];
    for (let c = 0; c < 3; c++) input[(c * M + y) * M + x] = Math.round(255 * ((at(ix, iy, c) * (1 - fx) + at(jx, iy, c) * fx) * (1 - fy) + (at(ix, jy, c) * (1 - fx) + at(jx, jy, c) * fx) * fy));
  }
  const out = await net('face-mesh', input);
  if (!(out.conv_faceflag[0] > 0)) return null;
  const f = new Float32Array(940), put = (i, x, y) => { const u = ((x + .5) / M - .5) * size, v = ((y + .5) / M - .5) * size; f[2 * i] = cx + u * dx - v * dy; f[2 * i + 1] = cy + u * dy + v * dx; };
  for (let i = 0; i < 468; i++) put(i, out.output_mesh_identity[3 * i], out.output_mesh_identity[3 * i + 1]);
  /* the network looks at the eyes again, more exactly */
  for (const n of ['output_left_eye', 'output_right_eye']) { const e = out[n], list = EYES[Math.hypot(e[0] - out.output_mesh_identity[99], e[1] - out.output_mesh_identity[100]) < Math.hypot(e[0] - out.output_mesh_identity[789], e[1] - out.output_mesh_identity[790]) ? 0 : 1]; list.forEach((i, k) => put(i, e[2 * k], e[2 * k + 1])); }
  /* "left" can be the one of the person */
  const eye = ['output_left_iris', 'output_right_iris'].map((n) => [0, 1].map((c) => [0, 1, 2, 3, 4].reduce((s, i) => s + out[n][2 * i + c], 0) / 5)).sort((p, r) => p[0] - r[0]);
  put(468, ...eye[0]); put(469, ...eye[1]);
  return f.every(Number.isFinite) && Math.hypot(f[938] - f[936], f[939] - f[937]) > 4 ? f : null;
}

/* picture: an ImageBitmap of the photo, width: how wide the photo really is */
export async function findFaces(net, picture, width) {
  const c = new OffscreenCanvas(picture.width, picture.height), x = c.getContext('2d', { willReadFrequently: true }); x.drawImage(picture, 0, 0);
  const img = x.getImageData(0, 0, c.width, c.height), boxes = [], kept = [], found = [], long = Math.max(c.width, c.height);
  if (Math.min(c.width, c.height) < 16) return [];
  /* all of it, the same without the squares of bad photos, and very near faces */
  for (const [size, blur] of [[S, 0], [S, 2.5], [S / 2, 0]]) {
    const scale = long / size, p = part(img, 0, 0, c.width, c.height, clamp(Math.round(c.width / scale), 1, size), clamp(Math.round(c.height / scale), 1, size));
    if (blur) soften(p, blur);
    await detect(net, p, scale, boxes);
  }
  for (const b of boxes.sort((a, d) => d.score - a.score)) if (Math.min(b.w, b.h) >= 24 && kept.every((o) => overlap(b, o) < .3)) kept.push(b);
  for (const b of kept.sort((a, d) => d.w * d.h - a.w * a.h)) { const f = await points(net, img, b), g = f && await points(net, img, around(f)); if (f) found.push(g || f); if (found.length === 24) break; }
  const k = width / c.width;
  return found.map((f) => f.map((v) => v * k)).sort((a, b) => a[2] - b[2]);
}

/* from the middle between the eyes, how far to go for one eye distance to the right and
 * one down, like gimp_face_get_frame() */
export function frame(f) {
  const dx = f[938] - f[936], dy = f[939] - f[937], eyes = Math.max(Math.hypot(dx, dy), 1e-3), size = Math.max(eyes, .32 * Math.hypot(f[304] - f[20], f[305] - f[21])), r = [dx / eyes * size, dy / eyes * size];
  return { x: (f[936] + f[938]) / 2, y: (f[937] + f[939]) / 2, size, r, d: [-r[1], r[0]] };
}
/* what portraits change of a face, with room for soft edges */
export function areaOf(f, w, h) {
  const m = .35 * frame(f).size; let x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
  for (let i = 0; i < 468; i++) { x0 = Math.min(x0, f[2 * i]); x1 = Math.max(x1, f[2 * i]); y0 = Math.min(y0, f[2 * i + 1]); y1 = Math.max(y1, f[2 * i + 1]); }
  x0 = Math.max(0, Math.floor(x0 - m)); y0 = Math.max(0, Math.floor(y0 - m));
  return [x0, y0, Math.min(w, Math.ceil(x1 + m)) - x0, Math.min(h, Math.ceil(y1 + m)) - y0];
}
/* every place belongs to the nearest face, compared with how large they are */
export function nearest(faces, x, y) {
  let best = 1e9, n = -1;
  faces.forEach((f, i) => { const d = Math.hypot(x - f[2], y - f[3]) / frame(f).size; if (d < best) { best = d; n = i; } });
  return n;
}

/* Something to wear, as a thing on the photo with a middle, a width and a turn.
 * box: [anchor x, y, left, top, width, height] in the frame of the face. place: [x, y, turn, size] */
export function wearAt(f, box, place = [0, 0, 0, 0]) {
  const F = frame(f), s = 2 ** place[3], c = Math.cos(place[2]), n = Math.sin(place[2]), bx = box[2] + box[4] / 2 - box[0], by = box[3] + box[5] / 2 - box[1];
  const u = box[0] + place[0] + s * (c * bx - n * by), v = box[1] + place[1] + s * (n * bx + c * by);
  return { x: F.x + u * F.r[0] + v * F.d[0], y: F.y + u * F.r[1] + v * F.d[1], size: box[4] * F.size * s, high: box[5] * F.size * s, r: (Math.atan2(F.r[1], F.r[0]) + place[2]) * 180 / Math.PI };
}
export function placeOf(f, box, { x, y, size, r }) {
  const F = frame(f), z = clamp(Math.log2(size / (box[4] * F.size)), -2, 2), s = 2 ** z, t = Math.atan2(Math.sin(r * Math.PI / 180 - Math.atan2(F.r[1], F.r[0])), Math.cos(r * Math.PI / 180 - Math.atan2(F.r[1], F.r[0]))), c = Math.cos(t), n = Math.sin(t), q = F.size * F.size;
  const u = ((x - F.x) * F.r[0] + (y - F.y) * F.r[1]) / q, v = ((x - F.x) * F.d[0] + (y - F.y) * F.d[1]) / q, bx = box[2] + box[4] / 2 - box[0], by = box[3] + box[5] / 2 - box[1];
  return [clamp(u - box[0] - s * (c * bx - n * by), -5, 5), clamp(v - box[1] - s * (n * bx + c * by), -5, 5), t, z];
}
