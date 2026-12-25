/* updates.js — Looks for a newer version of the app, and offers it.
 *
 * exports: auto (the switch), newest(), compare(), looked(), look(), offer(), banner()
 * used_by: app.js
 * related: Updater.java downloads and installs, app/gimp-updater.c is the desktop's
 * rules:   Looks once a day, and says nothing when that does not work. Nobody is
 *          interrupted: the offer is only on the start page.
 *          Releases of the app are called android-v1.2.3, the others are for the desktop.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android updates | created
 */
import { phone, releases, getUpdate, stopUpdate, installUpdate } from './phone.js';
import { save } from './photo.js';

const DAY = 864e5, store = { get: (k) => { try { return localStorage['update-' + k] || ''; } catch (e) { return ''; } }, set: (k, v) => { try { localStorage['update-' + k] = v; } catch (e) {} } };
export const version = () => (phone && phone.version ? phone.version() : window.TEST_VERSION || '0.0.0');
export const auto = { get on() { return store.get('auto') !== 'off'; }, set on(v) { store.set('auto', v ? 'on' : 'off'); } };

/* 0.2.0 is newer than 0.1.9 and than 0.2.0-test */
export function compare(a, b) {
  const [p, q] = [a, b].map((v) => { const [n, ...more] = v.split('-'); return [n.split('.').map(Number), more.join('-')]; });
  for (let i = 0; i < 4; i++) { const d = (p[0][i] || 0) - (q[0][i] || 0); if (d) return Math.sign(d); }
  return p[1] === q[1] ? 0 : !p[1] ? 1 : !q[1] ? -1 : p[1] < q[1] ? -1 : 1;
}
export function newest(list, now) {
  let best = null;
  for (const r of list) {
    const m = /^android-v(\d+(\.\d+){1,3}(-[0-9a-z.-]+)?)$/.exec(r.tag_name || ''), a = (r.assets || []).find((x) => /\.apk$/.test(x.name) && /^sha256:[0-9a-f]{64}$/.test(x.digest || '') && x.state !== 'starter');
    if (m && a && !r.draft && compare(m[1], best ? best.version : now) > 0) best = { version: m[1], url: a.browser_download_url, sha: a.digest.slice(7), size: a.size, notes: r.body || '' };
  }
  return best;
}

/* what is known: found, and how far it is: '' offered, 0 to 100, 'ready' */
export const state = { found: null, step: '' };
let show = () => {};
export const onChange = (f) => { show = f; };
window.phoneProgress = (n) => { if (typeof state.step === 'number') { state.step = n; show(); } };

export async function look(asked) {
  if (typeof state.step === 'number') return state.found;
  if (!asked && (!auto.on || Math.abs(Date.now() - +store.get('time')) < DAY)) {
    /* what was found before is still there, as long as it is newer than this version */
    try { const f = JSON.parse(store.get('found') || 'null'); if (f && auto.on && compare(f.version, version()) > 0 && store.get('skip') !== f.version) { state.found = f; state.step = state.step || (store.get('ready') === f.sha ? 'ready' : ''); } } catch (e) {}
    show(); return state.found;
  }
  let list; try { list = JSON.parse(await releases()); if (!Array.isArray(list)) throw new Error('No list'); } catch (e) { if (asked) throw e; return null; }
  store.set('time', Date.now());
  const f = newest(list, version()); store.set('found', JSON.stringify(f));
  if (!state.found || !f || f.sha !== state.found.sha) state.step = f && store.get('ready') === f.sha ? 'ready' : '';
  state.found = f && (asked || store.get('skip') !== f.version) ? f : null; show();
  return state.found;
}
export const skip = () => { if (state.found) store.set('skip', state.found.version); state.found = null; show(); };
export async function get() {
  const f = state.found; if (!f || typeof state.step === 'number') return;
  state.step = 0; show();
  try { await getUpdate(f.url, f.sha, f.size); state.step = 'ready'; store.set('ready', f.sha); } catch (e) { state.step = ''; throw e; } finally { show(); }
}
export const stop = () => stopUpdate();
/* the app is closed while Android replaces it: what was done to the photo is safe first */
export async function install() { await save(); try { await installUpdate(state.found.sha); } catch (e) { state.step = ''; store.set('ready', ''); show(); throw e; } }
