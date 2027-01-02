// The C64 start screen, typed LOAD and RUN: 5 seconds, only for the mood.
// Then it waits for a key or a click: before that, browsers do not allow the title music.
import { RGBA } from './c64.js';
const LOAD = 'LOAD"TASK FORCE 64",8,1', END = 5000;
const typed = (text, t, from, each) => text.slice(0, Math.max(0, Math.floor((t - from) / each)));

function rows(t) {                              // what stands on the screen after t ms
  const r = ['', '    **** COMMODORE 64 BASIC V2 ****', '', ' 64K RAM SYSTEM  38911 BASIC BYTES FREE', '', 'READY.', typed(LOAD, t, 900, 60)];
  if (t < 2250) return r;
  r.push('', 'SEARCHING FOR TASK FORCE 64');
  if (t > 2900) r.push('LOADING');
  if (t > 4200) r.push('READY.', typed('RUN', t, 4400, 110));
  return r;
}

// draw() shows one picture. Ends when skip() is true, or after 5 seconds when ready() is true.
export function boot(font, fb, draw, skip, ready) {
  const blue = RGBA[6], light = RGBA[14];
  return new Promise(done => {
    let t0;
    requestAnimationFrame(function step(now) {
      const t = now - (t0 ??= now);
      if (skip() || t >= END && ready()) return done();
      const text = rows(t), waits = t < 2250 || t > 4200;   // no cursor while the disk works
      fb.fill(blue);
      const put = (code, x, y) => {
        for (let l = 0; l < 8; l++) for (let b = 0; b < 8; b++)
          if (font[code * 8 + l] & 128 >> b) fb[(y * 8 + l) * 320 + x * 8 + b] = light;
      };
      text.forEach((s, y) => [...s].forEach((c, x) => { const k = c.charCodeAt(0); put(k > 64 ? k - 64 : k, x, y); }));
      if (waits && t % 660 < 330) put(160, text.at(-1).length, text.length - 1);
      draw();
      requestAnimationFrame(step);
    });
  });
}
