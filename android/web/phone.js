/* phone.js — What only the phone can do: save, send, and find objects.
 *
 * exports: phone, savePicture(), sendPicture(), findStart(), findAt(), net(),
 *          releases(), getUpdate(), stopUpdate(), installUpdate()
 * used_by: app.js, finder.js, sheets.js, updates.js
 * rules:   MainActivity.java answers with phoneAnswer (id, error, value).
 *          Without the app (in a browser, for the tests) pictures are downloaded and
 *          objects are found by android/tests/server.py.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */
export const phone = window.Phone || null;
const wait = new Map();
let n = 0;
window.phoneAnswer = (id, error, value) => { const w = wait.get(id); wait.delete(id); if (w) error ? w[1](new Error(error)) : w[0](value); };
const call = (name, ...a) => new Promise((ok, no) => { wait.set(++n, [ok, no]); phone[name](n, ...a); });

export const base64 = async (blob) => { const r = new FileReader(); return new Promise((ok, no) => { r.onload = () => ok(r.result.slice(r.result.indexOf(',') + 1)); r.onerror = () => no(r.error); r.readAsDataURL(blob); }); };
async function hand(blob, name, how) {
  if (!phone) { const a = document.createElement('a'); a.href = URL.createObjectURL(blob); a.download = name; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 9000); return 'download'; }
  /* in pieces: a string of the whole photo would be too much at once */
  await call('begin');
  for (let i = 0; i < blob.size; i += 1500000) await call('piece', await base64(blob.slice(i, i + 1500000)));
  return call(how, name, blob.type);
}
export const savePicture = (blob, name) => hand(blob, name, 'save');
export const sendPicture = (blob, name) => hand(blob, name, 'send');

const post = async (path, body) => { const r = await fetch(path, { method: 'POST', body }); if (!r.ok) throw new Error('No object finder here'); return r.json(); };
export const findStart = async (blob) => (phone ? call('look', await base64(blob)) : post('/finder/look', blob));
/* points: [[x, y, kind], ...] in parts of the photo. Answers with 3 masks of 256 x 256 and how good they are */
export const findAt = async (points) => { const s = JSON.stringify(points), r = phone ? JSON.parse(await call('find', s)) : await post('/finder/find', s); return { scores: r.scores, masks: Int8Array.from(atob(r.masks), (x) => x.charCodeAt(0)) }; };
/* one of the small networks: bytes go in, floats come out: { name: Float32Array }. "fill" answers with bytes */
const bytes = (s) => Uint8Array.from(atob(s), (x) => x.charCodeAt(0));
export const net = async (name, input) => {
  const r = phone ? JSON.parse(await call('net', name, await base64(new Blob([input])))) : await post('/net/' + name, input), out = {};
  for (const k in r) { const b = bytes(r[k]); out[k] = name === 'fill' ? b : new Float32Array(b.buffer); }
  return out;
};
/* new versions of the app, see Updater.java. In a browser only the tests have some */
export const releases = async () => (phone ? call('releases') : (await fetch('/update/releases')).text());
export const getUpdate = (url, sha, size) => (phone ? call('getUpdate', url, sha, size) : post('/update/get', JSON.stringify([url, sha, size])));
export const stopUpdate = () => { if (phone) phone.stopUpdate(); };
export const installUpdate = (sha) => (phone ? call('installUpdate', sha) : post('/update/install', sha));
