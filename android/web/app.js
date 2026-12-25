/* app.js — The interface: start page, editor, search, layers, settings.
 *
 * exports: window.phoneBack(), window.phoneOpen(url), window.phoneAway()
 * used_by: index.html, MainActivity.java
 * rules:   Words go through T(), the Romanian ones are in ro.js.
 *          Nothing here changes the photo, that is in sheets.js.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */
import { P, DB, keep, openBlob, openProject, close, save, tidy, undo, redo, settle, full, thumbs, put, preview } from './photo.js';
import { V, setup, draw, compose, clear, showMask, recenter, change } from './view.js';
import { U, NAMES, TOPICS, groups, group, names, go, sheet, layers, pick, remove, handMode, look, strip, choose as chooseFace, ring, areaLine, jobOn, parts, resetJob, dropJob, forgetFaces } from './sheets.js';
import { TOOLS, LOOKS, BENDS, curveLut, curvePoints } from './tools.js';
import { drawItem, FONTS, pictures } from './items.js';
import { savePicture, sendPicture, net } from './phone.js';
import * as New from './updates.js';
import { icon, D } from './icons.js';
import RO from './ro.js';

const $ = (s) => document.getElementById(s), svg = (d) => `<svg class="i" viewBox="0 0 24 24" aria-hidden="true"><path d="${d}"/></svg>`, esc = (s) => String(s).replace(/[&<>"]/g, (c) => `&#${c.charCodeAt(0)};`);
const get = (k, d) => { try { return localStorage[k] || d; } catch (e) { return d; } }, set = (k, v) => { try { localStorage[k] = v; } catch (e) {} };
const language = () => { const l = get('language', 'phone'); return l === 'phone' ? (/^(ro|mo)/i.test(navigator.language) ? 'ro' : 'en') : l; };
let ro = language() === 'ro';
/* somebody has used the app before */
const known = (() => { try { return localStorage.length > 0; } catch (e) { return false; } })() || !!(await DB.all('projects').catch(() => [])).length;
export const T = (s) => (ro && RO[s]) || s;
const LOOK = { back: 'M15 5l-7 7 7 7', search: 'M4 10.5a6.500 6.500 0 1 0 13 0a6.500 6.500 0 1 0-13 0M15.500 15.500L20 20', x: 'M6 6l12 12M18 6L6 18', set: 'M4 7h10M18 7h2M4 17h2M10 17h10M14 7a2 2 0 1 0 4 0a2 2 0 1 0-4 0M6 17a2 2 0 1 0 4 0a2 2 0 1 0-4 0', undo: 'M8 5L4 9l4 4M4 9h10a5 5 0 0 1 0 10h-4', redo: 'M16 5l4 4-4 4M20 9H10a5 5 0 0 0 0 10h4', camera: 'M4 8h3l2-3h6l2 3h3a1 1 0 0 1 1 1v9a1 1 0 0 1-1 1H4a1 1 0 0 1-1-1V9a1 1 0 0 1 1-1M8.500 13a3.500 3.500 0 1 0 7 0a3.500 3.500 0 1 0-7 0', compare: 'M12 3v18M9 6H4v12h5M15 6h5v12h-5' };

let toastTimer = 0;
const toast = (s, ms = 2600) => { const t = $('toast'); t.textContent = T(s); t.classList.add('on'); clearTimeout(toastTimer); toastTimer = setTimeout(() => t.classList.remove('on'), ms); };
async function work(words, f) {
  if (V.busy) return;
  V.busy = true; $('busy').lastElementChild.textContent = T(words); const t = setTimeout(() => { $('busy').hidden = false; }, 120);
  try { return await f(); } catch (e) { console.error(e); toast(/memory|allocation/i.test(e.message) ? 'The phone has not enough memory for this' : /finder/i.test(e.message) ? 'The object finder did not start' : 'That did not work'); }
  finally { clearTimeout(t); $('busy').hidden = true; V.busy = false; refresh(); }
}
/* files */
let chosen = null;
for (const id of ['file', 'files', 'camera']) $(id).onchange = (e) => { const f = [...e.target.files]; e.target.value = ''; if (f.length && chosen) chosen(f); };
const choose = (f, id = 'file') => { chosen = f; $(id).click(); };
$('color').onchange = (e) => { if (U.anyColor) U.anyColor(e.target.value); refresh(); };
Object.assign(U.ui, {
  T, toast, work, choose, sheet: () => refresh(), mask: (m) => showMask(m),
  anyColor: (now, f) => { U.anyColor = f; $('color').value = now; $('color').click(); },
  pickColor: (x, y) => { const k = P.canvas.width / P.w, d = P.canvas.getContext('2d').getImageData(Math.floor(x * k), Math.floor(y * k), 1, 1).data; V.pen = { ...V.pen, c: '#' + [0, 1, 2].map((i) => d[i].toString(16).padStart(2, '0')).join('') }; U.pick = false; refresh(); },
  edit: (id, fresh) => words(id, fresh), faces: look,
  kept: async () => { U.kept.forEach((k) => URL.revokeObjectURL(k.url)); return (await DB.all('pictures')).filter((p) => p.keep).sort((a, b) => b.time - a.time).map((p) => ({ id: p.id, blob: p.blob, url: URL.createObjectURL(p.blob) })); },
  useKept: async (k) => { if (!pictures.has(k.id)) pictures.set(k.id, await createImageBitmap(k.blob)); return k.id; }
});

/* start page */
const QUICK = [['Improve automatically', 'wand', () => choose((f) => open(f[0], () => pick('adjust', 'Improve automatically')))], ['Remove the background', 'cutout', () => choose((f) => open(f[0], () => { go('cutout', 'Background'); return pick('cutout', 'Remove the background'); }))], ['Make a collage', 'grid', () => choose(collage, 'files')], ['Start with an empty page', 'box', emptyPage]];
let urls = [];
async function home() {
  New.look();
  $('editor').hidden = $('all').hidden = $('settings').hidden = true; $('home').hidden = false;
  document.querySelectorAll('[data-t]').forEach((e) => { e.textContent = T(e.dataset.t); });
  $('quick').innerHTML = QUICK.map(([n, d], i) => `<button data-i="${i}">${svg(D[d])}<span>${T(n)}</span></button>`).join('');
  $('open').innerHTML = svg(D.pic) + T('Open a photo'); $('shoot').innerHTML = svg(LOOK.camera); $('shoot').ariaLabel = T('Take a photo'); $('set').innerHTML = svg(LOOK.set); $('set').ariaLabel = T('Settings');
  $('recent').hidden = !keep.on; $('picture').hidden = keep.on;
  if (!keep.on && !$('picture').src) $('picture').src = `pictures/${Math.floor(Math.random() * 11)}.jpg`;
  if (!keep.on) return;
  const all = (await DB.all('projects').catch(() => [])).sort((a, b) => b.time - a.time).slice(0, 30);
  urls.forEach((u) => URL.revokeObjectURL(u)); urls = all.map((p) => (p.thumb ? URL.createObjectURL(p.thumb) : ''));
  $('projects').innerHTML = all.map((p, i) => `<button data-id="${p.id}" aria-label="${T('Continue')} ${i + 1}"><img src="${urls[i]}" alt=""></button>`).join('') || `<p>${T('Photos you work on will be here.')}</p>`;
}
$('quick').onclick = (e) => { const b = e.target.closest('button'); if (b) QUICK[b.dataset.i][2](); };
$('open').onclick = () => choose((f) => open(f[0])); $('shoot').onclick = () => choose((f) => open(f[0]), 'camera'); $('set').onclick = settings;
$('hide').onclick = () => { keep.on = false; home(); toast('You can show it again in the settings'); };
let held = 0, holding = 0;
$('projects').onpointerdown = (e) => { const b = e.target.closest('button'); held = 0; if (b) holding = setTimeout(() => { held = 1; ask('Forget this photo?', 'It is only taken off the list. The photo on your phone stays.', 'Forget', async () => { await DB.del('projects', b.dataset.id); await tidy(); home(); }); }, 550); };
$('projects').onpointerup = $('projects').onpointercancel = $('projects').onpointermove = () => clearTimeout(holding);
$('projects').oncontextmenu = (e) => e.preventDefault();
$('projects').onclick = (e) => { const b = e.target.closest('button'); if (b && !held) work('Opening…', async () => { await openProject(b.dataset.id); await editor(); }); };

async function open(blob, then) {
  await work('Opening…', async () => { const smaller = await openBlob(blob); await editor(); if (smaller) toast('This photo is very large and was made a little smaller'); });
  if (P.open && then) { await then(); refresh(); }
}
async function editor() {
  U.topic = U.prev = 'adjust'; U.grp = {}; U.tool = ''; V.sel = ''; V.from = null; forgetFaces(); V.pen = { n: 'Brush', c: '#D93025', w: 12 }; recenter();
  $('home').hidden = $('all').hidden = true; $('editor').hidden = false;
  const old = Object.values(U.thumbs); U.thumbs = {}; place = ''; refresh(); $('topics').scrollLeft = 0;
  U.kept = await U.ui.kept().catch(() => []);
  const t = await thumbs(150); old.forEach((u) => URL.revokeObjectURL(u));
  const url = async (d) => { const c = new OffscreenCanvas(t.w, t.h); c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(d), t.w, t.h), 0, 0); return URL.createObjectURL(await c.convertToBlob({ type: 'image/jpeg', quality: .85 })); };
  const c = new OffscreenCanvas(t.w, t.h); c.getContext('2d').drawImage(P.before, 0, 0, t.w, t.h);
  U.thumbs.Original = URL.createObjectURL(await c.convertToBlob({ type: 'image/jpeg', quality: .85 }));
  for (const [i, d] of t.list.entries()) U.thumbs[LOOKS[i]] = await url(d);
  refresh();
}
const toBlob = (c, type = 'image/png') => c.convertToBlob({ type, quality: .95 });
function emptyPage() {
  const S = [['Square', 2048, 2048], ['Portrait post', 1640, 2050], ['Story', 1440, 2560], ['Wide', 2560, 1440]];
  dialog(`<h2>${T('Start with an empty page')}</h2><div class="grid">${S.map(([n], i) => `<button data-i="${i}">${svg({ Square: D.r11, 'Portrait post': D.r45, Story: D.r916, Wide: D.r169 }[n])}<span>${T(n)}</span></button>`).join('')}</div>`, (b) => { const [, w, h] = S[b.dataset.i], c = new OffscreenCanvas(w, h), x = c.getContext('2d'); x.fillStyle = '#fff'; x.fillRect(0, 0, w, h); toBlob(c).then((q) => open(q, () => go('draw'))); });
}
async function collage(files) {
  const n = Math.min(files.length, 9); if (n < 2) return toast('Choose two to nine photos');
  let q; await work('Making the collage…', async () => {
    const rows = { 2: [1, 1], 3: [1, 2], 4: [2, 2], 5: [2, 3], 6: [2, 2, 2], 7: [2, 3, 2], 8: [3, 2, 3], 9: [3, 3, 3] }[n], W = 2400, H = 3000, gap = 28, c = new OffscreenCanvas(W, H), x = c.getContext('2d'); let i = 0;
    x.fillStyle = '#fff'; x.fillRect(0, 0, W, H); x.imageSmoothingQuality = 'high';
    for (const [r, m] of rows.entries()) for (let k = 0; k < m; k++) {
      const w = (W - gap * (m + 1)) / m, h = (H - gap * (rows.length + 1)) / rows.length, l = gap + k * (w + gap), t = gap + r * (h + gap), p = await createImageBitmap(files[i++]), z = Math.max(w / p.width, h / p.height), sw = w / z, sh = h / z;
      x.drawImage(p, (p.width - sw) / 2, (p.height - sh) * .4, sw, sh, l, t, w, h); p.close();
    }
    q = await toBlob(c, 'image/jpeg');
  });
  if (q) await open(q);
}

/* editor */
const art = ([b, ...p]) => `<svg class="art" viewBox="${b.join(' ')}" aria-hidden="true">${p.map(([d, f, s, w, o]) => `<path d="${d}" fill="${f}" stroke="${s || 'none'}" stroke-width="${w || 0}" stroke-linecap="round" stroke-linejoin="round" fill-opacity="${o ?? 1}"/>`).join('')}</svg>`;
const samples = {};
const sample = (n) => samples[n] || (samples[n] = (() => { const c = document.createElement('canvas'), x = c.getContext('2d'); c.width = 168; c.height = 100; x.translate(84, 50); drawItem(x, { id: 'sample', k: 'text', style: n, t: 'Aa', size: 50 }, 1, true); return c.toDataURL(); })());
let now = { cards: [] };
function refresh() {
  if ($('editor').hidden || !P.open) return;
  const t = U.topic, share = t === 'share', lay = t === 'layers', cut = t === 'cutout' && group() === 'Choose';
  V.mode = share ? 'share' : t === 'size' ? 'crop' : U.pick ? 'tap' : t === 'draw' ? 'draw' : cut ? { 'Tap on a thing': 'tap', 'Paint over it': 'mask+', 'Rub away': 'mask-', 'Draw a box': 'box' }[U.cut] : ['retouch', 'portrait', 'faces'].includes(t) ? handMode() : ['text', 'stick', 'layers', 'adjust', 'looks', 'cutout'].includes(t) ? 'move' : 'view';
  V.items = ['text', 'stick', 'layers', 'faces', 'retouch'].includes(t); V.fx = ['retouch', 'portrait', 'faces'].includes(t) ? parts() : null;
  const flat = ['retouch', 'portrait', 'faces', 'cutout'].includes(t); if (P.flat !== flat) { P.flat = flat; if (P.doc.tools.some((x) => BENDS.includes(x.n))) preview(); } V.ring = ['portrait', 'faces'].includes(t) ? ring() : null;
  if (V.sel && !(V.fx || P.doc.items).some((i) => i.id === V.sel)) V.sel = '';
  if (!V.items) V.sel = '';
  V.showMask = (t === 'cutout' && !!P.doc.mask && (!P.doc.bg || (cut && /mask/.test(V.mode)))) || (t === 'portrait' && !!U.job && !!U.shape4);
  areaLine();
  if (V.mask !== P.doc.mask) { V.mask = P.doc.mask; showMask(V.mask); }
  now = sheet();
  $('undo').disabled = !P.past.length; $('redo').disabled = !P.next.length;
  $('title').textContent = share ? T('Save and share') : ''; $('history').hidden = $('find').hidden = $('done').hidden = share; $('topics').hidden = share; $('finish').hidden = !share;
  $('hint').textContent = T(now.hint); $('compare').hidden = share || lay || t === 'size'; $('layers').hidden = share || lay || t === 'size'; $('list').hidden = !lay;
  const deep = U.tool || (t === 'portrait' && U.job);
  $('chips').innerHTML = deep ? `<button class="round" data-do="out" aria-label="${T('Back')}">${svg(LOOK.back)}</button><b>${T(deep)}</b>${U.tool || P.doc.port.some((o) => o.n === U.job) || (U.job && jobOn(U.job)) ? `<button class="link" data-do="reset">${T('Reset')}</button><button class="link" data-do="off">${T(U.tool ? 'Remove' : 'Take it away')}</button>` : ''}` : groups(t).map((g) => `<button class="g${g === group() ? ' on' : ''}" data-g="${g}" aria-pressed="${g === group()}"><span>${T(g)}</span></button>`).join('');
  const row = strip(); $('who').hidden = !row.length; $('sheet').classList.toggle('tall', !!row.length); $('who').ariaLabel = T('Who should change?');
  $('who').innerHTML = row.map((f) => `<button data-f="${f.i}" class="${f.on ? 'on' : ''}${f.used ? ' used' : ''}" aria-pressed="${f.on}" aria-label="${esc(T(f.n))}">${f.img ? `<img src="${f.img}" alt="">` : T(f.n)}</button>`).join('');
  cards(); slide(now.slider); if (lay) list(); curve();
  $('topics').innerHTML = [...TOPICS, 'all'].map((n) => `<button data-n="${n}" class="${n === t ? 'on' : ''}"><span>${svg(D[n])}</span>${T(NAMES[n] || 'All tools')}</button>`).join('');
  draw();
}
let place = '';
function cards() {
  const el = $('cards'), key = U.topic + group() + U.tool + U.job, x = key === place ? el.scrollLeft : 0; place = key;
  el.innerHTML = now.cards.map((c, i) => {
    const n = c.n ? `<span lang="${ro ? 'ro' : 'en'}">${esc(T(c.n))}</span>` : '', v = c.val ? `<em>${c.val}</em>` : '';
    const inner = 'img' in c ? (c.img ? `<img src="${c.img}" alt="">` : '') : c.sw ? `<i style="background:${c.sw}"></i>` : c.art ? art(c.art) : c.title ? `<img class="aa" src="${sample(c.title)}" alt="">` : c.font ? `<span class="f" style="font-family:${c.font}">Aa</span>` : svg(c.d);
    return `<button data-i="${i}" class="card${c.on ? ' on' : ''}${'img' in c ? ' photo' : ''}${c.clear ? ' clear' : ''}${c.sw ? ' sw' : ''}" aria-pressed="${!!c.on}"${c.sw && !c.n ? ` aria-label="${c.sw}"` : ''}>${inner}${n}${v}</button>`;
  }).join('');
  el.scrollLeft = x; if (!x) { const o = el.querySelector('.on'); if (o && o.offsetLeft + o.offsetWidth > el.clientWidth) el.scrollLeft = o.offsetLeft - el.clientWidth / 2 + 40; }
}
$('cards').onclick = async (e) => { const b = e.target.closest('.card'); if (!b || V.busy) return; settle(); await now.cards[b.dataset.i].pick(); refresh(); };
$('chips').onclick = (e) => {
  const b = e.target.closest('button'); if (!b) return; settle();
  if (b.dataset.g) { U.grp[U.topic] = groups(U.topic).indexOf(b.dataset.g); U.pick = false; U.knob = ''; V.from = null; }
  if (U.job && b.dataset.do) { if (b.dataset.do === 'out') U.job = U.paint = ''; if (b.dataset.do === 'off') dropJob(); if (b.dataset.do === 'reset') resetJob(); return refresh(); }
  const tools = P.doc.tools, n = U.tool;
  if (b.dataset.do === 'out') U.tool = '';
  if (b.dataset.do === 'off') { U.tool = ''; put({ tools: tools.filter((x) => x.n !== n) }); }
  if (b.dataset.do === 'reset') put({ tools: tools.map((x) => (x.n === n ? { ...x, v: TOOLS[n].p.map((p) => p[3]) } : x)) });
  refresh();
};
$('who').onclick = async (e) => { const b = e.target.closest('button'); if (!b || V.busy) return; settle(); await chooseFace(+b.dataset.f); refresh(); };
$('topics').onclick = (e) => { const b = e.target.closest('button'); if (!b) return; settle(); if (b.dataset.n === 'all') return all(U.topic); go(b.dataset.n); if (b.dataset.n === 'size') recenter(); refresh(); if (['portrait', 'faces'].includes(b.dataset.n) && !P.faces) look().then(refresh); b.isConnected || $('topics').querySelector('.on')?.scrollIntoView({ inline: 'nearest', block: 'nearest' }); };

/* the slider: it can be dragged from anywhere on it */
function slide(s) {
  const el = $('slide'); if (!s) { el.innerHTML = ''; return; }
  el.innerHTML = `<label>${T(s.label)}</label><div class="track" data-min="${s.min}"><i></i><b></b><input type="range" aria-label="${T(s.label)}" min="${s.min}" max="${s.max}" value="${s.v}"></div><output></output>`; knob(s);
}
function knob(s) { const at = (s.v - s.min) / (s.max - s.min) * 100, z = s.min < 0 ? -s.min / (s.max - s.min) * 100 : 0, t = $('slide').querySelector('.track'); if (!t) return; t.children[0].style.cssText = `left:${Math.min(at, z)}%;width:${Math.abs(at - z)}%`; t.children[1].style.left = at + '%'; t.children[2].value = s.v; $('slide').querySelector('output').textContent = s.show; }
let drag = null;
const slideTo = (v) => { const s = now.slider; v = Math.min(Math.max(Math.round(v), s.min), s.max); if (v === s.v) return; s.set(v); now = { ...sheet(), cards: now.cards }; knob(now.slider); marks(); curve(); };
$('slide').addEventListener('pointerdown', (e) => { const t = e.target.closest('.track'); if (!t || !now.slider || V.busy) return; const r = t.getBoundingClientRect(), s = now.slider, at = r.left + (s.v - s.min) / (s.max - s.min) * r.width, near = Math.abs(e.clientX - at) < 34; t.setPointerCapture(e.pointerId); drag = { r, off: near ? at - e.clientX : 0 }; if (!near) slideTo(s.min + (e.clientX - r.left) / r.width * (s.max - s.min)); });
$('slide').addEventListener('pointermove', (e) => { if (!drag) return; const s = now.slider; let v = s.min + (e.clientX + drag.off - drag.r.left) / drag.r.width * (s.max - s.min); if (s.min < 0 && Math.abs(v) < (s.max - s.min) * .012) v = 0; slideTo(v); });
for (const n of ['pointerup', 'pointercancel']) $('slide').addEventListener(n, () => { if (drag) { drag = null; settle(); refresh(); } });
$('slide').addEventListener('input', (e) => slideTo(+e.target.value)); $('slide').addEventListener('change', () => { settle(); refresh(); });
/* only the small numbers on the cards, while the finger moves */
function marks() { const c = sheet().cards; $('cards').querySelectorAll('.card').forEach((b, i) => { const v = c[i] && c[i].val; let e = b.querySelector('em'); if (v && !e) { e = document.createElement('em'); b.append(e); } if (e) e.textContent = v || ''; }); }

/* the curve on the photo: its points can be dragged up and down */
function curve() {
  const on = U.tool === 'Curves', t = on && P.doc.tools.find((x) => x.n === 'Curves'); $('curve').toggleAttribute('hidden', !t); if (!t) return;
  const p = curvePoints(t.v), f = curveLut(p); let d = '';
  for (let i = 0; i <= 50; i++) d += `${i ? 'L' : 'M'}${i * 5} ${250 - f(i / 50) * 250}`;
  $('curve').innerHTML = `<path d="M62.500 0v250M125 0v250M187.500 0v250M0 62.500h250M0 125h250M0 187.500h250M0 250L250 0" stroke="#fff" stroke-opacity=".2" fill="none"/><path d="${d}" stroke="#fff" stroke-width="3.500" fill="none"/>${p.map(([x, y], i) => `<circle cx="${x * 250}" cy="${250 - y * 250}" r="13" fill="${i === U.par ? '#38A4FF' : '#1C2733'}" stroke="#fff" stroke-width="3"/>`).join('')}`;
}
let bend = null;
$('curve').addEventListener('pointerdown', (e) => { const r = $('curve').getBoundingClientRect(), i = Math.min(4, Math.max(0, Math.round((e.clientX - r.left) / r.width * 4))); U.par = i; refresh(); $('curve').setPointerCapture(e.pointerId); bend = { y: e.clientY, v: now.slider.v, k: [200, 400, 300, 400, 200][i] / r.height }; });
$('curve').addEventListener('pointermove', (e) => { if (bend) slideTo(bend.v + (bend.y - e.clientY) * bend.k); });
for (const n of ['pointerup', 'pointercancel']) $('curve').addEventListener(n, () => { bend = null; settle(); refresh(); });

/* layers */
let rows = [];
function list() {
  rows = layers();
  $('list').innerHTML = `<div class="line">${T('Layers')}<button class="link" data-do="done">${T('Done')}</button></div>` + rows.map((r, i) => `<div class="row${r.id && r.id === V.sel ? ' on' : ''}${r.h ? ' off' : ''}" data-i="${i}"><button class="n" data-do="open"><span class="p">${r.img ? `<img src="${r.img}" alt="">` : r.d ? svg(r.d) : ''}</span><span>${esc(r.n)}</span></button>${r.eye ? `<button class="round" data-do="eye" aria-label="${T(r.h ? 'Show' : 'Hide')}">${svg(r.h ? D.eyeOff : D.eye)}</button>` : ''}${r.id || r.del ? `<button class="round" data-do="del" aria-label="${T('Delete')}">${svg(D.trash)}</button>` : ''}</div>`).join('');
}
$('list').onclick = (e) => { const b = e.target.closest('button'); if (!b) return; if (b.dataset.do === 'done') { go(U.prev === 'layers' ? 'adjust' : U.prev); return refresh(); } const r = rows[b.closest('.row').dataset.i], w = b.dataset.do; if (w === 'eye') r.eye(); if (w === 'del') r.id ? remove(r.id) : r.del(); if (w === 'open') { if (r.id) V.sel = V.sel === r.id ? '' : r.id; else if (r.open) r.open(); } refresh(); };
$('layers').onclick = () => { settle(); go('layers'); refresh(); };
for (const [n, on] of [['pointerdown', true], ['pointerup', false], ['pointercancel', false], ['pointerleave', false]]) $('compare').addEventListener(n, () => { V.compare = on; $('compare').lastChild.textContent = T(on ? 'Before' : 'Compare'); draw(); });
$('undo').onclick = () => { undo(); refresh(); }; $('redo').onclick = () => { redo(); refresh(); };
$('find').onclick = () => all(U.topic); $('done').onclick = () => { settle(); recenter(); go('share'); refresh(); };
$('back').onclick = () => leave();
async function leave() { if (U.topic === 'share') { go(U.prev); return refresh(); } await work('Saving…', close); home(); }

/* words of titles and balloons */
function words(id, fresh) {
  const it = P.doc.items.find((i) => i.id === id); if (!it) return;
  dialog(`<h2>${T(it.k === 'text' ? 'Your text' : 'What do they say?')}</h2><textarea></textarea><div class="end"><button class="big" data-ok>${T('Done')}</button></div>`, null, (el) => {
    const a = el.querySelector('textarea'); a.value = it.t; a.focus(); if (fresh) a.select();
    el.querySelector('[data-ok]').onclick = () => { shut(); const v = a.value.trim(); if (!v && it.k === 'text') remove(id); else change(id, () => ({ t: it.k === 'text' ? v : v.replace(/\s+/g, ' ') })); refresh(); };
  });
}
Object.assign(V.on, { select: (id) => { V.sel = id; if (id.startsWith('fx:')) { U.fx = id.split(':')[2]; return refresh(); } const i = P.doc.items.find((x) => x.id === id); if (i && !['text', 'stick', 'layers'].includes(U.topic)) go(i.k === 'text' ? 'text' : 'stick', i.k === 'text' ? 'Titles' : 'Arrange'); else if (i && U.topic !== 'layers') { const t = i.k === 'text' ? 'text' : 'stick'; if (t !== U.topic) go(t); } refresh(); }, edit: (id) => { const i = P.doc.items.find((x) => x.id === id); if (i && i.t !== undefined) words(id); }, changed: () => refresh(), gesture: (n, did) => { if (did) toast(n, 800); refresh(); } });
const shut = () => { $('dialog').hidden = true; $('dialog').innerHTML = ''; };
function dialog(html, pickOne, ready) { const el = $('dialog'); el.innerHTML = `<div role="dialog" aria-modal="true">${html}</div>`; el.hidden = false; el.onclick = (e) => { if (e.target === el) return shut(); const b = e.target.closest('[data-i]'); if (b && pickOne) { shut(); pickOne(b); } }; if (ready) ready(el); }
const ask = (h, p, yes, f) => dialog(`<h2>${T(h)}</h2><p>${T(p)}</p><div class="end"><button class="big second" data-i="0">${T('Cancel')}</button><button class="big" data-i="1">${T(yes)}</button></div>`, (b) => { if (b.dataset.i === '1') f(); });

/* saving */
const MIME = { JPG: 'image/jpeg', PNG: 'image/png', WebP: 'image/webp' };
export async function picture() {
  settle(); const o = P.doc.out, through = clear() && !o.border, type = through && o.type === 'JPG' ? 'PNG' : o.type;
  const blob = await compose(await full()).convertToBlob({ type: MIME[type], quality: o.quality / 100 }), d = new Date(), z = (n) => String(n).padStart(2, '0');
  return [blob, `GIMPCraft-${d.getFullYear()}${z(d.getMonth() + 1)}${z(d.getDate())}-${z(d.getHours())}${z(d.getMinutes())}${z(d.getSeconds())}.${type.toLowerCase()}`];
}
$('save').onclick = () => work('Saving…', async () => { await savePicture(...await picture()); await save(); toast('Saved in your pictures, in the album GIMPCraft'); });
$('send').onclick = () => work('Getting it ready…', async () => { await sendPicture(...await picture()); });
/* light, colors, looks and the way it is saved, on many photos at once. Then the open one is back */
U.ui.many = () => choose((files) => work('Working on the photos…', async () => {
  const { adj, tools, look, lookAmt, out } = P.doc, keepDoc = P.doc, more = { faces: P.faces, blobs: [...P.blobs] }, id = P.id, blob = P.blob, was = P.saved, past = P.past, next = P.next, pics = [...pictures]; let n = 0;
  await save();
  for (const f of files) {
    $('busy').lastElementChild.textContent = `${T('Working on the photos…')} ${++n} / ${files.length}`;
    try { await openBlob(f, { adj, tools, look, lookAmt, out }); P.past = []; const [b, name] = await picture(); await savePicture(b, name.replace('.', `-${n}.`)); } catch (e) { console.warn(e); n--; }
  }
  await openBlob(blob, keepDoc, more); for (const [k, v] of pics) pictures.set(k, v); Object.assign(P, { id, saved: was, past, next }); go('share', 'More photos');
  toast(`${n} ${T('photos are saved in the album GIMPCraft')}`, 4000);
}), 'files');
P.on.thumb = async () => { const c = compose(P.canvas, 420); const w = new OffscreenCanvas(c.width, c.height), x = w.getContext('2d'); x.fillStyle = '#fff'; x.fillRect(0, 0, c.width, c.height); x.drawImage(c, 0, 0); return w.convertToBlob({ type: 'image/jpeg', quality: .82 }); };
P.on.draw = draw; P.on.undo = () => { $('undo').disabled = !P.past.length; $('redo').disabled = !P.next.length; };
P.on.error = (e) => { console.error(e); toast('That did not work'); };

/* all tools */
const SYN = { 'Remove the background': 'cut out transparent decupeaza', 'Mirror': 'flip', 'Rescue dark areas': 'shadows umbre', 'Vignette': 'dark corners frame', 'Free': 'crop cut taie', 'Make it sharper': 'focus clear', 'Big pixels': 'censor hide face cenzura', 'Pixelize': 'censor hide face', 'White border': 'frame rama', 'Instant photo': 'polaroid frame rama', 'Straighten': 'rotate horizon roteste', 'Tap on a thing': 'select object person selecteaza', 'Main subject': 'select person hair', 'Another background': 'replace sky cer', 'Say': 'speech bubble comic', 'Think': 'speech bubble comic', 'JPG': 'export', 'PNG': 'export transparent', '2048': 'resize smaller size', '1080': 'resize smaller size instagram', 'Tilt-shift': 'miniature blur', 'Color splash': 'one color black white', 'Remove a person': 'object eraser magic delete sterge om', 'Remove something small': 'object eraser wire sterge obiect', 'Fix small spots': 'heal pimple acne cos', 'Pimples and spots': 'acne heal cos', 'Copy from another place': 'clone stamp stampila', 'Make a place lighter': 'dodge brighten', 'Make a place darker': 'burn', 'Push into shape': 'liquify slim body warp slabeste', 'Lip color': 'lipstick makeup ruj', 'Hair color': 'dye vopsea par', 'Less shine': 'powder matte', 'Smooth skin': 'beauty soft filter', 'Less redness': 'color', 'Erase': 'eraser transparent', 'Face width': 'slim', 'Surprise me': 'random' };
const flat = (s) => s.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g, '');
let from = 'adjust';
function all(topic) { from = NAMES[topic] ? topic : 'adjust'; $('q').value = ''; $('q').placeholder = T('What do you want to do?'); $('all').hidden = false; $('shut').innerHTML = svg(LOOK.x); $('shut').ariaLabel = T('Close'); found(); }
function found() {
  const q = flat($('q').value.trim()), ids = [...TOPICS, 'layers', 'share'], out = [];
  $('sections').hidden = !!q; $('sections').innerHTML = ids.map((t) => `<button data-n="${t}" class="${t === from ? 'on' : ''}">${T(NAMES[t])}</button>`).join('');
  for (const t of q ? ids : [from]) for (const g of groups(t)) { const n = names(t, g).filter((x) => !q || flat([x, T(x), g, T(g), SYN[x] || ''].join(' ')).includes(q)); if (n.length) out.push(`<h2>${q ? T(NAMES[t]) + ' · ' : ''}${T(g)}</h2><div class="grid">${n.map((x) => `<button data-t="${t}" data-g="${g}" data-n="${esc(x)}">${svg(icon(x, t))}<span>${esc(T(x))}</span></button>`).join('')}</div>`); }
  $('found').innerHTML = out.join('') || `<p>${T('Nothing found. Try another word, like “blur” or “frame”.')}</p>`; $('found').scrollTop = 0;
}
$('q').oninput = found; $('shut').onclick = () => { $('all').hidden = true; };
$('sections').onclick = (e) => { const b = e.target.closest('button'); if (b) { from = b.dataset.n; found(); } };
$('found').onclick = async (e) => { const b = e.target.closest('button'); if (!b) return; $('all').hidden = true; const { t, g, n } = b.dataset; settle(); go(t, g); refresh(); await pick(t, n); refresh(); };

/* settings */
function settings() {
  const l = get('language', 'phone'), el = $('settings'); el.hidden = false;
  el.innerHTML = `<header><button class="round" data-do="back" aria-label="${T('Back')}">${svg(LOOK.back)}</button><b>${T('Settings')}</b></header><div class="body"><h2>${T('Start page')}</h2>
  <button class="setting" data-do="recent" role="switch" aria-checked="${keep.on}"><span>${T('Continue (recent files)')}<small>${T(keep.on ? 'Shown on the start page' : 'Hidden. New files are not remembered.')}</small></span><i></i></button>
  <button class="setting" data-do="clear"><span>${T('Clear the list')}<small>${T('Your photos are not deleted')}</small></span></button>
  <button class="setting" data-do="stickers"><span>${T('Delete my cut-outs')}<small>${T('The ones you kept as stickers')}</small></span></button>
  <h2>${T('Language')}</h2><div class="three">${[['en', 'English'], ['ro', 'Română'], ['phone', T('Like the phone')]].map(([k, n]) => `<button data-l="${k}" class="${k === l ? 'on' : ''}">${n}</button>`).join('')}</div>
  <h2>${T('New versions')}</h2><button class="setting" data-do="auto" role="switch" aria-checked="${New.auto.on}"><span>${T('Look for new versions')}<small>${T('Once a day. You decide when to install one.')}</small></span><i></i></button>
  <button class="setting" data-do="look"><span>${T('Look now')}<small>${T('This is version')} ${New.version()}</small></span></button>
  <h2>${T('Good to know')}</h2><div class="setting"><span>${T('Everything happens on your phone')}<small>${T('No photo is sent anywhere. The app only asks GitHub for new versions.')}</small></span></div>
  <button class="setting" data-do="news"><span>${T('What is new')}<small>${T('In version')} ${New.version()}</small></span></button>
  <div class="setting"><span>GIMPCraft<small>${T('Free software, GPL 3 or later. The fonts and the object finder have their own free licenses.')}</small></span></div></div>`;
}
$('settings').onclick = (e) => {
  const b = e.target.closest('button'); if (!b) return; const w = b.dataset.do;
  if (b.dataset.l) { set('language', b.dataset.l); ro = language() === 'ro'; document.documentElement.lang = ro ? 'ro' : 'en'; home().then(settings); return; }
  if (w === 'back') { $('settings').hidden = true; home(); }
  if (w === 'news') whatsNew();
  if (w === 'auto') { New.auto.on = !New.auto.on; settings(); }
  if (w === 'look') work('Looking for a new version…', async () => { try { if (!await New.look(true)) toast('You have the newest version'); else news(); } catch (x) { toast('GitHub can not be reached now'); } });
  if (w === 'recent') { keep.on = !keep.on; settings(); }
  if (w === 'clear') ask('Clear the list?', 'What you did to these photos can not be changed anymore. The photos on your phone stay.', 'Clear', async () => { await DB.clear('projects'); await tidy(); toast('The list is empty'); });
  if (w === 'stickers') ask('Delete my cut-outs?', 'Photos that use them keep them.', 'Delete', async () => { const used = new Set((await DB.all('projects')).flatMap((p) => p.doc.items.map((i) => i.pic))); for (const p of await DB.all('pictures')) if (p.keep) { if (used.has(p.id)) await DB.put('pictures', { ...p, keep: false }); else await DB.del('pictures', p.id); } toast('Done'); });
};

/* new versions: a line on the start page, and a dialog that tells what is new */
const mega = (n) => Math.max(1, Math.round(n / 1e6)) + ' MB';
New.onChange(() => {
  const { found: f, step } = New.state, el = $('update'), busy = typeof step === 'number'; el.hidden = !f; if (!f) return;
  el.innerHTML = `<span>${busy ? `${T('Getting the new version…')} ${step}%` : `${T(step === 'ready' ? 'Ready to install:' : 'New version:')} ${esc(f.version)}`}</span>${busy ? `<button class="link" data-do="stop" style="padding-right:12px">${T('Stop')}</button><i style="width:${step}%"></i>` : `<button class="link" data-do="news">${T(step === 'ready' ? 'Install' : 'Update')}</button><button class="round" data-do="skip" aria-label="${T('Not this version')}">${svg(LOOK.x)}</button>`}`;
});
$('update').onclick = (e) => { const w = e.target.closest('button')?.dataset.do; if (w === 'stop') New.stop(); if (w === 'skip') { New.skip(); toast('You can look for it again in the settings'); } if (w === 'news') news(); };
const WHY = [[/stopped/, 'Stopped. It goes on from there next time.'], [/space/, 'There is not enough space on the phone'], [/checksum/, 'The download was damaged. Please try again.'], [/key/, 'This version has to be installed by hand, from GitHub'], [/older|not this app/, 'This is not a newer version'], [/./, 'The connection was lost. It goes on from there next time.']];
const failed = (e) => { console.warn(e); toast(WHY.find(([r]) => r.test(e.message))[1], 4200); };
const install = () => New.install().catch(failed);
function news() {
  const { found: f, step } = New.state; if (!f || typeof step === 'number') return; if (step === 'ready') return install();
  const lines = f.notes.split('\n').filter((l) => /^\s*[-*] /.test(l)).slice(0, 12).map((l) => `<li>${esc(l.replace(/^\s*[-*] /, '').replace(/[*`]/g, ''))}</li>`).join('');
  dialog(`<h2>GIMPCraft ${esc(f.version)}</h2>${lines ? `<ul>${lines}</ul>` : ''}<p>${T('You can go on working while it downloads:')} ${mega(f.size)}. ${T('Then Android asks if it may be installed. Your photos stay.')}</p><div class="end"><button class="big second" data-i="0">${T('Later')}</button><button class="big" data-i="1">${T('Download')}</button></div>`, (b) => {
    if (b.dataset.i === '1') New.get().then(() => { if ($('editor').hidden) install(); else toast('The new version is ready. You find it on the start page.', 4200); }, failed);
  });
}

/* what the phone asks for */
window.phoneBack = () => {
  if (V.busy) return true;
  if (!$('dialog').hidden) shut(); else if (!$('all').hidden) $('all').hidden = true; else if (!$('settings').hidden) { $('settings').hidden = true; home(); }
  else if (!$('editor').hidden) { if (U.tool || U.job) { U.tool = U.job = U.paint = ''; refresh(); } else if (U.topic === 'layers') { go(U.prev); refresh(); } else leave(); } else return false;
  return true;
};
window.phoneOpen = async (url) => { shut(); $('all').hidden = $('settings').hidden = true; try { await open(await (await fetch(url)).blob()); } catch (e) { toast('That did not work'); } };
window.phoneAway = () => { settle(); save(); };
document.addEventListener('visibilitychange', () => { if (document.hidden) window.phoneAway(); });

for (const [id, d, n] of [['back', LOOK.back, 'Back'], ['undo', LOOK.undo, 'Undo'], ['redo', LOOK.redo, 'Redo'], ['find', LOOK.search, 'All tools']]) { $(id).innerHTML = svg(d); $(id).ariaLabel = T(n); }
document.documentElement.lang = ro ? 'ro' : 'en';
$('compare').innerHTML = svg(LOOK.compare) + `<span>${T('Compare')}</span>`; $('layers').innerHTML = svg(D.layers) + `<span>${T('Layers')}</span>`;
setup($('view'));
await home();
/* what is new, once after every update. Not after the first installation */
async function whatsNew() {
  const s = await (await fetch(ro ? 'news-ro.txt' : 'news.txt')).text(), li = s.split('\n').filter((l) => /^- /.test(l)).map((l) => `<li>${esc(l.slice(2)).replace(/\*\*(.+?)\*\*/g, '<b>$1</b>')}</li>`).join('');
  dialog(`<h2>${T('What is new')}</h2><ul>${li}</ul><div class="end"><button class="big" data-i="0">${T('Got it')}</button></div>`, () => {});
}
{ const build = window.Phone && Phone.build ? Phone.build() : window.TEST_BUILD || 0, last = get('build', ''); if (build) { if (last ? +last < build : known) whatsNew(); set('build', build); } }
/* the fonts are drawn on a canvas, which does not wait for them */
Promise.all(Object.values(FONTS).map((f) => document.fonts.load(`20px ${f}`))).then(() => { for (const k in samples) delete samples[k]; refresh(); });
window.GC = { P, V, U, refresh, picture, pick, go, open, T, names, groups, net, New };
