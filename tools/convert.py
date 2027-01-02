# /// script
# dependencies = ["pillow", "numpy"]
# ///
"""art/raw/*.img -> art/c64/NAME.pic (C64 multicolour, 160x80) and art/preview/NAME.png
File: load address $E000, 3200 bytes bitmap, 400 bytes screen, 400 bytes colour RAM.
Run: uv run tools/convert.py [NAME...]"""
import glob, os, sys, itertools
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from PIL import Image, ImageEnhance, ImageOps
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PAL = np.array([[0, 0, 0], [255, 255, 255], [175, 60, 88], [126, 243, 214], [170, 64, 245], [98, 213, 50], [44, 61, 236], [255, 255, 70], [183, 99, 30], [119, 83, 0], [238, 123, 149], [98, 98, 98], [148, 148, 148], [183, 255, 134], [115, 133, 255], [205, 205, 205]], float)  # VICE colours, by VIC number
BAYER = np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])/16 - .47
def lab(rgb):
    c = rgb/255; c = np.where(c > .04045, ((c+.055)/1.055)**2.4, c/12.92)
    x = c @ np.array([[.4124,.2126,.0193],[.3576,.7152,.1192],[.1805,.0722,.9505]]) / [.9505,1,1.089]
    f = np.where(x > .008856, np.cbrt(x), 7.787*x+16/116)
    return np.stack([116*f[...,1]-16, 500*(f[...,0]-f[...,1]), 200*(f[...,1]-f[...,2])], -1)
PL = lab(PAL)
COMBOS = np.array(list(itertools.combinations(range(1, 16), 3)))
def convert(name):
    im = Image.open(ROOT+'/art/raw/%s.img' % name).convert('RGB')
    im = ImageOps.fit(im, (im.width, im.width//4)).resize((160, 80), Image.LANCZOS)
    im = ImageOps.autocontrast(im, cutoff=(2, 1), preserve_tone=True)
    g = float(os.environ.get('GAMMA', 0.8))
    im = im.point(lambda v: int(255*(v/255)**g))
    im = ImageEnhance.Color(im).enhance(1.35)
    im = ImageEnhance.Sharpness(im).enhance(1.4)
    a = lab(np.asarray(im, float))
    a[..., 0] += np.tile(BAYER, (20, 40))*16              # light dither
    d = ((a[:, :, None, :]-PL)**2 * [1, 2.4, 1.0]).sum(-1)  # 80,160,16
    if name != 'title': d[79, :, 1:] = 1e9                # last line black: hides the raster split (the title goes on below)
    bmp = bytearray(); scr = bytearray(); col = bytearray(); out = np.zeros((80, 160), int)
    for r in range(10):
        for c in range(40):
            cell = d[r*8:r*8+8, c*4:c*4+4].reshape(32, 16)
            e = np.minimum(np.minimum(cell[:, COMBOS[:, 0]], cell[:, COMBOS[:, 1]]),
                           np.minimum(cell[:, COMBOS[:, 2]], cell[:, :1])).sum(0)
            k = np.array([0, *COMBOS[e.argmin()]])
            p = cell[:, k].argmin(1).reshape(8, 4)
            for q in p: bmp.append(int(q[0]*64+q[1]*16+q[2]*4+q[3]))
            scr.append(int(k[1]*16+k[2])); col.append(int(k[3]))
            out[r*8:r*8+8, c*4:c*4+4] = k[p]
    os.makedirs(ROOT+'/art/c64', exist_ok=True); os.makedirs(ROOT+'/art/preview', exist_ok=True)
    open(ROOT+'/art/c64/%s.pic' % name, 'wb').write(b'\x00\xe0'+bmp+scr+col)
    Image.fromarray(PAL[out].astype('uint8')).resize((640, 160), 0).save(ROOT+'/art/preview/%s.png' % name)
    return name
if __name__ == '__main__':
    names = sys.argv[1:] or [os.path.basename(f)[:-4] for f in sorted(glob.glob(ROOT+'/art/raw/*.img'))]
    with ProcessPoolExecutor(4) as p: print(*p.map(convert, names))
