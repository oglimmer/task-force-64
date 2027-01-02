// Three SID voices and the low pass filter (the only one that the game uses). Runs as an AudioWorklet.
const MS = [2, 8, 16, 24, 38, 56, 68, 80, 100, 250, 500, 800, 1000, 3000, 5000, 8000];
class Sid extends AudioWorkletProcessor {
  constructor() {
    super();
    this.r = new Uint8Array(25); this.queue = []; this.count = 0; this.low = this.band = 0;
    this.v = [0, 1, 2].map(() => ({ph: 0, env: 0, st: 0, lfsr: 0x7FFFF8, out: 0}));   // st: 0 release 1 attack 2 decay
    this.port.onmessage = e => { this.queue.push(e.data); while (this.queue.length > 10) this.apply(); };
  }
  apply() {                                     // the register writes of one frame, in order
    const w = this.queue.shift();
    for (let i = 0; i < w.length; i += 2) {
      const reg = w[i], n = reg / 7 | 0;
      if (reg < 21 && reg % 7 === 4) {
        const was = this.r[reg] & 1, now = w[i + 1] & 1;
        if (now && !was) this.v[n].st = 1;
        if (!now) this.v[n].st = 0;
      }
      this.r[reg] = w[i + 1];
    }
  }
  process(_, [out]) {
    const o = out[0], r = this.r, per = 1000 / sampleRate;
    for (let s = 0; s < o.length; s++) {
      if (--this.count <= 0) { this.count += sampleRate / 50; if (this.queue.length) this.apply(); }
      let mix = 0, dull = 0;                    // dull: the voices that go through the filter
      for (let n = 0; n < 3; n++) {
        const v = this.v[n], b = n * 7, ctl = r[b + 4], sus = (r[b + 6] >> 4) / 15;
        if (v.st === 1) { v.env += per / MS[r[b + 5] >> 4]; if (v.env >= 1) { v.env = 1; v.st = 2; } }
        else if (v.env > (v.st ? sus : 0)) {
          v.env -= v.env * per * 5 / (3 * MS[v.st ? r[b + 5] & 15 : r[b + 6] & 15]);
          if (v.env < .0005) v.env = 0;
        }
        const old = v.ph;
        v.ph += (r[b] | r[b + 1] << 8) * 985248 / 16777216 / sampleRate;
        if (ctl & 128) for (let k = (v.ph * 32 | 0) - (old * 32 | 0); k > 0; k--) {
          v.lfsr = (v.lfsr << 1 | (v.lfsr >> 22 ^ v.lfsr >> 17) & 1) & 0x7FFFFF;
          v.out = (v.lfsr >> 14 & 255) / 128 - 1;
        }
        v.ph %= 1;
        let w = 0;
        if (ctl & 128) w = v.out;
        else if (ctl & 64) w = v.ph < ((r[b + 2] | (r[b + 3] & 15) << 8) / 4096) ? 1 : -1;
        else if (ctl & 32) w = v.ph * 2 - 1;
        else if (ctl & 16) w = Math.abs(v.ph * 4 - 2) - 1;
        if (r[24] & 16 && r[23] >> n & 1) dull += w * v.env; else mix += w * v.env;
      }
      const cut = Math.min(12000, 220 * 2 ** (((r[22] << 3 | r[21] & 7) - 384) / 170));   // like the old 6581 chip
      const f = 2 * Math.sin(Math.PI * Math.min(cut / sampleRate, .15));
      this.low += f * this.band;
      this.band += f * (dull - this.low - (1.4 - (r[23] >> 4) / 15) * this.band);
      mix += this.low;
      o[s] = mix * (r[24] & 15) / 15 * .22;
    }
    for (let c = 1; c < out.length; c++) out[c].set(o);
    return true;
  }
}
registerProcessor('sid', Sid);
