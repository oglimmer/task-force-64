# Task Force 64

A strategy game for the Commodore 64. You command an aircraft carrier group.
3 missions, equipment to choose, routes to plot, and hard decisions: hide or show yourself, fire first or wait.
In English and German.

    make run    # build and play in VICE (English)
    make run-de # the German version
    make airpods # English, sound on the AirPods (name: AIRPODS in the Makefile)
    make quiet  # the same, but without sound (if VICE freezes)
    make        # only build: build/taskforce64.d64
    make test   # robots play many games: rules, balance, real screens

## How to play

1. Choose a mission: escort (easy), attack (medium), defend an island (hard).
2. Buy equipment. `D` takes the advice of your staff.
3. Choose one of three routes, or plot your own.
4. `SPACE` starts and stops the clock. It stops by itself when something happens.

| Key | Order |
| --- | --- |
| `R` | new route: cursor keys, `RETURN` sets a point, `SPACE` is done |
| `T` | attack a contact with jets (`N` jumps to the next contact) |
| `L` | two jets take a look, so you know who it is |
| `S` | speed: slow is quiet and hears submarines well |
| `E` | radar: on = you see far, but the enemy finds you easily |
| `C` | jets on patrol: safer, but they use fuel |
| `F` | fire: hold, known enemies, or everything unknown (can hit civilians!) |
| `I` | info |

Storms hide you, but no jet can start there. The night hides you too.

## Files

- `src/world.h`  missions, units, prices, routes: all numbers for the balance
- `src/game.c`   rules and screens. Texts stand in pairs: `L("English", "German")`
- `src/ui.c`, `src/gfx.s`  screen, sprites, keyboard, sound, disk
- `src/music.s`  plays the title music. The notes stand in `tools/gensong.py`
- `art/c64/`     pictures (made with Seedream) and maps (made by `tools/genmap.py`)
- `tools/bot.c`  a robot that plays the rules thousands of times and prints who wins
- `tools/webtest.mjs`, `tools/vicetest.py`  play the real program

New pictures: `python3 tools/genart.py NAME` (costs money, key in `.env`),
then `uv run tools/convert.py NAME`. New maps: `uv run tools/genmap.py`.
Lower part of the title page: `uv run tools/gentitle.py`. Title music: `python3 tools/gensong.py`. Then `make`.

## In the browser

    make web-run         # try it: http://localhost:8065
    ./oglimmer.sh build  # build the image, push it, restart
    ./oglimmer.sh helm   # first install, or after chart changes

`web/c64.js` is a very small C64, made only for this game. It has no Commodore ROMs.
The letters come from the MEGA65 Open ROMs (LGPL, see `web/LICENSES.txt`).

Needs: `cc65` and `vice` (Homebrew), `node`, `uv`.

## Licenses

| Part | License |
| --- | --- |
| Game, texts, web emulator, tools | MIT, see `LICENSE` |
| `web/font.bin` (letters on the web page), from the MEGA65 Open ROMs | LGPL 3 or later |
| Parts of the cc65 C library inside the built C64 programs | zlib |
| Pictures in `art/`, made with Seedream (AI) | MIT, as far as the author holds rights in them |

Commodore and C64 are names of their owners. This is a fan project without any connection to them.
All countries and people in the game are invented.
