#!/usr/bin/env python3
"""A short tour in VICE, the exact C64 emulator. python3 tools/vicetest.py en|de OUTDIR"""
import os, socket, struct, subprocess, sys, time, zlib
LANG, OUT = sys.argv[1:3]; DE = LANG == 'de'; PORT = 6544 if DE else 6543
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
L = lambda en, de: de if DE else en
class Vice:
    def __init__(s, *args):
        s.p = subprocess.Popen(['x64sc','-default','-minimized','-warp','-sounddev','dummy','-binarymonitor',
            '-binarymonitoraddress','ip4://127.0.0.1:%d' % PORT, '-trapdevice8','+drive8truedrive', *args], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(100):
            try: s.s = socket.create_connection(('127.0.0.1', PORT)); break
            except OSError: time.sleep(.2)
        s.id = 0; s.addr = None
    def rx(s, n):
        b = b''
        while len(b) < n:
            c = s.s.recv(n-len(b)); assert c, 'VICE closed'; b += c
        return b
    def req(s, cmd, body=b''):
        s.id += 1
        s.s.sendall(struct.pack('<BBIIB', 2, 2, len(body), s.id, cmd)+body)
        while True:
            h = s.rx(12); ln, = struct.unpack('<I', h[2:6]); rid, = struct.unpack('<I', h[8:12])
            b = s.rx(ln)
            if rid == s.id: assert h[7] == 0, (hex(cmd), h[7]); return b
    def mem(s, a, b):
        r = s.req(1, struct.pack('<BHHBH', 0, a, b, 0, 0)); return r[2:]
    def go(s): s.req(0xaa)
    def feed(s, t): s.req(0x72, bytes([len(t)])+t); s.go()
    def screen(s):
        m = s.mem(0xC400, 0xC7E7); s.go()
        def ch(c):
            c &= 127
            return chr(c+96) if 1 <= c <= 26 else chr(c) if 32 <= c < 91 else '#'
        return [''.join(ch(c) for c in m[i*40:i*40+40]) for i in range(25)]
    def png(s, name):
        d = s.req(0x84, b'\x01\x00')
        ln, w, h, x, y, iw, ih, bpp = struct.unpack('<IHHHHHHB', d[:17])
        px = d[-w*h:]
        p = s.req(0x91, b'\x01'); s.go()
        n, = struct.unpack('<H', p[:2]); pal = b''.join(p[2+i*4+1:2+i*4+4] for i in range(n))
        rows = b''.join(b'\0'+px[(y+r)*w+x:(y+r)*w+x+iw] for r in range(ih))
        c = lambda t, b: struct.pack('>I', len(b))+t+b+struct.pack('>I', zlib.crc32(t+b))
        open(OUT+'/'+name+'.png','wb').write(b'\x89PNG\r\n\x1a\n'+c(b'IHDR',struct.pack('>IIBBBBB',iw,ih,8,3,0,0,0))
            +c(b'PLTE',pal)+c(b'IDAT',zlib.compress(rows))+c(b'IEND',b''))
    def until(s, word, t=50):
        e = time.time()+t
        while time.time() < e:
            x = ' '.join(s.screen())
            if word in x.lower(): return time.sleep(.15)
            time.sleep(.05)
        s.png('FAIL'); raise RuntimeError('timeout: '+word)
    def quit(s):
        try: s.req(0xbb)
        except Exception: pass
        s.p.wait(20)

os.makedirs(OUT, exist_ok=True)
import shutil; shutil.copy(ROOT+'/build/taskforce64%s.d64' % ('-de' if DE else ''), OUT+'/test.d64')   # never touch the real results
v = Vice('-autostart', OUT+'/test.d64')
try:
    v.until(L('new mission', 'neuer einsatz')); time.sleep(.5); v.png('1-title')
    v.feed(b'N'); v.until(L('hammer', 'hammer')); v.png('2-missions')
    v.feed(b'2'); v.until('1 i'); v.png('3-brief')
    v.feed(b'1'); v.until(L('leave port', 'auslaufen')); v.feed(b'D'); time.sleep(.3); v.png('4-equip')
    v.feed(b'\r'); v.until(L('to go on', 'geht weiter')); v.png('5-depart'); v.feed(b' ')
    v.until(L('about', 'etwa')); time.sleep(.3); v.png('6-route'); v.feed(b'\r'); v.until(L('you have the', 'du hast das'))
    v.until('i info'); v.png('7-map')
    for i in range(9): v.feed(b' 2'[i % 2:i % 2+1]); time.sleep(.5); v.png('8-run%d' % i)
finally: v.quit()
print(LANG, 'tour ok')
