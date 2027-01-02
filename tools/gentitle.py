# /// script
# dependencies = ["pillow", "numpy"]
# ///
"""Draws the lower part of the title page: the sea below the carrier, the logo, the submarine.
art/c64/title2.pic (rows 10-22) and art/preview/title2.png (with the picture above it).
File: load address $EC80, 4160 bytes bitmap, 520 bytes screen, 260 bytes colour RAM (two cells in one byte).
Pixel value 0 is the face of the letters: src/gfx.s gives it a new colour in each raster line.
Colour RAM 8-12 marks the sonar rings 0-4: src/ui.c lets them light up.
Run: uv run tools/gentitle.py"""
import math, os
import numpy as np
from PIL import Image, ImageDraw
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PAL = np.array([[0, 0, 0], [255, 255, 255], [175, 60, 88], [126, 243, 214], [170, 64, 245], [98, 213, 50], [44, 61, 236], [255, 255, 70], [183, 99, 30], [119, 83, 0], [238, 123, 149], [98, 98, 98], [148, 148, 148], [183, 255, 134], [115, 133, 255], [205, 205, 205]])
W, H, ROWS = 160, 104, 13
BLACK, WHITE, RED, CYAN, BLUE, LBLUE, FACE, RING = 0, 1, 2, 3, 6, 14, 16, 20
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]])/16 + 1/32

def mask(draw):
    """draw(d, s) paints in C64 pixels (320 x 104); s is a helper that scales points"""
    k = 4
    im = Image.new('1', (320*k, H*k))
    draw(ImageDraw.Draw(im), lambda pts: [(x*k, y*k) for x, y in pts])
    a = np.asarray(im, float).reshape(H, k, W, 2*k).mean((1, 3))
    return a >= .5
def low(*shapes): return poly(*[[(x, y+SUBY) for x, y in p] for p in shapes])
def poly(*shapes): return mask(lambda d, s: [d.polygon(s(p), fill=1) for p in shapes])
def shift(m, x, y):
    o = np.zeros_like(m); o[max(y, 0):H+min(y, 0), max(x, 0):W+min(x, 0)] = m[max(-y, 0):H-max(y, 0), max(-x, 0):W-max(x, 0)]
    return o

# ---- letters: steel plates with cut corners and the thin bridges of a hull stencil ----
# 30 x 40 box, bars 9 wide and 9 high, c = cut corner
def box(x0, y0, x1, y1, tl=0, tr=0, br=0, bl=0):
    return [(x0+tl, y0), (x1-tr, y0), (x1, y0+tr), (x1, y1-br), (x1-br, y1), (x0+bl, y1), (x0, y1-bl), (x0, y0+tl)]
LETTERS = {  # name: (plates, holes)
 'T': ([box(0, 0, 30, 10), box(10, 0, 20, 40)], [box(8, 10, 10, 40)]),
 'A': ([box(0, 0, 30, 40, 7, 7)], [box(10, 9, 20, 20), box(10, 28, 20, 40), box(14, 0, 16, 9)]),
 'S': ([box(0, 0, 30, 40, 7, 7, 7, 7)], [box(10, 9, 30, 16), box(0, 24, 20, 31), box(20, 9, 30, 12)]),
 'K': ([box(0, 0, 10, 40), [(12, 16), (20, 0), (30, 0), (21, 20), (30, 40), (20, 40), (12, 24)]], []),
 'F': ([box(0, 0, 30, 40, 7)], [box(10, 9, 30, 16), box(10, 25, 30, 40), box(24, 16, 30, 25)]),
 'O': ([box(0, 0, 30, 40, 7, 7, 7, 7)], [box(10, 9, 20, 31), box(14, 0, 16, 9), box(14, 31, 16, 40)]),
 'R': ([box(0, 0, 30, 24, 7, 7, 7), box(0, 20, 10, 40), [(12, 24), (22, 24), (30, 40), (20, 40)]], [box(10, 9, 20, 16)]),
 'C': ([box(0, 0, 30, 40, 7, 7, 7, 7)], [box(10, 9, 30, 31), box(14, 0, 16, 9), box(14, 31, 16, 40)]),
 'E': ([box(0, 0, 30, 40, 7, 0, 0, 7)], [box(10, 9, 30, 16), box(10, 25, 30, 31), box(24, 16, 30, 25)]),
 '6': ([box(0, 0, 30, 40, 7, 7, 7, 7)], [box(10, 8, 30, 16), box(10, 24, 20, 32), box(14, 0, 16, 8)]),
 '4': ([box(0, 0, 10, 29), box(0, 20, 30, 29), box(20, 0, 30, 40)], [box(18, 20, 20, 29)]),
}
def text(t, x, y, step, sx=1., sy=1., gap=16):
    m = np.zeros((H, W), bool)
    for ch in t:
        if ch == ' ': x += gap; continue
        at = lambda p: [(x+a*sx, y+b*sy) for a, b in p]
        plates, holes = LETTERS[ch]
        m |= poly(*map(at, plates)) & ~poly(*map(at, holes))
        x += step
    return m

# ---- the sea: light above, dark below, with light falling in from the left ----
img = np.zeros((H, W), int)
beams = [((20, -10), (52, -10), (-30, 104), (-76, 104)), ((150, -10), (172, -10), (118, 104), (76, 104)), ((262, -10), (306, -10), (270, 104), (206, 104))]
light = sum(poly(b).astype(float) for b in beams)
for y in range(H):
    for x in range(W):
        swell = 2.2*math.sin(x/9)+1.4*math.sin(x/4.1+2)
        v = 2.16 - (y+swell)/43 + .36*light[y, x]*(1-y/H)      # 2 light blue, 1 blue, 0 black
        v = min(max(v, 0), 2)
        b = int(v); b += (v-b) > BAYER[y & 3, x & 3]
        img[y, x] = [BLACK, BLUE, LBLUE][b]
# the last waves of the picture above
for y0, ph, n in (2, 0, 9.), (7, 2.5, 13.):
    for x in range(W):
        h = math.sin(x/n+ph)+.5*math.sin(x/3.7+ph)
        if h > .35:
            y = int(y0-h*1.6); t = 1+(h > .9)
            img[max(y, 0):max(y, 0)+t, x] = WHITE if h > 1.05 and y0 < 5 else BLACK

# ---- sonar rings, from the bow of the submarine ----
SUBY = 4                                                   # how deep the submarine is
BX, BY = 142, 73+SUBY
ring = np.zeros((H, W), int)-1
for i in range(5):
    r = 15+i*12
    for y in range(50, 99):
        for x in range(W):
            dx, dy = x*2+1-BX, (y+.5-BY)
            if dx > 0 and abs(dy) < dx*.9 and abs(math.hypot(dx, dy)-r) < 1.3: ring[y, x] = i

# ---- the sea floor ----
floor = np.zeros((H, W), bool)
for x in range(W):
    h = 7+3*math.sin(x/11+1)+2*math.sin(x/4.3)+1.5*math.sin(x/2.1+.5)+9*math.exp(-((x-3)/9)**2)+7*math.exp(-((x-158)/8)**2)
    floor[int(H-max(h, 2)):, x] = True
edge = floor & ~shift(floor, 0, 1)

# ---- the submarine ----
hull = low([(14, 73), (26, 68), (44, 65), (112, 64), (126, 66), (135, 69), (139, 74), (135, 79), (126, 82), (110, 84), (44, 83), (26, 78)],
            [(82, 65), (84, 51), (88, 49), (102, 49), (106, 53), (108, 65)],       # sail
            [(14, 72), (10, 58), (18, 58), (28, 69)], [(14, 75), (10, 89), (18, 89), (28, 78)],   # fins
            [(8, 66), (12, 66), (12, 81), (8, 81)])
rim = hull & ~shift(hull, 0, 1)
glow = low([(92, 55), (102, 55), (102, 59), (92, 59)])
deck = low([(46, 69), (120, 69), (126, 71), (46, 71)])

big = text('TASK FORCE', 10, 7, 31.6, sx=.94, sy=1, gap=18)
num = text('64', 218, 52, 47, sx=1.4, sy=1.15)
face = big | num
shadow = np.zeros_like(face)
for dx, dy in (1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, 2), (0, 2), (1, 3), (0, 3): shadow |= shift(face, dx, dy)
halo = np.zeros_like(face)
for dx in range(-2, 4):
    for dy in range(-2, 5): halo |= shift(face, dx, dy)
subhalo = np.zeros_like(hull)
for dx in range(-1, 2):
    for dy in range(-2, 3): subhalo |= shift(hull, dx, dy)

img[subhalo & (img == BLACK)] = BLUE                       # so that the dark ship stands out
img[floor] = BLACK; img[edge] = BLUE
ring[floor | halo | subhalo] = -1
img[hull] = BLACK; img[rim] = LBLUE; img[deck & hull] = BLUE; img[glow] = RED
img[shadow] = BLACK; img[face] = FACE
img[ring >= 0] = RING+ring[ring >= 0]

# ---- to C64 cells ----
bmp = bytearray(); scr = bytearray(); col = []; out = img.copy(); worst = 0
NEAR = {WHITE: [LBLUE, BLUE], LBLUE: [BLUE, BLACK], BLUE: [BLACK, LBLUE], RED: [BLACK], CYAN: [LBLUE]}
for r in range(ROWS):
    for c in range(40):
        cell = out[r*8:r*8+8, c*4:c*4+4]
        rings = sorted({v for v in cell.flat if v >= RING})
        for v in rings[1:]: cell[cell == v] = rings[0]
        while True:
            cols = [v for v in np.unique(cell) if v != FACE]
            if len(cols) <= 3: break
            worst += 1
            rare = min((v for v in cols if v != BLACK and v < RING), key=lambda v: (cell == v).sum())
            cell[cell == rare] = next(v for v in NEAR[rare]+[BLACK] if v in cols)
        cols.sort(key=lambda v: -v if v >= RING else v)      # a ring must be in the colour RAM
        if rings: cols = [v for v in cols if v < RING]; cols += [0]*(2-len(cols)); cols.append(rings[0])
        cols += [0]*(3-len(cols))
        code = {FACE: 0, **{v: i+1 for i, v in reversed(list(enumerate(cols)))}}
        for q in cell: a = [code[int(v)] for v in q]; bmp.append(a[0]*64+a[1]*16+a[2]*4+a[3])
        scr.append(int(cols[0]*16+cols[1])); col.append(int(cols[2]-RING+8 if cols[2] >= RING else cols[2]))
packed = bytes(col[i] | col[i+1] << 4 for i in range(0, 520, 2))
open(ROOT+'/art/c64/title2.pic', 'wb').write(b'\x80\xec'+bmp+scr+packed)
show = out.copy()
for y in range(H): show[y][show[y] == FACE] = [WHITE, CYAN, CYAN, LBLUE, LBLUE][min(4, max(0, (y-7 if y < 49 else y-52)//9))]
show[show >= RING] = CYAN
low = Image.fromarray(PAL[show].astype('uint8')).resize((640, H*2), 0)
im = Image.new('RGB', (640, 368)); im.paste(Image.open(ROOT+'/art/preview/title.png').convert('RGB'), (0, 0)); im.paste(low, (0, 160))
im.save(ROOT+'/art/preview/title2.png')
print('title2 ok,', worst, 'colours dropped')
