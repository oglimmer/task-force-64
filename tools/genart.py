#!/usr/bin/env python3
"""Makes the raw pictures with Seedream (key is in .env). Each picture costs money!
   python3 tools/genart.py NAME...   makes only these (skips files that exist)
   python3 tools/genart.py all"""
import json, os, sys, urllib.request, urllib.error
from concurrent.futures import ThreadPoolExecutor
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
env = dict(l.strip().split('=', 1) for l in open(ROOT+'/.env') if '=' in l and l[0] != '#')
STYLE = ("Very wide panorama for a 1985 Commodore 64 naval strategy game. Flat cel-shaded poster art, only 6 flat "
  "bright saturated colours, very large simple shapes, thick black outlines, "
  "the main subject is a close-up and fills the full height of the picture, bright lighting on the subject, "
  "no texture, no small details, no text, no letters, no numbers, no flags of real countries, no border. Scene: ")
ART = {
 'title': "a huge modern aircraft carrier seen from the front left, cutting through dark blue waves, jets parked on the deck, two jets flying over it, big orange sunset sky",
 'm1': "four big red and black oil tankers in a line in a narrow sea strait, a grey aircraft carrier beside them, high brown desert cliffs behind, light blue sky",
 'm2': "a steep rocky island with a white radar dome and big missile launchers on top, seen from the sea at dawn, pink and purple sky",
 'm3': "a line of dark grey enemy warships on the horizon coming closer, seen from a green tropical beach with palm trees, dramatic orange sky",
 'port': "a grey aircraft carrier at the pier in a harbour, big yellow cranes loading boxes, a truck with missiles on the pier, blue sky",
 'launch': "side view of a grey fighter jet starting from the flight deck of an aircraft carrier with a bright orange afterburner flame, deck crew man in a yellow shirt pointing forward, blue sky",
 'strike': "two grey fighter jets flying away from a big burning grey warship on the sea, huge orange explosion, black smoke, blue sky",
 'raid': "view over the sea at dusk, three dark red enemy fighter jets coming straight at the viewer, white missile trails, yellow explosions in the sky",
 'sub': "a big black submarine under water seen from the side, dark blue sea, light beams from above, a grey ship hull at the surface above",
 'boats': "three small fast green gunboats with rockets racing over the waves to the viewer, white spray, brown coast behind, light blue sky",
 'hit': "the flight deck of an aircraft carrier on fire, big orange flames and black smoke from the island tower, fire fighters with a water hose, night sky",
 'win': "an aircraft carrier comes home into a sunny harbour, sailors in white uniforms stand in a line on the deck, colourful fireworks and balloons, blue sky, happy people on the pier waving",
 'lose': "a big aircraft carrier sinking in the sea with the bow up in the air, black smoke, small orange life rafts, dark red sunset",
 'sos': "a small red fishing boat in high dark blue storm waves, a fisherman waving with both arms, grey rescue helicopter above with a search light",
 'bridge': "inside the dark command room of a warship, a navy commander seen from behind looks at big round green radar screens and a blue map table, orange lamps",
 'base': "a missile base on a rocky island explodes in a huge orange and yellow fire ball, white radar dome breaking, a grey fighter jet flying away in front",
 'plane': "a big white passenger airliner in the blue sky above white clouds, close up from the side, a small grey fighter jet flying beside it",
}
def make(n):
    out = ROOT+'/art/raw/%s.img' % n
    if os.path.exists(out): return n+': exists'
    body = {'model': env['SEEDREAM_MODEL'], 'prompt': STYLE+ART[n], 'size': os.environ.get('SIZE', '3840x960'),
            'response_format': 'url', 'watermark': False}
    r = urllib.request.Request(env['SEEDREAM_BASE_URL'].rstrip('/')+'/images/generations', json.dumps(body).encode(),
        {'Content-Type': 'application/json', 'Authorization': 'Bearer '+env['SEEDREAM_API_KEY']})
    try:
        j = json.load(urllib.request.urlopen(r, timeout=170))
        d = urllib.request.urlopen(j['data'][0]['url'], timeout=60).read()
    except urllib.error.HTTPError as e: return '%s: HTTP %d %s' % (n, e.code, e.read()[:500].decode())
    except Exception as e: return '%s: %r' % (n, e)
    open(out, 'wb').write(d)
    return '%s: ok %d bytes %s %s' % (n, len(d), j['data'][0].get('size'), j.get('usage'))
if __name__ == '__main__':
    os.makedirs(ROOT+'/art/raw', exist_ok=True)
    names = list(ART) if sys.argv[1:] == ['all'] else sys.argv[1:]
    with ThreadPoolExecutor(6) as p:
        for r in p.map(make, names): print(r, flush=True)
