// Plays the real C64 program in web/c64.js: first a short tour, then random games.
// node tools/webtest.mjs en|de OUTDIR [FRAMES]     writes a PNG of every new screen
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { deflateSync, crc32 } from 'node:zlib';
import { C64 } from '../web/c64.js';
import { tap } from '../web/tap.js';
const [lang, out, frames = '60000'] = process.argv.slice(2), root = new URL('..', import.meta.url).pathname, disk = {}, loads = [];
mkdirSync(out, {recursive: true});
const c = new C64(new Uint8Array(readFileSync(root + 'build/web/' + lang + '.prg')), new Uint8Array(readFileSync(root + 'web/font.bin')), {
  load: n => (loads.push(n), /^(p\d\d|m\d)$/.test(n) ? new Uint8Array(readFileSync(root + 'build/web/pics/' + n + '.pic')) : disk[n] ?? null),
  save: (n, d) => { disk[n] = d; return true; },
}, 4242);
const run = async n => { while (n--) { c.frame(); c.sid = []; if (c.waiting) await new Promise(r => setTimeout(r)); } };
const text = () => Array.from({length: 25}, (_, y) => [...c.ram.subarray(0xC400 + y * 40, 0xC428 + y * 40)].map(k => (k &= 127, k > 0 && k < 27 ? String.fromCharCode(k + 96) : k >= 32 && k < 91 ? String.fromCharCode(k) : '#')).join(''));
let shots = 0;
function png(name) {
  const fb = Buffer.from(c.fb.buffer), rows = Buffer.concat(Array.from({length: 200}, (_, y) => Buffer.concat([Buffer.from([0]), fb.subarray(y * 1280, y * 1280 + 1280)])));
  const part = (t, d) => { const b = Buffer.concat([Buffer.from(t), d]), l = Buffer.alloc(4), k = Buffer.alloc(4); l.writeUInt32BE(d.length); k.writeUInt32BE(crc32(b)); return Buffer.concat([l, b, k]); };
  const h = Buffer.alloc(13); h.writeUInt32BE(320, 0); h.writeUInt32BE(200, 4); h[8] = 8; h[9] = 6;
  writeFileSync(out + '/' + name + '.png', Buffer.concat([Buffer.from('\x89PNG\r\n\x1a\n', 'latin1'), part('IHDR', h), part('IDAT', deflateSync(rows)), part('IEND', Buffer.alloc(0))])); shots++;
}
const key = async (s, n = 30) => { for (const k of s) c.keys.push(typeof k === 'number' ? k : k.toUpperCase().charCodeAt(0)); await run(n); };
const need = (words, name) => { if (!text().join(' ').toLowerCase().includes(words)) { png('FAIL'); console.log(text().join('\n')); throw new Error(lang + ': no "' + words + '" at ' + name); } };
const L = (e, d) => lang === 'de' ? d : e;
// ---- tour ----
await run(150); need(L('new mission', 'neuer einsatz'), 'title'); png('01-title');
await key('n'); need(L('safe passage', 'sicheres geleit'), 'missions'); png('02-missions');
await key('1'); need('korvia', 'briefing'); png('03-brief1'); await key('2'); await key('2'); png('03-brief2'); await key('2'); await key('3'); png('03-brief3'); await key('2');
await key('1'); await key('1'); await key('d'); need(L('jammers', 'st'), 'equipment'); png('04-equip');
await key([13]); png('05-depart'); await key(' ', 60); need(L('choose your route', 'hle deine route'), 'route'); png('06-route');
await key('2'); png('07-route2'); await key([13], 60); need(L('you have the command', 'das kommando'), 'map'); png('08-map'); need(L('i info', 'i info'), 'menu'); need(' 42h', 'status'); need(L('risk 25', 'lage 25'), 'status 2');
await key('r'); tap(c, 9, 11); await run(60); tap(c, 9, 11); await run(60); tap(c, 20, 7); await run(90); tap(c, 20, 7); await run(60); png('09-plot'); await key(' ');
await key('t'); await key('n'); png('10-attack'); await key(' ');
await key(' ', 100); png('11-run'); await key(' ');
// ---- random games: a click on a random place or a random key, watch for hangs and crashes ----
let seed = +(process.env.SEED ?? (lang === 'de' ? 77 : 5)); const rnd = n => (seed = seed * 1103515245 + 12345 & 0x7fffffff, (seed >> 8) % n);
const seen = new Set(); let ends = 0, same = 0, last = '';
for (let f = 0; f < +frames; f += 12) {
  const t = text(), all = t.join('\n'), mark = t[10].trim();
  if (all === last) { if (++same > 700) { png('FAIL'); throw new Error(lang + ': stands still\n' + all); } } else { same = 0; last = all; }
  { if (/[a-z]{4}/i.test(mark) && !/#/.test(mark.slice(0, 5)) && !/\d/.test(mark) && (process.env.SEED || !seen.has(mark))) { await run(12); if (text()[10].trim() === mark) { const black = () => c.fb.subarray(0, 25600).every(p => p === c.fb[0]);
    if (black()) await run(8);          // the screen changes just now
    if (black() && text()[10].trim() === mark) { png('FAIL'); throw new Error(lang + ': no picture, frame ' + f + ' loads ' + loads.slice(-6) + '\n' + text().join('\n')); } seen.add(mark); png('r-' + mark.toLowerCase().replace(/[^a-z]+/g, '-').slice(0, 30)); } } }
  if (/mission complete|mission failed|auftrag er|auftrag ges/i.test(mark)) ends++;
  if (/RETURN/.test(t[24].toUpperCase()) && !(c.io[0x15] & 1)) c.keys.push(...(rnd(2) ? [68, 13] : [49 + rnd(9)]));
  else if (rnd(3)) c.keys.push(32); else if (rnd(2)) tap(c, rnd(40), rnd(25)); else c.keys.push([13, 32, 49, 50, 51, 52, 82, 84, 76, 83, 69, 67, 70, 73, 78, 20][rnd(16)]);
  if (c.keys.length > 80) c.keys.length = 80;
  await run(12);
}
console.log(lang + ': ok,', shots, 'pictures,', seen.size, 'different scenes, last screens of missions:', ends);
