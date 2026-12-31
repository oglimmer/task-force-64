# /// script
# dependencies = ["pillow", "numpy"]
# ///
"""Makes the three sea maps: art/c64/m1.map .. m3.map and art/preview/map1.png ..
File: load address $E000, 640 tiles, 80 bytes land bits, letters $5B-$FF, 8 sprites."""
import os
import numpy as np
from PIL import Image
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W, H = 160, 128                       # double-wide pixels, like the C64 shows them
# islands: centre x, centre y, half width, half height (in cells of 8 x 8 pixels)
MAPS = {
 1: [(20,-1.5,17,4.6),(20,3.5,4.2,2.6),(10,1,5,2.2),(30,1,5,2.4),(15,10.6,3.4,1.9),(23.5,10.4,3.0,1.9),(31,10.8,2.0,1.2),(39.5,13.5,2.6,3.0),(1,1.5,2.6,2.0)],
 2: [(33,4,4.4,2.6),(38.5,0,4,2.4),(16,7,3.2,2.0),(24,11,2.6,1.5),(10,2,2.8,1.4),(22,1,2.2,1.2),(7,9.5,1.5,1.0),(0,15.5,2.0,1.2)],
 3: [(4,7,3.2,2.8),(1,2,2.0,1.6),(20,4,2.8,1.6),(25,12.3,3.0,1.5),(14,12,1.9,1.2),(31,1,2.2,1.2),(39.5,14.5,2.6,1.8)],
}
SYM = {                               # letters from $5B on
 0x5B: "...X.... ...X.... ..XXX... ..XXX.X. XXXXXXXX .XXXXXX. ........ ........",   # ship
 0x5C: "........ ...XX... ...XX... .XXXXXX. XXXXXXXX .XXXXXX. ........ ........",   # submarine
 0x5D: "........ ..X..... ..XX.... XXXXXX.. .XXXX.X. ....XXXX .....XX. ........",   # gunboats
 0x5E: "..XXXX.. .XX..XX. .....XX. ....XX.. ...XX... ........ ...XX... ........",   # unknown
 0x5F: "XXXXXXXX XXXXX..X XXXX..XX XX...XXX XX..XXXX X....XXX XXXXXXXX XXXXXXXX",   # battery
 0x60: "XXXXXXXX XXX..XXX XXX..XXX X......X X......X XXX..XXX XX....XX XXXXXXXX",   # airfield
 0x61: "XXXXXXXX XX....XX X..XX..X X.XXXX.X X.XXXX.X X..XX..X XX....XX XXXXXXXX",   # target
 0x62: ".X...... .XXXX... .XXXXXX. .XXXX... .X...... .X...... .X...... XXX.....",   # goal flag
 0x63: "........ ........ ........ ...XX... ...XX... ........ ........ ........",   # route dot
 0x64: "...X...X ..X...X. .X...X.. X...X... ...X...X ..X...X. .X...X.. X...X...",   # rain
 0x65: "X......X .X....X. ..X..X.. ........ ........ ..X..X.. .X....X. X......X",   # waypoint
 0x66: ".....X.. .....XX. XXXXXXXX XXXXXXXX .XXXXXX. ..XXXX.. ........ ........",   # enemy carrier
 0x67: ".X..X..X .X..X..X XXXXXXXX X.X.X.XX XXXXXXXX .XXXXXX. ........ ........",   # invasion fleet
 0x68: "X.....X. .X...X.. ..X.X... ...X.... ..X.X... .X...X.. X.....X. ........",   # wreck
}
CARRIER = """
................
........................
.............XX.........
............XXXX........
.............XX.........
...........XXXXX........
...........XXXXX........
XXXXXXXXXXXXXXXXXXXXXXXX
.XXXXXXXXXXXXXXXXXXXXXXX
..XXXXXXXXXXXXXXXXXXXXX.
...XXXXXXXXXXXXXXXXXXX..
....XXXXXXXXXXXXXXXXX..."""
JET = """




......XX
......XXX
...X...XXX
...XX...XXX
...XXXXXXXXXXXXXX
....XXXXXXXXXXXXXXXX
...XXXXXXXXXXXXXX
...XX...XXX
...X...XXX
......XXX
......XX"""
CURSOR = """


XXXXXX......XXXXXX
XXXXXX......XXXXXX
XX..............XX
XX..............XX
XX..............XX
XX..............XX




XX..............XX
XX..............XX
XX..............XX
XX..............XX
XXXXXX......XXXXXX
XXXXXX......XXXXXX"""
BOOM = """

..........X
....X.....X.....X
.....X...XXX...X
......X..XXX..X
.......XXXXXXX
........XXXXX
...XXXXXXXXXXXXXXX
........XXXXX
.......XXXXXXX
......X..XXX..X
.....X...XXX...X
....X.....X.....X
..........X"""
def sprite(t, flip=False):
    rows = [r.ljust(24, '.')[:24] for r in t.split('\n')[1:]]; rows = (rows+['.'*24]*21)[:21]
    if flip: rows = [r[::-1] for r in rows]
    return b''.join(int(''.join('1' if c == 'X' else '0' for c in r), 2).to_bytes(3, 'big') for r in rows)+b'\0'
SPR = [sprite(CURSOR), sprite(CARRIER), sprite(CARRIER, True), sprite(JET), sprite(JET, True), sprite(BOOM), bytes(64), bytes(64)]
def noise(rng, step):
    g = rng.random((H//step+3, W*2//step+3)); y, x = np.mgrid[0:H, 0:W]; y = y/step; x = x*2/step
    j, i = y.astype(int), x.astype(int); fy, fx = y-j, x-i; fy = fy*fy*(3-2*fy); fx = fx*fx*(3-2*fx)
    return (g[j,i]*(1-fx)+g[j,i+1]*fx)*(1-fy)+(g[j+1,i]*(1-fx)+g[j+1,i+1]*fx)*fy-.5
def make(n):
    rng = np.random.default_rng(64+n)
    y, x = np.mgrid[0:H, 0:W]; cx, cy = (x*2+1)/8, (y+.5)/8
    h = np.full((H, W), -9.)
    for a, b, rx, ry in MAPS[n]: h = np.maximum(h, 1-np.hypot((cx-a)/rx, (cy-b)/ry))
    h += noise(rng, 24)*.62+noise(rng, 10)*.34
    hill = noise(rng, 14)
    p = np.zeros((H, W), int)
    p[h > -.16] = 1                                         # shallow water
    p[h > 0] = 2                                            # beach
    p[h > .13] = 3                                          # green land
    p[(h > .34) & (hill > .06) & ((x+y) % 2 == 0)] = 2      # hills
    land = np.array([[(p[r*8:r*8+8, c*4:c*4+4] >= 2).mean() >= .4 for c in range(40)] for r in range(16)])
    cells = [tuple(p[r*8:r*8+8, c*4:c*4+4].ravel()) for r in range(16) for c in range(40)]
    sea = tuple([0]*32); kinds = [sea]+[k for k in dict.fromkeys(cells) if k != sea]
    count = {k: cells.count(k) for k in kinds}; swap = {}
    arr = {k: np.array(k) for k in kinds}
    while len(kinds) > 128:                                 # join tiles that look nearly the same
        A = np.array([arr[k] for k in kinds]); d = (A[:, None]-A[None]) ** 2; d = d.sum(-1).astype(float)
        cnt = np.array([count[k] for k in kinds]); d *= np.minimum(cnt[:, None], cnt[None]); d[np.tril_indices(len(kinds))] = 1e9
        d[0] = 1e9
        i, j = np.unravel_index(d.argmin(), d.shape)
        a, b = (kinds[i], kinds[j]) if cnt[i] >= cnt[j] else (kinds[j], kinds[i])
        swap[b] = a; count[a] += count[b]; kinds.remove(b)
    def final(k):
        while k in swap: k = swap[k]
        return k
    idx = {k: i for i, k in enumerate(kinds)}
    tiles = bytes(0x80+idx[final(k)] for k in cells)
    bits = bytearray(80)
    for r in range(16):
        for c in range(40):
            if land[r, c]: bits[r*5+c//8] |= 128 >> (c & 7)
    chars = bytearray((256-0x5B)*8)
    for code, t in SYM.items(): chars[(code-0x5B)*8:(code-0x5B)*8+8] = bytes(int(l.replace('X', '1').replace('.', '0'), 2) for l in t.split())
    for i, k in enumerate(kinds):
        for r in range(8): q = k[r*4:r*4+4]; chars[(0x80-0x5B+i)*8+r] = q[0]*64+q[1]*16+q[2]*4+q[3]
    data = tiles+bytes(bits)+bytes(chars)+b''.join(SPR)
    open(ROOT+'/art/c64/m%d.map' % n, 'wb').write(b'\x00\xe0'+data)
    pal = np.array([[44,61,236],[115,133,255],[255,255,70],[98,213,50]], 'uint8')
    out = np.array([list(final(k)) for k in cells]).reshape(16, 40, 8, 4).transpose(0, 2, 1, 3).reshape(H, W)
    Image.fromarray(pal[out]).resize((960, 384), 0).save(ROOT+'/art/preview/map%d.png' % n)
    print('map', n, len(data), 'bytes,', len(kinds), 'tiles,', len(swap), 'joined'); print('   '+''.join(str(i % 10) for i in range(40)))
    for r in range(16): print('%2d ' % r+''.join('#' if v else '.' for v in land[r]))
for n in MAPS: make(n)
