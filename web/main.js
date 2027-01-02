import { C64 } from './c64.js';
import { boot } from './boot.js';
import { tap } from './tap.js';

const $ = id => document.getElementById(id);
const want = new URLSearchParams(location.search).get('lang');
// navigator.languages is the Accept-Language list of the browser, best language first
const lang = [want, ...navigator.languages].map(l => l?.slice(0, 2).toLowerCase()).find(l => l === 'de' || l === 'en') ?? 'en';
const T = {
  de: {other: 'English', lic: 'Lizenzen', on: 'Ton aus', off: 'Ton an', hint: 'Klicke oder tippe auf die gelben Buchstaben im Bild, oder drücke die Taste. Auf der Karte: Klick bewegt den Cursor, zweiter Klick wählt. Deine besten Ergebnisse bleiben in diesem Browser.', err: 'Das Spiel konnte nicht geladen werden. Bitte lade die Seite neu.'},
  en: {other: 'Deutsch', lic: 'Licenses', on: 'Sound off', off: 'Sound on', hint: 'Click or tap the yellow letters in the picture, or press the key. On the map: a click moves the cursor, a second click selects. Your best results stay in this browser.', err: 'The game could not be loaded. Please reload the page.'},
}[lang];
const START = {de: 'Drücke eine Taste oder tippe auf das Bild.', en: 'Press a key or tap the picture to start.'}[lang];
document.documentElement.lang = lang;
$('lang').textContent = T.other; $('lang').href = '?lang=' + (lang === 'de' ? 'en' : 'de'); $('lang').lang = lang === 'de' ? 'en' : 'de';
$('lic').textContent = T.lic;
$('hint').textContent = START;

const get = async f => { const r = await fetch(f); if (!r.ok) throw new Error(f); return new Uint8Array(await r.arrayBuffer()); };
const slot = name => 'taskforce64.' + lang + '.' + name;
const files = {
  load(name) {
    if (/^(p\d\d|m\d)$/.test(name)) return get('pics/' + name + '.pic');
    const s = localStorage.getItem(slot(name));
    return s ? Uint8Array.from(atob(s), c => c.charCodeAt(0)) : null;
  },
  save(name, bytes) {
    try { localStorage.setItem(slot(name), btoa(String.fromCharCode(...bytes))); return true; } catch { return false; }
  },
};

// ---- sound: browsers allow it only after a key or a click ----
let audio, sid, sound = true;
async function startAudio() {
  if (audio) { if (sound && audio.state !== 'running') audio.resume(); return; }
  audio = new AudioContext();
  try {
    await audio.audioWorklet.addModule('sid.js');
    sid = new AudioWorkletNode(audio, 'sid', {outputChannelCount: [1]});
    sid.connect(audio.destination);
    if (c64) sid.port.postMessage(Array.from(c64.io.subarray(0x400, 0x419)).flatMap((v, i) => [i, v]));
  } catch (e) { console.warn('no sound', e); }
}
$('sound').textContent = T.on;
$('sound').onclick = () => {
  sound = !sound; $('sound').textContent = sound ? T.on : T.off;
  if (!sound) audio?.suspend(); else startAudio();
};

// ---- keyboard ----
let c64, skipped = false;
const KEYS = {Enter: 13, Backspace: 20, Delete: 20, Escape: 32, ArrowUp: 0x91, ArrowDown: 0x11, ArrowLeft: 0x9D, ArrowRight: 0x1D};
const press = k => { if (c64.keys.length < 60) c64.keys.push(k); };
addEventListener('keydown', e => {
  if (e.ctrlKey || e.metaKey || e.altKey) return;
  const k = KEYS[e.key] ?? (/^[ -Za-z]$/.test(e.key) ? e.key.toUpperCase().charCodeAt(0) : 0);
  if (!k || e.target.closest?.('a,button') && (e.key === 'Enter' || e.key === ' ')) return;
  e.preventDefault();
  if (!c64) { skipped = true; startAudio(); return; }        // start screen: any key goes on
  press(k); startAudio();
});

// ---- mouse and touch: the game writes its keys in yellow ----
$('screen').onclick = e => {
  startAudio();
  if (!c64) { skipped = true; return; }
  const box = $('screen').getBoundingClientRect();
  tap(c64, Math.min(39, (e.clientX - box.left) / box.width * 40 | 0), Math.min(24, (e.clientY - box.top) / box.height * 25 | 0));
};

// ---- run ----
const canvas = $('screen').getContext('2d'), img = canvas.createImageData(320, 200), pix = new Uint32Array(img.data.buffer);
let t0 = 0;
function loop(t) {
  if (t - t0 > 200) t0 = t - 20;                // the tab was asleep: do not catch up
  let n = 0;
  try {
    while (t - t0 >= 20) {
      c64.frame(); t0 += 20; n++;
      if (sid) sid.port.postMessage(c64.sid);
      c64.sid = [];
    }
  } catch (e) { console.error(e); $('hint').textContent = T.err; return; }
  if (n) { pix.set(c64.fb); canvas.putImageData(img, 0, 0); }
  requestAnimationFrame(loop);
}
try {
  const [prg, font] = await Promise.all([get(lang + '.prg'), get('font.bin')]);
  document.documentElement.classList.add('boot');
  await boot(font, pix, () => canvas.putImageData(img, 0, 0), () => skipped, () => navigator.userActivation?.hasBeenActive);
  $('hint').textContent = T.hint;
  document.documentElement.classList.remove('boot');
  c64 = new C64(prg, font, files, Math.random() * 65536 | 0);
  requestAnimationFrame(t => { t0 = t; loop(t); });
} catch (e) { console.error(e); $('hint').textContent = T.err; }
