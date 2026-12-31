// A click on the C64 screen becomes key presses. It knows two things about the game:
// keys stand in yellow letters below the picture, and sprite 0 is the map cursor.
const WORDS = {SPACE: 32, LEER: 32, RETURN: 13, DEL: 20};

// the yellow words of one screen row: [{x, end, key}]
function words(c, y) {
  const found = [];
  for (let x = 0; x < 40; x++) {
    let text = '', start = x;
    while (x < 40 && (c.io[0x800 + y * 40 + x] & 15) === 7 && (c.ram[0xC400 + y * 40 + x] & 127) !== 32) {
      const k = c.ram[0xC400 + y * 40 + x++] & 127;
      text += String.fromCharCode(k < 27 ? k + 64 : k);
    }
    text = text.toUpperCase();
    if (text) found.push({x: start, end: x, key: WORDS[text] ?? text.charCodeAt(0)});
  }
  return found;
}

export function tap(c, x, y) {
  const push = (k, n = 1) => { while (n-- > 0) c.keys.push(k); };
  if (y < 16 && c.io[0x15] & 1) {              // map cursor
    const at = (c.io[0] | (c.io[0x10] & 1) << 8) - 17 >> 3, row = c.io[1] - 44 >> 3;
    if (at === x && row === y) return push(13);
    push(x > at ? 0x1D : 0x9D, Math.abs(x - at)); push(y > row ? 0x11 : 0x91, Math.abs(y - row));
    return;
  }
  const all = [];
  for (let r = 10; r < 25; r++) all.push(...words(c, r));
  if (all.length === 1) return push(all[0].key);
  // a long answer can go over two rows: look one row up
  for (const r of [y, y - 1]) {
    if (r < 10) continue;
    const w = words(c, r);
    if (w.length) return push((w.filter(k => k.x <= x).pop() ?? w[0]).key);
  }
}
