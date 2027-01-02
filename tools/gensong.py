#!/usr/bin/env python3
"""The title music: the score stands here. Writes src/song.s, the player is src/music.s.
python3 tools/gensong.py
A score is a list of NAME:LENGTH, the length in sixteenths. '-' is a rest, '!' lights the sonar,
'@name' takes another instrument. 6 frames per sixteenth = 125 beats per minute."""
import os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEMPO = 6
STEP = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}
def note(s):                                     # C0 = 0, one step per half tone
    n = STEP[s[0]]; s = s[1:]
    if s[0] in '#b': n += 1 if s[0] == '#' else -1; s = s[1:]
    return n+12*int(s)

# sound programs, one row per frame: (wave + gate, note). A number is relative to the note,
# a name is that fixed note (drums). ('loop', row) goes back.
P, S, T, N = 0x41, 0x21, 0x11, 0x81
MIN = [(P, 0), (P, 0), (P, 3), (P, 3), (P, 7), (P, 7)]
MAJ = [(P, 0), (P, 0), (P, 4), (P, 4), (P, 7), (P, 7)]
SNARE = [(N, 'A6'), (P, 'A3'), (N, 'F6'), (N, 'C6'), (N, 'A6')]
HAT = [(N, 'B7')]
def arp(start, chord): return start+chord+[('loop', len(start))]
# name: attack/decay, sustain/release, pulse width (x 256), pulse speed, vibrato, program
INS = {
 'lead':  (0x19, 0xA8, 4, 3, 1, [(S, 0), (P, 0), ('loop', 1)]),
 'brass': (0x29, 0x98, 2, 5, 1, [(P, 12), (S, 0), ('loop', 1)]),
 'pluck': (0x0A, 0x00, 1, 7, 0, [(P, 0), ('loop', 0)]),
 'bass':  (0x0A, 0x30, 4, 2, 0, [(S, 12), (P, 0), ('loop', 1)]),
 'kick':  (0x0B, 0x40, 4, 2, 0, [(N, 'C6'), (P, 'A3'), (P, 'D3'), (P, 'A2'), (P, 0), ('loop', 4)]),
 'drone': (0xAA, 0xA9, 3, 1, 0, [(P, 0), ('loop', 0)]),
 'ping':  (0x0B, 0x0A, 4, 0, 0, [(T, 12), (T, 0), ('loop', 1)]),
 'min':   (0x08, 0x40, 3, 4, 0, arp([], MIN)),
 'maj':   (0x08, 0x40, 3, 4, 0, arp([], MAJ)),
 'smin':  (0x09, 0x40, 3, 4, 0, arp(SNARE, MIN)),
 'smaj':  (0x09, 0x40, 3, 4, 0, arp(SNARE, MAJ)),
 'hat':   (0x03, 0x00, 3, 0, 0, arp(HAT, HAT)),
 'snare': (0x09, 0x00, 3, 0, 0, arp(SNARE, [(N, 'C7')])),
}
PAT = {
 'rest': '-:16',
 # bass, on D; other chords are this, moved
 'deep': '@drone D2:16',
 'run':  '@kick D2:2 @bass D2:1 D2:1 D3:2 D2:2 @kick D2:2 @bass D2:1 D2:1 D3:2 A2:2',
 'push': '@kick D2:2 @bass D2:1 D2:1 @kick D2:2 @bass D3:2 @kick D2:2 @bass D2:2 @kick D2:1 D2:1 D2:1 D2:1',
 # chords and drums
 'sonar': '! @ping A5:16',
 'sonar2': '! @ping A5:8 @hat A5:2 A5:2 A5:2 A5:2',
 'roll': '@hat A5:4 @snare A5:4 @hat A5:4 @snare A5:2 A5:1 A5:1',
 'min':  '@min D4:2 D4:2 @smin D4:4 @min D4:2 D4:2 @smin D4:2 @hat A5:2',
 'maj':  '@maj D4:2 D4:2 @smaj D4:4 @maj D4:2 D4:2 @smaj D4:2 @hat A5:2',
 'pmin': '! @ping A5:4 @smin D4:4 @min D4:2 D4:2 @smin D4:2 @hat A5:2',
 'pmaj': '! @ping A5:4 @smaj D4:4 @maj D4:2 D4:2 @smaj D4:2 @hat A5:2',
 'fill': '@maj D4:2 D4:2 @smaj D4:2 D4:2 @smaj D4:2 D4:2 @snare A5:1 A5:1 A5:1 A5:1',
 # melody
 'far':  '@pluck D4:2 A4:2 D5:2 F5:2 E5:2 D5:2 A4:2 F4:2',
 'far2': '@pluck D4:2 A4:2 D5:2 G5:2 F5:2 D5:2 Bb4:2 G4:2',
 'hero': 'D5:6 A4:2 D5:4 E5:4  F5:6 E5:2 D5:8  E5:6 C5:2 E5:4 G5:4  A5:12 G5:2 F5:2 '
         'Bb5:6 A5:2 G5:4 D5:4  F5:6 E5:2 D5:4 A4:4',
 'ask':  'C#5:4 E5:4 A5:4 G5:4  E5:12 A4:4',
 'home': 'E5:6 F5:2 E5:4 C#5:4  D5:14 -:2',
 'lift': 'D5:4 F5:4 Bb5:8  G5:6 A5:2 G5:4 E5:4  A5:6 G5:2 F5:4 C5:4  F5:12 E5:2 D5:2 '
         'Bb5:6 A5:2 G5:4 Bb5:4  A5:6 G5:2 E5:4 C#5:4  D5:6 E5:2 F5:4 A5:4  A5:8 E5:8',
}
Dm, Bb, C, Gm, A, F = 0, -4, -2, 5, -5, 3
VERSE = [Dm, Bb, C, Dm, Gm, Dm, A, A]; VERSE2 = VERSE[:7]+[Dm]; LIFT = [Bb, C, F, Dm, Gm, A, Dm, A]
def bass(ch): return [x for i, c in enumerate(ch) for x in (c, 'push' if i == 7 else 'run')]
def chords(ch):
    o = []
    for i, c in enumerate(ch):
        m = 'min' if c in (Dm, Gm) else 'maj'
        if i == 7 and m == 'maj': m = 'fill'
        elif i % 4 == 0: m = 'p'+m
        o += [c, m]
    return o
# one list per voice: a number moves the next patterns by half tones, '@name' sets the instrument
SONG = [
 [0, 'rest', 'rest', 'far', 'far2', 'far', 'far2', 'far', 'far2', '@lead', 'hero', 'ask', 'hero', 'home', '@brass', 'lift',
  '@lead', 'hero', 'home'],
 [0, 'deep', 'deep', 'deep', -4, 'deep', *bass([Dm, Gm, Dm, A]), *bass(VERSE), *bass(VERSE2), *bass(LIFT), *bass(VERSE2)],
 [0, 'sonar', 'sonar', 'sonar2', 'sonar2', 'roll', 'roll', 'sonar2', 'roll', *chords(VERSE), *chords(VERSE2), *chords(LIFT), *chords(VERSE2)],
]
LOOPBAR = 4                                      # the long tones at the start play only once

# ---- to bytes ----
names = list(INS); pn = list(PAT); data = {}; bars = {}
for p, s in PAT.items():
    b = []; d = None; tot = 0
    for w in s.split():
        if w == '!': b.append(0x62)
        elif w[0] == '@': b.append(0xA0+names.index(w[1:]))
        else:
            n, l = w.split(':'); l = int(l); tot += l
            if l != d: b.append(0x80+l); d = l
            b.append(0x60 if n == '-' else note(n))
    assert tot % 16 == 0, (p, tot)
    data[p] = b+[0xFF]; bars[p] = tot//16
orders = []; total = []
for v in SONG:
    b = []; bar = 0; loop = None; move = 0; ins = None
    for x in v:
        if bar == LOOPBAR and loop is None:
            loop = len(b)
            if not isinstance(x, int): b.append(0xA0+move)
        if isinstance(x, int): b.append(0xA0+x); move = x
        elif x[0] == '@': b.append(0xC0+names.index(x[1:]))
        else: b.append(pn.index(x)); bar += bars[x]
    orders.append(b+[0xFF, loop]); total.append(bar)
assert len(set(total)) == 1, total
wt = []; start = []
for n in names:
    prog = INS[n][5]; s = len(wt)//2; start.append(s)
    for w, x in prog:
        wt += [0, s+x] if w == 'loop' else [w, x if isinstance(x, int) else 0x80+note(x)]
freq = [min(65535, round(440*2**((i-57)/12)*16777216/985248)) for i in range(96)]
out = ['; made by tools/gensong.py: do not change it here', '        .segment "RODATA"', 'TEMPO = %d' % TEMPO]
def db(label, b):
    out.append(label+':')
    for i in range(0, len(b), 16): out.append('        .byte '+','.join('$%02X' % (x & 255) for x in b[i:i+16]))
db('freqlo', [f & 255 for f in freq]); db('freqhi', [f >> 8 for f in freq])
for i, k in enumerate(('i_ad', 'i_sr', 'i_pw', 'i_ps', 'i_vib')): db(k, [INS[n][i] for n in names])
db('i_wt', start); db('wt_wave', wt[::2]); db('wt_note', wt[1::2])
for i, p in enumerate(pn): db('pat%d' % i, data[p])
out.append('patlo:  .byte '+','.join('<pat%d' % i for i in range(len(pn))))
out.append('pathi:  .byte '+','.join('>pat%d' % i for i in range(len(pn))))
db('orders', sum(orders, []))
db('o_start', [0, len(orders[0]), len(orders[0])+len(orders[1])])
open(ROOT+'/src/song.s', 'w').write('\n'.join(out)+'\n')
print('song ok: %d bars, %.0f seconds, %d bytes' % (total[0], total[0]*16*TEMPO/50, 192+5*len(names)+len(start)+len(wt)+sum(map(len, data.values()))+2*len(pn)+sum(map(len, orders))+3))
