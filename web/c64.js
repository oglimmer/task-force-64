// A very small C64: 6510 processor, text, picture and sprite part of the VIC, and a stand-in
// for the few KERNAL calls that Task Force 64 uses. No Commodore ROMs inside.
// It runs in the browser and in Node (tests). It knows nothing about the page.

const PAL = [[0,0,0],[255,255,255],[175,60,88],[126,243,214],[170,64,245],[98,213,50],[44,61,236],[255,255,70],
  [183,99,30],[119,83,0],[238,123,149],[98,98,98],[148,148,148],[183,255,134],[115,133,255],[205,205,205]];
export const RGBA = Uint32Array.from(PAL, ([r, g, b]) => (255 << 24 | b << 16 | g << 8 | r) >>> 0);

// opcode table: "name mode cycles", official opcodes only
const OPS = {};
const def = (name, list) => list.split(' ').forEach(x => {
  const [op, mode, cyc] = x.split(':'); OPS[parseInt(op, 16)] = [name, mode, +cyc];
});
const alu = (n, b) => def(n, [[9,'imm',2],[5,'zp',3],[0x15,'zpx',4],[0xD,'abs',4],[0x1D,'abx',4],[0x19,'aby',4],[1,'izx',6],[0x11,'izy',5]]
  .map(([o, m, c]) => (b + o).toString(16) + ':' + m + ':' + c).join(' '));
alu('ORA', 0); alu('AND', 0x20); alu('EOR', 0x40); alu('ADC', 0x60); alu('LDA', 0xA0); alu('CMP', 0xC0); alu('SBC', 0xE0);
def('STA', '85:zp:3 95:zpx:4 8D:abs:4 9D:abx:5 99:aby:5 81:izx:6 91:izy:6');
def('LDX', 'A2:imm:2 A6:zp:3 B6:zpy:4 AE:abs:4 BE:aby:4'); def('LDY', 'A0:imm:2 A4:zp:3 B4:zpx:4 AC:abs:4 BC:abx:4');
def('STX', '86:zp:3 96:zpy:4 8E:abs:4'); def('STY', '84:zp:3 94:zpx:4 8C:abs:4');
def('CPX', 'E0:imm:2 E4:zp:3 EC:abs:4'); def('CPY', 'C0:imm:2 C4:zp:3 CC:abs:4'); def('BIT', '24:zp:3 2C:abs:4');
def('ASL', '0A:acc:2 06:zp:5 16:zpx:6 0E:abs:6 1E:abx:7'); def('LSR', '4A:acc:2 46:zp:5 56:zpx:6 4E:abs:6 5E:abx:7');
def('ROL', '2A:acc:2 26:zp:5 36:zpx:6 2E:abs:6 3E:abx:7'); def('ROR', '6A:acc:2 66:zp:5 76:zpx:6 6E:abs:6 7E:abx:7');
def('INC', 'E6:zp:5 F6:zpx:6 EE:abs:6 FE:abx:7'); def('DEC', 'C6:zp:5 D6:zpx:6 CE:abs:6 DE:abx:7');
def('JMP', '4C:abs:3 6C:ind:5'); def('JSR', '20:abs:6');
Object.entries({RTS:'60 6', RTI:'40 6', PHA:'48 3', PLA:'68 4', PHP:'08 3', PLP:'28 4', TAX:'AA 2', TXA:'8A 2', TAY:'A8 2', TYA:'98 2',
  TSX:'BA 2', TXS:'9A 2', INX:'E8 2', DEX:'CA 2', INY:'C8 2', DEY:'88 2', CLC:'18 2', SEC:'38 2', CLI:'58 2', SEI:'78 2',
  CLV:'B8 2', CLD:'D8 2', SED:'F8 2', NOP:'EA 2'}).forEach(([n, v]) => { const [o, c] = v.split(' '); def(n, o + ':imp:' + c); });
Object.entries({BPL:'10', BMI:'30', BVC:'50', BVS:'70', BCC:'90', BCS:'B0', BNE:'D0', BEQ:'F0'}).forEach(([n, o]) => def(n, o + ':rel:2'));

export class C64 {
  // files.load(name) -> Promise of bytes or null; files.save(name, bytes) -> true when it worked
  constructor(prg, font, files, seed = 0) {
    this.ram = new Uint8Array(65536); this.io = new Uint8Array(4096); this.font = font; this.files = files;
    this.fb = new Uint32Array(320 * 200);
    this.keys = []; this.sid = [];            // sid: [register, value, ...] since the last frame
    this.a = this.x = this.y = 0; this.sp = 0xF6; this.n = this.v = this.z = this.c = this.i = 0;
    this.line = 0; this.left = 0; this.waiting = false; this.name = ''; this.sa = 0; this.status = '';
    const r = this.ram, at = prg[0] | prg[1] << 8;
    r.set(prg.subarray(2), at);
    r[0] = 0x2F; r[1] = 0x37; r[0x314] = 0x31; r[0x315] = 0xEA; r[0xA2] = seed & 255; r[0xA1] = seed >> 8 & 255;
    this.io[0xD00] = 3; this.io[0x11] = 0x1B; this.io[0x18] = 0x15;
    // BASIC line "SYS nnnn"
    let p = at; while (r[p] !== 0x9E) p++;
    this.pc = parseInt(String.fromCharCode(...r.subarray(p + 1, p + 7)), 10);
  }

  rd(a) {
    if (a < 0xD000 || a > 0xDFFF) return this.ram[a];
    const p = this.ram[1];
    if (!(p & 3)) return this.ram[a];
    if (!(p & 4)) return this.font[a & 4095];
    const o = a & 4095;
    if (o === 0x12) return this.line & 255;
    if (o === 0x11) return this.io[o] & 127 | (this.line >> 8) << 7;
    if (o === 0xC0D) return 0;
    return this.io[o];
  }
  wr(a, v) {
    if (a >= 0xD000 && a < 0xE000 && (this.ram[1] & 3) && (this.ram[1] & 4)) {
      const o = a & 4095;
      if (o === 0x19) { this.io[o] &= ~v; return; }
      if (o >= 0x400 && o < 0x419) this.sid.push(o - 0x400, v);
      this.io[o] = v;
      return;
    }
    this.ram[a] = v;
  }
  push(v) { this.ram[256 + this.sp] = v; this.sp = this.sp - 1 & 255; }
  pop() { this.sp = this.sp + 1 & 255; return this.ram[256 + this.sp]; }
  flags(b) { return this.n | this.v << 6 | 32 | b << 4 | this.i << 2 | this.z << 1 | this.c; }
  setflags(p) { this.n = p & 128; this.v = p >> 6 & 1; this.i = p >> 2 & 1; this.z = p >> 1 & 1; this.c = p & 1; }
  nz(v) { this.n = v & 128; this.z = v ? 0 : 1; return v; }
  rts() { this.pc = (this.pop() | this.pop() << 8) + 1 & 65535; }

  kernal() {
    const r = this.ram; let ch;
    switch (this.pc) {
      case 0xEA31: if (!(r[0xA2] = r[0xA2] + 1 & 255)) r[0xA1]++;            // clock, then:
      // falls through
      case 0xEA81: this.y = this.pop(); this.x = this.pop(); this.a = this.pop();
        this.setflags(this.pop()); this.pc = this.pop() | this.pop() << 8; return;
      case 0xFFBA: this.sa = this.y; break;                                    // SETLFS
      case 0xFFBD: this.name = String.fromCharCode(...r.subarray(this.x | this.y << 8, (this.x | this.y << 8) + this.a)).toLowerCase(); break;
      case 0xFFC0: this.status = '00, OK,00,00\r'; this.c = 0; break;         // OPEN (error channel only)
      case 0xFFC3: case 0xFFC6: case 0xFFC9: this.c = 0; break;               // CLOSE, CHKIN, CHKOUT
      case 0xFFCC: case 0xFFD2: break;                                         // CLRCHN, BSOUT
      case 0xFFB7: this.nz(this.a = this.status ? 0 : 64); break;             // READST
      case 0xFFCF: ch = this.status.charCodeAt(0) || 13; this.status = this.status.slice(1); this.nz(this.a = ch); this.c = 0; break;
      case 0xFFE4: this.nz(this.a = this.keys.length ? this.keys.shift() : 0); break;   // GETIN
      case 0xFFD5: {                                                           // LOAD
        const to = this.x | this.y << 8, sa = this.sa;
        this.waiting = true;
        Promise.resolve(this.files.load(this.name)).catch(() => null).then(d => {
          if (d && d.length > 2) {
            const at = sa ? d[0] | d[1] << 8 : to, end = at + d.length - 2;
            r.set(d.subarray(2), at);
            this.x = end & 255; this.y = end >> 8; this.c = 0; this.a = 0;
          } else { this.c = 1; this.a = 4; }                                   // file not found
          this.waiting = false;
        });
        break;
      }
      case 0xFFD8: {                                                           // SAVE
        const at = r[this.a] | r[this.a + 1] << 8, d = new Uint8Array((this.x | this.y << 8) - at + 2);
        d[0] = at; d[1] = at >> 8; d.set(r.subarray(at, at + d.length - 2), 2);
        this.c = this.files.save(this.name, d) ? 0 : 1; this.a = this.c ? 5 : 0;
        break;
      }
      default: throw new Error('KERNAL call not known: $' + this.pc.toString(16));
    }
    this.rts();
  }

  // one instruction, returns cycles
  step() {
    if (this.pc >= 0xE000 && this.ram[1] & 2) { this.kernal(); return 20; }
    const r = this.ram, op = OPS[r[this.pc]];
    if (!op) throw new Error('bad opcode ' + r[this.pc].toString(16) + ' at $' + this.pc.toString(16));
    let pc = this.pc + 1, e = 0, t, cyc = op[2];
    switch (op[1]) {
      case 'imm': e = pc++; break;
      case 'zp': e = r[pc++]; break;
      case 'zpx': e = r[pc++] + this.x & 255; break;
      case 'zpy': e = r[pc++] + this.y & 255; break;
      case 'abs': e = r[pc] | r[pc + 1] << 8; pc += 2; break;
      case 'abx': e = (r[pc] | r[pc + 1] << 8) + this.x & 65535; pc += 2; break;
      case 'aby': e = (r[pc] | r[pc + 1] << 8) + this.y & 65535; pc += 2; break;
      case 'ind': t = r[pc] | r[pc + 1] << 8; e = r[t] | r[t & 0xFF00 | t + 1 & 255] << 8; pc += 2; break;
      case 'izx': t = r[pc++] + this.x & 255; e = r[t] | r[t + 1 & 255] << 8; break;
      case 'izy': t = r[pc++]; e = (r[t] | r[t + 1 & 255] << 8) + this.y & 65535; break;
      case 'rel': t = r[pc++]; e = pc + (t < 128 ? t : t - 256) & 65535; break;
    }
    this.pc = pc;
    const acc = op[1] === 'acc';
    switch (op[0]) {
      case 'LDA': this.nz(this.a = this.rd(e)); break;
      case 'LDX': this.nz(this.x = this.rd(e)); break;
      case 'LDY': this.nz(this.y = this.rd(e)); break;
      case 'STA': this.wr(e, this.a); break;
      case 'STX': this.wr(e, this.x); break;
      case 'STY': this.wr(e, this.y); break;
      case 'ORA': this.nz(this.a |= this.rd(e)); break;
      case 'AND': this.nz(this.a &= this.rd(e)); break;
      case 'EOR': this.nz(this.a ^= this.rd(e)); break;
      case 'ADC': this.add(this.rd(e)); break;
      case 'SBC': this.add(this.rd(e) ^ 255); break;
      case 'CMP': this.cmp(this.a, this.rd(e)); break;
      case 'CPX': this.cmp(this.x, this.rd(e)); break;
      case 'CPY': this.cmp(this.y, this.rd(e)); break;
      case 'BIT': t = this.rd(e); this.n = t & 128; this.v = t >> 6 & 1; this.z = t & this.a ? 0 : 1; break;
      case 'ASL': case 'LSR': case 'ROL': case 'ROR': {
        t = acc ? this.a : this.rd(e);
        const c = this.c;
        if (op[0] === 'ASL' || op[0] === 'ROL') { this.c = t >> 7; t = t << 1 & 255 | (op[0] === 'ROL' ? c : 0); }
        else { this.c = t & 1; t = t >> 1 | (op[0] === 'ROR' ? c << 7 : 0); }
        this.nz(t); if (acc) this.a = t; else this.wr(e, t);
        break;
      }
      case 'INC': this.wr(e, this.nz(this.rd(e) + 1 & 255)); break;
      case 'DEC': this.wr(e, this.nz(this.rd(e) - 1 & 255)); break;
      case 'JMP': this.pc = e; break;
      case 'JSR': this.push(pc - 1 >> 8); this.push(pc - 1 & 255); this.pc = e; break;
      case 'RTS': this.rts(); break;
      case 'RTI': this.setflags(this.pop()); this.pc = this.pop() | this.pop() << 8; break;
      case 'PHA': this.push(this.a); break;
      case 'PLA': this.nz(this.a = this.pop()); break;
      case 'PHP': this.push(this.flags(1)); break;
      case 'PLP': this.setflags(this.pop()); break;
      case 'TAX': this.nz(this.x = this.a); break;
      case 'TXA': this.nz(this.a = this.x); break;
      case 'TAY': this.nz(this.y = this.a); break;
      case 'TYA': this.nz(this.a = this.y); break;
      case 'TSX': this.nz(this.x = this.sp); break;
      case 'TXS': this.sp = this.x; break;
      case 'INX': this.nz(this.x = this.x + 1 & 255); break;
      case 'DEX': this.nz(this.x = this.x - 1 & 255); break;
      case 'INY': this.nz(this.y = this.y + 1 & 255); break;
      case 'DEY': this.nz(this.y = this.y - 1 & 255); break;
      case 'CLC': this.c = 0; break; case 'SEC': this.c = 1; break;
      case 'CLI': this.i = 0; break; case 'SEI': this.i = 1; break;
      case 'CLV': this.v = 0; break; case 'CLD': case 'NOP': break;
      case 'SED': throw new Error('decimal mode is not built in');
      default:                                                                 // branches
        if (op[0] === 'BPL' ? !this.n : op[0] === 'BMI' ? this.n : op[0] === 'BVC' ? !this.v : op[0] === 'BVS' ? this.v
          : op[0] === 'BCC' ? !this.c : op[0] === 'BCS' ? this.c : op[0] === 'BNE' ? !this.z : this.z) { this.pc = e; cyc++; }
    }
    return cyc;
  }
  add(m) { const s = this.a + m + this.c; this.v = (this.a ^ s) & (m ^ s) & 128 ? 1 : 0; this.c = s >> 8; this.nz(this.a = s & 255); }
  cmp(a, m) { this.c = a >= m ? 1 : 0; this.nz(a - m & 255); }

  // 1/50 second
  frame() {
    const io = this.io;
    for (let l = 0; l < 312; l++) {
      this.line = l;
      if (l === (io[0x12] | (io[0x11] & 128) << 1)) io[0x19] |= 1;
      // the left border comes first: the game changes the picture mode there
      this.run(16);
      if (l >= 51 && l < 251) this.draw(l - 51);
      this.run(47);
    }
  }

  run(cycles) {
    const io = this.io;
    if (this.waiting) return;
    this.left += cycles;
    while (this.left > 0 && !this.waiting) {
      if (!this.i && io[0x19] & io[0x1A] & 1) {
        this.push(this.pc >> 8); this.push(this.pc & 255); this.push(this.flags(0));
        this.push(this.a); this.push(this.x); this.push(this.y); this.i = 1;
        this.pc = this.ram[0x314] | this.ram[0x315] << 8;
        this.left -= 36;
      }
      this.left -= this.step();
    }
  }

  draw(y) {
    const io = this.io, r = this.ram, fb = this.fb, bank = (3 - (io[0xD00] & 3)) * 16384;
    const scr = bank + (io[0x18] >> 4) * 1024, row = y >> 3, bg = RGBA[io[0x21] & 15];
    let o = y * 320;
    if (io[0x11] & 32) {                                                       // multicolour picture
      const bmp = bank + (io[0x18] & 8) * 1024;
      for (let c = 0; c < 40; c++) {
        const i = row * 40 + c, s = r[scr + i], b = r[bmp + i * 8 + (y & 7)];
        const pal = [bg, RGBA[s >> 4], RGBA[s & 15], RGBA[io[0x800 + i] & 15]];
        for (let k = 6; k >= 0; k -= 2) { const p = pal[b >> k & 3]; fb[o++] = p; fb[o++] = p; }
      }
    } else {                                                                   // text
      const off = (io[0x18] & 14) * 1024, rom = !(bank & 16384) && (off & 0x3000) === 0x1000;
      const chars = rom ? this.font : r, base = rom ? off & 0x800 : bank + off;
      for (let c = 0; c < 40; c++) {
        const i = row * 40 + c, b = chars[base + r[scr + i] * 8 + (y & 7)], col = io[0x800 + i] & 15, fg = RGBA[col];
        if (io[0x16] & 16 && col & 8) {                                        // multicolour letters: the sea map
          const pal = [bg, RGBA[io[0x22] & 15], RGBA[io[0x23] & 15], RGBA[col & 7]];
          for (let k = 6; k >= 0; k -= 2) { const p = pal[b >> k & 3]; fb[o++] = p; fb[o++] = p; }
          continue;
        }
        for (let k = 128; k; k >>= 1) fb[o++] = b & k ? fg : bg;
      }
    }
    for (let n = 7; n >= 0; n--) {                                             // one-colour sprites, always in front
      const l = y + 50 - io[n * 2 + 1];
      if (!(io[0x15] >> n & 1) || l < 0 || l > 20) continue;
      const at = bank + r[scr + 0x3F8 + n] * 64 + l * 3, bits = r[at] << 16 | r[at + 1] << 8 | r[at + 2];
      const x = (io[n * 2] | (io[0x10] >> n & 1) << 8) - 24, fg = RGBA[io[0x27 + n] & 15];
      for (let k = 0; k < 24; k++) if (bits >> 23 - k & 1 && x + k >= 0 && x + k < 320) fb[y * 320 + x + k] = fg;
    }
  }
}
