/* people.js — The topics Portrait and Fun Faces.
 *
 * exports: PORTRAIT, FACES (their cards), look(), pickJob(), jobSheet(), resetJob(),
 *          dropJob(), paintJob(), tapJob(), jobMode(), pickFun(), funSheet(), strip(), choose(), wearables(), ring(),
 *          forgetFaces()
 * used_by: sheets.js, app.js
 * related: worker.js portrait(), funny(); app/display/gimpeasyportrait.c and
 *          gimpeasyfaces.c — the same names, colors and strengths
 * rules:   doc.port has one line for every job and face: { n, f, v, color, s, area, key }.
 *          f is the number of the face, -1 nobody was found, -2 hair or clothes, which
 *          have an area. doc.fun has { a: amounts, p: places } for the number of a face.
 *          U.who is the chosen face, -1 is everyone. With several people one is chosen at
 *          first: nobody wants lipstick on the men because the bride should have some.
 *          Hair belongs to a person as well, in p.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android faces | created
 */
import { P, put, faces, addBlob, previews, wearBox, hasPart, eyesOpen, whereIs, newId } from './photo.js';
import { V, hitZoom, draw, near, recenter } from './view.js';
import { net } from './phone.js';
import { findFaces, frame, nearest, wearAt, placeOf, FX } from './faces.js';
import { D } from './icons.js';
import * as F from './finder.js';
import { U, range } from './sheets.js';
import { heal, fixSheet, moved, moveTo, dropMoved } from './retouch.js';

const hex = (s) => s.split(' ').map((c) => '#' + c.toUpperCase());
/* v: how strong at first, b: the brush, in distances of the eyes */
const JOB = {
  'Smooth skin': { v: 70, b: .35 }, 'Less shine': { v: 70, b: .35 }, 'Less redness': { v: 70, b: .35 }, 'Less foundation': { v: 70, b: .35 },
  'Pimples and spots': { heal: 24, hint: 'Tap on a spot' }, 'Stray hairs, straps, tags': { heal: 16, hint: 'Paint over what should go' },
  'Brighter eyes': { v: 70, b: .12 }, 'Fewer dark circles': { v: 60, b: .18 }, 'Smudged mascara': { v: 90, b: .15 }, 'Whiter teeth': { v: 70, b: .1 },
  'Lip color': { v: 70, b: .1, colors: hex('b5303c d64550 d9707a c97b6f 9c4a4a 7a2436 e0457b b03a86 8d5a4c e8896a 5b1f3a d98a94') }, 'Blush': { v: 50, b: .35, colors: hex('e8808a f09a80 d9667a e0a08a c85a5a d980a8') },
  'Hair color': { v: 90, b: .3, area: true, hint: 'Tap on the hair', colors: hex('b8552a 8c2f1c 6b4630 9c6a3c d9b070 e8dcc0 1e1a1a 3b2a20 d95f9c 7a4fb5 3a6fc4 9a9a9e') },
  'Color of clothes': { v: 100, b: .4, area: true, hint: 'Tap on the piece of clothing', colors: hex('22242a 7a7d84 e8e6e0 b3262e e07a2e e5c04a 3f7d4a 2f8f94 2b4f9c 6a4a9c d96a94 7a5540') },
  'Fewer wrinkles in clothes': { v: 80, b: .4, area: true, hint: 'Tap on the piece of clothing' }, 'Push into shape': { push: true }, 'Eye direction': { gaze: true }
};
export const PORTRAIT = {
  'Skin': ['Smooth skin', 'Less shine', 'Less redness', 'Less foundation', 'Pimples and spots', 'Stray hairs, straps, tags'], 'Eyes, smile': ['Eye direction', 'Brighter eyes', 'Fewer dark circles', 'Smudged mascara', 'Whiter teeth'],
  'Makeup': ['Lip color', 'Blush'], 'Hair, clothes': ['Hair color', 'Color of clothes', 'Fewer wrinkles in clothes', 'Push into shape'], 'More': ['Back to normal']
};
const MOOD = ['Smile', 'Sad', 'Angry', 'Surprised', 'Smug'], SHAPE = FX.slice(0, 8), EYES = ['Sunglasses', 'Heart eyes', 'Star eyes', 'Round glasses', 'Eye patch', 'Superhero'];
const HAT = ['Cat', 'Dog', 'Bunny', 'Flower crown', 'Crown', 'Angel', 'Devil', 'Santa', 'Party hat', 'Wizard', 'Top hat', 'Cowboy', 'Pirate', 'Graduate', 'Chef', 'Viking', 'Unicorn', 'Reindeer'];
export const FACES = {
  'Dress up': [...HAT.slice(0, 8), 'In love', ...EYES.slice(0, 3), 'Freckles', 'Doll cheeks', 'Clown', 'Mustache', 'Beard', ...HAT.slice(8), ...EYES.slice(3), 'Butterflies', 'Bow tie'],
  'Moods': [...MOOD, 'Crying', 'Liar’s nose', 'Bug eyes', 'Big mouth', 'Tiny face', 'Alien', 'Balloon', 'Swirl', 'Strong jaw', 'Anime'],
  'Shape': SHAPE, 'More': ['Surprise me', 'Back to normal']
};
const FUN = [...FACES['Dress up'], ...FACES.Moods], first = (n) => (MOOD.includes(n) ? 80 : n === 'Anime' ? 70 : 60);
const placed = (n) => { const i = FX.indexOf(n); return (i >= 22 && i <= 33) || i === 35 || i === 38 || (i >= 40 && i <= 54); };

/* the faces, looked for when they are needed first */
export async function look() {
  if (P.faces) return P.faces.length;
  await U.ui.work('Looking for faces…', () => faces((picture, w) => findFaces(net, picture, w)));
  first_(); if (P.faces && !P.faces.length) U.ui.toast('No face was found in this photo', 3600);
  return (P.faces || []).length;
}
function crop(f) {
  const F = frame(f), k = P.before.width / P.w, s = 2.9 * F.size * k, c = document.createElement('canvas'), x = c.getContext('2d'); c.width = c.height = 120;
  x.imageSmoothingQuality = 'high'; x.drawImage(P.before, F.x * k - s / 2, F.y * k - s * .42, s, s, 0, 0, 120, 120); return c.toDataURL('image/jpeg', .85);
}
export const crops = () => { if (!U.crops || U.cropsOf !== P.faces) { U.crops = (P.faces || []).map(crop); U.cropsOf = P.faces; } return U.crops; };
/* the one in front is chosen first */
const first_ = () => { const s = (P.faces || []).map((f) => frame(f).size); U.who = s.length > 1 ? s.indexOf(Math.max(...s)) : -1; };
const has = (i) => (U.topic === 'faces' ? Object.values(fun(i).a).some((v) => v) : U.job === 'Eye direction' ? looks(i) : U.job ? P.doc.port.some((o) => o.n === U.job && (o.f === i || o.p === i)) : looks(i) || P.doc.port.some((o) => o.f === i || o.p === i));
/* who is changed: a row above the cards, always there when there are several people */
export const strip = () => (['portrait', 'faces'].includes(U.topic) && (P.faces || []).length > 1 ? [{ i: -1, n: 'Everyone', on: U.who < 0 }, ...crops().map((img, i) => ({ i, img, n: U.ui.T('Person') + ' ' + (i + 1), on: U.who === i, used: has(i) }))] : []);
export async function choose(i) {
  U.who = i; V.sel = ''; const f = (P.faces || [])[i]; if (f) near(f[2], f[3], frame(f).size * 1.6); else recenter(); U.fx = U.topic === 'faces' ? FUN.find((n) => amount(n)) || '' : '';
  /* with an open job it is clear what this person should get */
  const n = U.topic === 'portrait' && U.job; if (n && !JOB[n].heal && !JOB[n].push) await give(n);
}
const all = () => (P.faces || []).map((_, i) => i), chosen = () => (U.who < 0 || !(P.faces || [])[U.who] ? all() : [U.who]);
export function ring() {
  if (U.job === 'Eye direction' || (U.shape4 && U.job)) return null;
  if (U.who < 0 || (P.faces || []).length < 2 || !P.faces[U.who]) return null;
  const f = P.faces[U.who], F = frame(f); return [(f[20] + f[304]) / 2, (f[21] + f[305]) / 2, 1.3 * F.size, 1.75 * F.size, Math.atan2(F.r[1], F.r[0])];
}
export function touch(x, y) {
  if ((P.faces || []).length < 2) return;
  const i = nearest(P.faces, x, y), f = P.faces[i]; if (Math.hypot(x - f[2], y - f[3]) > 1.7 * frame(f).size) return;
  choose(i).then(U.ui.sheet);
}

/* portrait */
const mine = (n) => P.doc.port.filter((o) => o.n === n && (U.who < 0 || o.f === U.who || (o.f < 0 && (o.p ?? U.who) === U.who)));
const edit = (n, f, quick) => { const m = new Set(mine(n)); put({ port: P.doc.port.map((o) => (m.has(o) ? { ...o, ...f(o) } : o)) }, quick); };
export const jobOn = (n) => (n === 'Eye direction' ? chosen().some(looks) : mine(n).length > 0);
const wanted = {};
const make = (n, f, more) => ({ n, f, v: JOB[n].v, ...(JOB[n].colors ? { color: wanted[n] || JOB[n].colors[0] } : {}), s: [], key: newId('k'), ...more });

export async function pickJob(n) {
  const j = JOB[n];
  if (n === 'Back to normal') return put({ fun: gazeOff(chosen()), port: P.doc.port.filter((o) => U.who >= 0 && o.f !== U.who && o.p !== U.who) });
  U.job = n; U.paint = ''; U.shape4 = false;
  if (j.heal || j.push) return;
  await look(); if (j.gaze && !(P.faces || []).length) { U.job = ''; return; }
  await give(n);
}
/* to everyone who is chosen and does not have it yet, as strong as the others have it */
async function give(n) {
  const j = JOB[n], old = P.doc.port.filter((o) => o.n === n), like = old.length ? { v: old[old.length - 1].v, ...(j.colors ? { color: old[old.length - 1].color } : {}) } : {};
  let list = chosen().filter((i) => !old.some((o) => o.f === i || o.p === i));
  if (j.gaze) return aimAt(chosen().filter((i) => !looks(i)));
  if (j.area) { if (n === 'Hair color' && list.length) { U.paint = 'tap'; F.ready().catch(() => {}); await hair(list, like); } else if (!mine(n).length) { U.paint = 'tap'; F.ready().catch(() => {}); } return; }
  if (!(P.faces || []).length) { if (!old.length) U.paint = '+'; return; }
  if (!list.length) return;
  if (n === 'Whiter teeth') { const ok = await Promise.all(list.map((f) => hasPart(f, n))); list = list.filter((_, i) => ok[i]); if (!list.length) { U.paint = '+'; return U.ui.toast('The teeth can not be seen. Paint over them.'); } }
  put({ port: [...P.doc.port, ...list.map((f) => make(n, f, like))] });
}
/* the hair is above the forehead, and not the face */
const hair = (list, like) => U.ui.work('Looking for the hair…', async () => {
  const got = [];
  for (const i of list.slice(0, 8)) {
    const f = P.faces[i], k = frame(f), at = (i0, u, v, kind) => [Math.min(Math.max(f[2 * i0] + u * k.r[0] + v * k.d[0], 1), P.w - 2), Math.min(Math.max(f[2 * i0 + 1] + u * k.r[1] + v * k.d[1], 1), P.h - 2), kind];
    const m = await F.pointsAt([at(10, 0, -.36, 1), at(103, -.12, -.24, 1), at(332, .12, -.24, 1), at(1, 0, 0, 0), at(152, 0, -.1, 0), at(152, 0, .8, 0)]);
    /* a mask with the nose in it is the whole head */
    if (m && m.data[Math.floor(f[3] * m.w / P.w) * m.w + Math.floor(f[2] * m.w / P.w)] < 128) got.push(make('Hair color', -2, { ...like, p: i, area: addBlob(m) }));
  }
  if (got.length) { put({ port: [...P.doc.port, ...got] }); U.paint = ''; } else U.ui.toast('Tap on the hair');
});
export async function tapJob(x, y) {
  const n = U.job, hairy = n === 'Hair color' && (P.faces || []).length, p = !hairy ? undefined : U.who < 0 ? nearest(P.faces, x, y) : U.who, o = mine(n).find((q) => !hairy || q.p === p), old = o && P.blobs.get(o.area), k = old ? old.w / P.w : 0, inside = old && old.data[Math.floor(y * k) * old.w + Math.floor(x * k)] > 127;
  const m = await U.ui.work('Looking at the photo…', () => F.tapAt(x, y)); if (!m) return U.ui.toast('Nothing was found there');
  const area = addBlob(F.combine(old || null, m, !inside) || F.empty());
  if (o) put({ port: P.doc.port.map((q) => (q === o ? { ...q, area, key: newId('k') } : q)) }); else put({ port: [...P.doc.port, make(n, -2, { area, p })] });
  U.ui.sheet();
}
export function paintJob(stroke) {
  const n = U.job, j = JOB[n], a = U.paint === '-' ? 0 : 1, s = { ...stroke, a };
  if (j.heal) return heal({ strokes: [stroke] });
  let m = mine(n);
  if (!m.length) { if (!a) return; const f = j.area ? -2 : (P.faces || []).length ? nearest(P.faces, s.p[0], s.p[1]) : -1; return put({ port: [...P.doc.port, make(n, f, { s: [s] })] }); }
  /* with several people it belongs to the nearest one */
  if (m.length > 1) { const f = nearest(P.faces, s.p[0], s.p[1]); m = m.filter((o) => o.f === f || o.p === f); }
  put({ port: P.doc.port.map((o) => (m.includes(o) ? { ...o, s: [...o.s, s], key: newId('k') } : o)) });
}
export function jobMode() {
  const j = JOB[U.job]; if (j.gaze || (U.shape4 && mine(U.job).length)) return 'aim'; V.over = U.paint === '-' ? 'rgba(255,120,110,.5)' : undefined; V.hold = 0;
  if (j.push) { V.brush = U.wide || 110; return 'push'; }
  if (j.heal) { V.brush = U.wide || j.heal; return 'paint'; }
  if (U.paint === 'tap') return 'tap';
  if (!U.paint) return 'move';
  const f = P.faces && P.faces[Math.max(U.who, 0)]; V.brush = U.wide || Math.min(Math.max((f ? frame(f).size : Math.min(P.w, P.h) / 5) * j.b * hitZoom(), 18), 120);
  return 'paint';
}
export const resetJob = () => (U.job === 'Eye direction' ? aim(chosen(), () => [0, 0]) : edit(U.job, (o) => { const n = make(o.n, o.f, { area: o.area, p: o.p }); if (JOB[o.n].colors) n.color = JOB[o.n].colors[0]; return n; }));
export const dropJob = () => { if (U.job === 'Eye direction') { put({ fun: gazeOff(chosen()) }); U.job = ''; return; } const m = new Set(mine(U.job)); put({ port: P.doc.port.filter((o) => !m.has(o)) }); U.job = ''; };
export function jobSheet() {
  const n = U.job, j = JOB[n], m = mine(n), o = m[0], cards = [], brush = () => range('Brush size', Math.round(V.brush), (v) => { U.wide = V.brush = v; }, 8, 180);
  jobMode();
  if (j.gaze) return gazeSheet();
  if (U.shape4 && o) return areaSheet(o); U.shape4 = false;
  if (j.push) return fixSheet([], 'Push into shape');
  if (j.heal) return { cards: [{ n: 'Brush size', d: D.spot, on: true, val: '' + Math.round(V.brush), pick: () => {} }], slider: brush(), hint: j.hint };
  const mode = (k) => ({ on: U.paint === k, pick: () => { U.paint = U.paint === k ? '' : k; U.wide = 0; if (k === 'tap') F.ready().catch(() => {}); } });
  if (j.area) cards.push({ n: 'Tap on it', d: D.tap, ...mode('tap') });
  if (j.colors) { const c = o ? o.color : wanted[n] || j.colors[0], set = (x) => { wanted[n] = x; if (mine(n).length) edit(n, () => ({ color: x })); }; cards.push(...j.colors.map((x) => ({ sw: x, on: c === x, pick: () => set(x) })), { n: 'Any color', d: D.pick, pick: () => U.ui.anyColor(c, set) }); }
  const ways = [...(o ? [{ n: 'Change the area', d: D.size, on: false, pick: () => { U.paint = ''; U.shape4 = true; U.side = 2; } }] : []), { n: 'Paint more', d: D.brush, ...mode('+') }, { n: 'Rub away', d: D.eraser, ...mode('-') }];
  if (U.who >= 0 && o && o.f >= 0 && P.doc.port.some((x) => x.n === n && x.f !== U.who && x.f >= 0)) ways.push({ n: 'Only this person', d: D.person, pick: () => put({ port: P.doc.port.filter((x) => x.n !== n || x.f === U.who) }) });
  /* a color comes first, but not before there is something to color */
  const hint = U.paint === 'tap' ? j.hint : U.paint === '+' ? 'Paint over the place' : U.paint === '-' ? 'Rub over what does not belong' : '';
  return { cards: o ? [...cards, ...ways] : [...ways, ...cards], slider: U.paint === '+' || U.paint === '-' ? brush() : o ? range('How much', o.v, (v) => edit(n, () => ({ v }), true)) : null, hint };
}

/* where the eyes look: a face effect like the funny ones, one for each eye. The place is
 * the sine of the angle to the camera, 0, 0 looks into it, see gimpfacegaze.h */
const GAZE = ['Gaze left', 'Gaze right'], SIDE = .62, UP = .34;
const only = (o, names) => Object.fromEntries(Object.entries(o).filter(([k]) => names.includes(k)));
const looks = (i) => GAZE.some((n) => fun(i).a[n]);
const gazeOff = (list) => { const out = { ...P.doc.fun }; for (const i of list) if (out[i]) out[i] = { a: without(out[i].a, GAZE), p: without(out[i].p, GAZE) }; return out; };
/* the eyes that are moved. In a mirrored photo the left one is the right one */
const eyes = () => (U.eye === undefined || U.eye < 0 ? GAZE : [GAZE[P.doc.geo.flip < 0 ? 1 - U.eye : U.eye]]);
const gazeAt = () => { for (const i of chosen()) for (const n of eyes()) if (fun(i).a[n]) return fun(i).p[n] || [0, 0, 0, 0]; return [0, 0, 0, 0]; };
const aim = (list, f, quick) => setFun(list, (o) => { const a = { ...o.a }, p = { ...o.p }; for (const n of eyes()) { const [x, y] = f(p[n] || [0, 0]); a[n] = 100; const far = Math.max(1, Math.hypot(x / SIDE, y / UP)); p[n] = [x / far, y / far, 0, 0]; } return { a, p }; }, quick);
async function aimAt(list) {
  U.eye = -1; U.axis = 0;
  if (!list.length) return;
  const open = await Promise.all(list.map(eyesOpen)), can = list.filter((_, k) => open[k]);
  if (!can.length) { U.job = ''; return U.ui.toast('The eyes are closed, or too small'); }
  aim(can, () => [0, 0]);
  if (can.length === 1) { const f = P.faces[can[0]], F = frame(f); near(F.x, F.y, F.size * .8); }
}
/* the area of an effect: [to the right, down, size, soft edge], all from -1 to 1 */
const AREA = ['Left or right', 'Up or down', 'Smaller or larger', 'Sharp or soft edge'];
const setArea = (f) => { edit(U.job, (o) => ({ ar: f(o.ar || [0, 0, 0, 0]).map((v) => Math.min(Math.max(v, -1), 1)) }), true); areaLine(); };
let lineOf = '';
/* a line around the effect. Without it one would not see what a soft one is doing */
export async function areaLine() {
  const list = U.topic === 'portrait' && U.shape4 && U.job ? mine(U.job) : [], key = JSON.stringify(list.map((o) => [o.key, o.f, o.ar]));
  if (!list.length) { if (lineOf) { lineOf = ''; U.ui.mask(P.doc.mask); } return false; }
  if (key !== lineOf) { lineOf = key; const m = await whereIs(list); if (lineOf === key) U.ui.mask(m); }
  return true;
}
function areaSheet(o) {
  const ar = o.ar || [0, 0, 0, 0], i = U.side ?? 2, flip = i ? 1 : P.doc.geo.flip;
  return { cards: [{ n: 'Done', d: D.keep, pick: () => { U.shape4 = false; } }, ...[2, 3, 0, 1].map((k) => ({ n: AREA[k], d: [D.sides, D.updown, D.size, D.blur][k] || D.looks, on: i === k, val: ar[k] ? (ar[k] > 0 ? '+' : '') + Math.round(ar[k] * 100) : '', pick: () => { U.side = k; } })), { n: 'As it was found', d: D.none, on: !ar.some((v) => v), pick: () => edit(U.job, () => ({ ar: undefined })) }],
    slider: range(AREA[i], Math.round(ar[i] * 100) * flip, (v) => setArea((a) => a.map((w, k) => (k === i ? v / 100 * flip : w))), -100), hint: 'Drag on the photo to move the effect' };
}
V.on.aim = (dx, dy) => {
  if (U.job !== 'Eye direction') { const o = mine(U.job)[0], g = o && P.faces && P.faces[o.f >= 0 ? o.f : o.p], u = (g ? frame(g).size : Math.min(P.w, P.h) / 5) * .5; if (o) setArea((a) => [a[0] + dx / u, a[1] + dy / u, a[2], a[3]]); return; }
  const i = chosen().find(looks); if (i === undefined) return; const F = frame(P.faces[i]), s = F.size * F.size * .8; aim(chosen().filter(looks), ([x, y]) => [x + (dx * F.r[0] + dy * F.r[1]) / s, y + (dx * F.d[0] + dy * F.d[1]) / s], true); };
function gazeSheet() {
  const p = gazeAt(), flip = P.doc.geo.flip, one = (n, k) => ({ n, d: D.look, on: (U.eye ?? -1) === k, pick: () => { U.eye = k; } }), axis = U.axis || 0, most = axis ? UP : SIDE;
  return { cards: [{ n: 'To the camera', d: D.aim, on: !p[0] && !p[1], pick: () => aim(chosen().filter(looks), () => [0, 0]) }, { n: 'Left or right', d: D.sides, on: !axis, pick: () => { U.axis = 0; } }, { n: 'Up or down', d: D.updown, on: !!axis, pick: () => { U.axis = 1; } }, one('Both eyes', -1), one('Left eye', 0), one('Right eye', 1)],
    slider: range(axis ? 'Up or down' : 'Left or right', Math.round(p[axis] / most * 100 * (axis ? 1 : flip)), (v) => aim(chosen().filter(looks), ([x, y]) => (axis ? [x, v / 100 * most] : [v / 100 * most * flip, y]), true), -100), hint: 'Drag on the photo, the eyes follow your finger' };
}

/* fun faces */
const fun = (i) => P.doc.fun[i] || { a: {}, p: {} }, amount = (n) => { for (const i of chosen()) if (fun(i).a[n]) return fun(i).a[n]; return 0; };
const setFun = (list, f, quick) => { const out = { ...P.doc.fun }; for (const i of list) out[i] = f(fun(i), i); put({ fun: out }, quick); };
const without = (a, names) => Object.fromEntries(Object.entries(a).filter(([k, v]) => !names.includes(k) && v));
const rivals = (n) => [MOOD, HAT, EYES].find((l) => l.includes(n)) || [];
export const funOn = (n) => (SHAPE.includes(n) ? (U.shape || SHAPE[0]) === n : !!amount(n));
export async function pickFun(n) {
  if (!await look()) return;
  if (n === 'Back to normal') { V.sel = ''; return setFun(chosen(), (o) => ({ a: only(o.a, GAZE), p: only(o.p, GAZE) })); }
  if (SHAPE.includes(n)) { U.shape = n; return; }
  if (n === 'Surprise me') {
    const any = (l) => { const free = l.filter((x) => !amount(x)); return free[Math.floor(Math.random() * free.length)]; };
    return setFun(chosen(), (o) => { const w = U.fx = any(FACES['Dress up']), a = { ...without(o.a, FUN), [w]: first(w) }; if (Math.random() < .75) { const m = any(FACES.Moods); a[m] = first(m); } return { a, p: o.p }; });
  }
  const on = amount(n), list = chosen(); if (!on && placed(n)) await Promise.all(list.map((i) => measure(i, n, first(n))));
  setFun(list, (o) => ({ a: { ...without(o.a, [n, ...rivals(n)]), ...(on ? {} : { [n]: first(n) }) }, p: o.p }));
  U.fx = on ? '' : n; V.sel = !on && list.length === 1 && placed(n) ? `fx:${list[0]}:${n}` : '';
}
export function funSheet(cards, g) {
  thumbs();
  if (g === 'Shape') { const n = U.shape || SHAPE[0]; return { cards: cards.map((c) => ({ ...c, val: amount(c.n) ? (amount(c.n) > 0 ? '+' : '') + amount(c.n) : '' })), slider: P.faces && P.faces.length ? range(n, amount(n), (v) => setFun(chosen(), (o) => ({ ...o, a: { ...o.a, [n]: v } }), true), -100) : null, hint: '' }; }
  const n = V.sel.startsWith('fx:') ? V.sel.split(':')[2] : U.fx, now = n && amount(n);
  return { cards: cards.map((c) => (FUN.includes(c.n) && U.fxThumbs[c.n] ? { ...c, img: U.fxThumbs[c.n], d: undefined } : c)), slider: now ? range(U.ui.T('How much') + ': ' + U.ui.T(n), now, (v) => setFun(chosen(), (o) => (o.a[n] ? { ...o, a: { ...o.a, [n]: Math.max(v, 1) } } : o), true), 1) : null, hint: P.faces && P.faces.length > 1 && !Object.keys(P.doc.fun).length ? 'Tap on the person you want to change' : V.sel ? 'Drag it, or turn it with the corner' : '' };
}
/* every card shows the face itself */
let making = '';
async function thumbs() {
  const f = P.faces || []; if (!f.length) return;
  let i = U.who; if (i < 0) { const s = f.map((x) => frame(x).size); i = s.indexOf(Math.max(...s)); }
  const key = P.id + ':' + i; if (making === key) return; making = key;
  Object.values(U.fxThumbs).forEach((u) => URL.revokeObjectURL(u)); U.fxThumbs = {};
  for (let k = 0; k < FUN.length; k += 6) {
    const names = FUN.slice(k, k + 6), list = await previews(i, names.map((n) => [n, first(n)]), 136); if (making !== key) return;
    for (const [q, d] of list.entries()) { const c = new OffscreenCanvas(136, 136); c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(d), 136, 136), 0, 0); U.fxThumbs[names[q]] = URL.createObjectURL(await c.convertToBlob({ type: 'image/jpeg', quality: .85 })); }
    U.ui.sheet();
  }
}
/* what the faces wear, as things that can be moved */
const boxes = new Map(), last = new Map();
export const forgetFaces = () => { making = ''; boxes.clear(); last.clear(); first_(); U.job = U.fx = U.paint = ''; };
async function measure(i, n, v) {
  const key = [i, n, v].join(); if (boxes.has(key)) return; boxes.set(key, null);
  const b = await wearBox(+i, n, v); if (b) { boxes.set(key, b); last.set(i + n, b); }
}
export function wearables() {
  const out = [];
  for (const [i, o] of Object.entries(P.doc.fun)) for (const [n, v] of Object.entries(o.a)) {
    if (!v || !placed(n) || !(P.faces || [])[i]) continue;
    const key = [i, n, v].join(), b = boxes.get(key) || last.get(i + n);
    if (b) out.push({ id: `fx:${i}:${n}`, k: 'fx', fx: true, box: b, ...wearAt(P.faces[i], b, o.p[n]) });
    if (!boxes.has(key)) measure(i, n, v).then(() => { if (V.fx) { V.fx = wearables(); draw(); } });
  }
  return out;
}
V.on.wear = (id, it, quick) => { if (id.startsWith('fx:mv:')) { moveTo(id, it, quick); V.fx = moved(); return; } const [, i, n] = id.split(':'), p = placeOf(P.faces[i], it.box, it); setFun([i], (o) => ({ ...o, p: { ...o.p, [n]: p } }), quick); V.fx = wearables(); };
export const takeOff = (id) => { if (id.startsWith('fx:mv:')) return dropMoved(id); const [, i, n] = id.split(':'); setFun([i], (o) => ({ a: without(o.a, [n]), p: o.p })); if (V.sel === id) V.sel = ''; U.fx = ''; };
