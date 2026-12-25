/* generate-stickers.mjs — Makes app/display/gimpeasystickers-data.h from the stickers of
 * the Android version, so that both have the same: node tools/generate-stickers.mjs
 *
 * related: android/web/stickers.js — the drawings
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | stickers | created
 */
import { WEAR, STICK, BALLOONS } from '../android/web/stickers.js';
import { writeFileSync } from 'fs';

const svg = ([[x, y, w, h], ...paths]) => {
  /* lines may go a little over the box */
  const m = Math.max(...paths.map((p) => p[3] || (p[2] && p[2] !== 'none' ? 1 : 0))) / 2 + 1;
  return `<svg xmlns='http://www.w3.org/2000/svg' viewBox='${x - m} ${y - m} ${w + 2 * m} ${h + 2 * m}'>` +
    paths.map(([d, fill, line, width, opacity]) => `<path d='${d}' fill='${fill || 'none'}'` +
      (line && line !== 'none' ? ` stroke='${line}' stroke-width='${width || 1}' stroke-linecap='round' stroke-linejoin='round'` : '') +
      (opacity ? ` opacity='${opacity}'` : '') + '/>').join('') + '</svg>';
};
const text = (s) => s.match(/.{1,70}/g).map((l) => `    "${l.replace(/"/g, '\\"')}"`).join('\n');
const list = (name, from, names) => `static const Sticker ${name}[] =\n{\n` + names.map((n) =>
  `  { NC_("sticker", "${n}"), ${from[n][0][2]}, ${from[n][0][3]},\n${text(svg(from[n]))} }`).join(',\n') + '\n};\n';

writeFileSync(new URL('../app/display/gimpeasystickers-data.h', import.meta.url),
  '/*  Made by tools/generate-stickers.mjs, do not change it here  */\n\n' + [
    list('balloons', STICK, BALLOONS),
    list('stickers', STICK, Object.keys(STICK).filter((n) => !BALLOONS.includes(n))),
    list('props', WEAR, Object.keys(WEAR).filter((n) => !/^(Cat|Dog|Bunny|Freckles|Doll|Beard|Clown)/.test(n)))
  ].join('\n'));
