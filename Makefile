# Cardputer crawler - Milestone 1 renderer prototype
#   make desktop   SDL2 build for Linux/macOS          -> bin/crawler
#   make device    framebuffer build (run on the device, or set CC to a cross compiler) -> bin/crawler-fb
#   make test      core unit tests + golden screenshot tests (headless)
#   make golden    regenerate the golden screenshots after an intended visual change
#   make deb       static arm64 + armhf .deb packages (cross compilers + dpkg-deb) -> dist/
CC      ?= cc
VERSION ?= 0.6.6
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra
LDLIBS  = -lm
CORE    = src/core/game.c src/core/items.c src/core/mklev.c src/core/obj.c src/core/monst.c src/core/rng.c src/core/overworld.c src/core/talk.c src/core/save.c
RENDER  = src/render/noise.c src/render/palette.c src/render/view3d.c src/render/ui.c src/render/fx.c
COMMON  = $(CORE) $(RENDER) src/keymap.c src/main.c
SDL_CFLAGS := $(shell pkg-config --cflags sdl2 2>/dev/null || sdl2-config --cflags 2>/dev/null)
SDL_LIBS   := $(shell pkg-config --libs sdl2 2>/dev/null || sdl2-config --libs 2>/dev/null)

all: desktop

desktop: bin/crawler
device: bin/crawler-fb
headless: bin/crawler-headless

bin/crawler: $(COMMON) src/platform/sdl.c src/*/*.h src/*.h
	@mkdir -p bin
	$(CC) $(CFLAGS) $(SDL_CFLAGS) -o $@ $(COMMON) src/platform/sdl.c $(SDL_LIBS) $(LDLIBS)

bin/crawler-fb: $(COMMON) src/platform/fbdev.c src/*/*.h src/*.h
	@mkdir -p bin
	$(CC) $(CFLAGS) -o $@ $(COMMON) src/platform/fbdev.c $(LDLIBS)

bin/crawler-headless: $(COMMON) src/platform/null.c src/*/*.h src/*.h
	@mkdir -p bin
	$(CC) $(CFLAGS) -o $@ $(COMMON) src/platform/null.c $(LDLIBS)

bin/test_keys: tests/test_keys.c src/platform/fbdev.c src/platform/platform.h
	@mkdir -p bin
	$(CC) -std=c11 -O2 -o $@ tests/test_keys.c

bin/test_core: tests/test_core.c $(CORE) src/core/*.h
	@mkdir -p bin
	$(CC) $(CFLAGS) -o $@ tests/test_core.c $(CORE) $(LDLIBS)

test: bin/test_core bin/test_keys bin/crawler-headless
	./bin/test_core
	./bin/test_keys
	sh tests/golden.sh check

golden: bin/crawler-headless
	sh tests/golden.sh update

deb:
	sh tools/mkdeb.sh $(VERSION)

clean:
	rm -rf bin tests/out dist

.PHONY: all desktop device headless test golden deb clean
