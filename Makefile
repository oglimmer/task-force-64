# make          build both games (English and German)
# make run      build and start the English game in VICE
# make run-de   build and start the German game in VICE
# make airpods / make airpods-de   the same, sound on the AirPods
# make quiet / make quiet-de   the same, but without sound
# make web-run  the web version, on http://localhost:8065
# make test     robots play many games: rules, balance, and the real screens
PICS = title m1 m2 m3 port launch strike raid sub boats hit win lose sos bridge base plane title2
SRC = $(wildcard src/*)
ART = $(PICS:%=art/c64/%.pic) $(wildcard art/c64/*.map)
CL = cl65 -t c64 -Oirs -Cl -Wl -D,__HIMEM__=0xC000
HOSTCC = cc -funsigned-char -Wall -g -O1 -fsanitize=address,undefined
# picture disk access without the slow real drive
FAST = -trapdevice8 +drive8truedrive
# We name the sound device. AirPods need the big buffer: without it VICE freezes.
SOUND ?= MacBook Pro Speakers
AIRPODS ?= Oliver’s AirPods Max
BUFFER = -soundbufsize 150 -soundfragsize 4
# $(call pics,DIR) copies the pictures with their disk names p01, p02 ...
pics = n=0; for p in $(PICS); do n=$$((n+1)); cp art/c64/$$p.pic $(1)/p$$(printf %02d $$n).pic; done; \
  for m in 1 2 3; do cp art/c64/m$$m.map $(1)/m$$m.pic; done

all: build/taskforce64.d64 build/taskforce64-de.d64

build/en/game.c: $(SRC) tools/umlauts.py
	python3 tools/umlauts.py
build/de/game.c: build/en/game.c
	touch $@

build/taskforce64.prg: build/en/game.c
	$(CL) -o $@ -m build/en.map build/en/game.c build/en/ui.c build/en/gfx.s build/en/music.s
build/taskforce64-de.prg: build/de/game.c
	$(CL) -DDE -o $@ -m build/de.map build/de/game.c build/de/ui.c build/de/gfx.s build/de/music.s

# the best results stay on the disk when it is built again
%.d64: %.prg $(ART)
	rm -rf $*.files; mkdir -p $*.files
	$(call pics,$*.files)
	for s in top; do test ! -f $@ || c1541 $@ -read tf64.$$s $*.files/tf64.$$s >/dev/null 2>&1 || true; done
	c1541 -format "task force 64,tf" d64 $@ -write $< "task force 64" >/dev/null
	for f in $*.files/*.pic; do c1541 $@ -write $$f $$(basename $$f .pic) >/dev/null || exit 1; done
	for s in top; do test ! -s $*.files/tf64.$$s || c1541 $@ -write $*.files/tf64.$$s tf64.$$s >/dev/null; done

run: build/taskforce64.d64
	x64sc $(FAST) -sounddev coreaudio $(BUFFER) -soundarg "$(SOUND)" -autostart $<
run-de: build/taskforce64-de.d64
	x64sc $(FAST) -sounddev coreaudio $(BUFFER) -soundarg "$(SOUND)" -autostart $<
airpods airpods-de:
	$(MAKE) $(subst airpods,run,$@) SOUND="$(AIRPODS)"
quiet: build/taskforce64.d64
	x64sc $(FAST) -sounddev dummy -autostart $<
quiet-de: build/taskforce64-de.d64
	x64sc $(FAST) -sounddev dummy -autostart $<

# the web page: everything a web server needs, in build/web
web: build/taskforce64.prg build/taskforce64-de.prg $(ART) $(wildcard web/* LICENSES/*)
	rm -rf build/web
	mkdir -p build/web/pics build/web/licenses
	cp LICENSES/*.txt build/web/licenses/
	cp web/*.html web/*.css web/*.js web/*.svg web/*.bin web/*.txt build/web/
	cp build/taskforce64.prg build/web/en.prg
	cp build/taskforce64-de.prg build/web/de.prg
	$(call pics,build/web/pics)

# try it on this Mac: http://localhost:8065
web-run: web
	python3 -m http.server 8065 --bind 127.0.0.1 --directory build/web

build/bot-en: build/en/game.c tools/bot.c
	$(HOSTCC) -Ibuild/en -o $@ tools/bot.c
build/bot-de: build/de/game.c tools/bot.c
	$(HOSTCC) -DDE -Ibuild/de -o $@ tools/bot.c

test: build/bot-en build/bot-de web
	./build/bot-en 400
	./build/bot-de 400 >/dev/null
	node tools/webtest.mjs en build/shots & node tools/webtest.mjs de build/shots-de; b=$$?; wait $$! && exit $$b

clean:
	rm -rf build

.SECONDARY:
.PHONY: all run run-de airpods airpods-de quiet quiet-de test web web-run clean
