#!/usr/bin/env python3
"""Copies src/ to build/en and build/de. Umlauts in texts become C64 letters (octal codes)."""
import os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UML = {'ä': 0xE1, 'ö': 0xE2, 'ü': 0xE3, 'ß': 0xE4, 'Ä': 0xE5, 'Ö': 0xE6, 'Ü': 0xE7}
for lang in 'en', 'de':
    os.makedirs(ROOT+'/build/'+lang, exist_ok=True)
    for f in sorted(os.listdir(ROOT+'/src')):
        if f[-2:] not in ('.c', '.h', '.s'): continue
        t = open(ROOT+'/src/'+f, encoding='utf-8').read()
        t = ''.join('\\%03o' % UML[c] if c in UML else c for c in t)
        assert t.isascii(), (f, [c for c in t if not c.isascii()])
        open(ROOT+'/build/'+lang+'/'+f, 'w').write(t)
