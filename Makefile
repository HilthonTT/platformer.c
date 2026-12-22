TARGET   := platformer
BUILD    ?= debug
CC       ?= cc
PREFIX   ?= /usr/local
WERROR   ?= 0
CAPTURE  ?= 0
CLANG_FORMAT ?= clang-format

# Windows builds use MinGW-w64, natively (MSYS2) or as a cross compiler,
# e.g. make CC=x86_64-w64-mingw32-gcc.
CC_MACHINE := $(shell $(CC) -dumpmachine 2>/dev/null)
ifneq ($(findstring mingw,$(CC_MACHINE)),)
  WINDOWS := 1
  EXE     := .exe
endif

# The web build uses Emscripten (make web, or CC=emcc) and produces
# platformer.html with its .js and .wasm files.
ifneq ($(findstring emscripten,$(CC_MACHINE)),)
  WEB := 1
  EXE := .html
endif

SRC_DIR   := src
TEST_DIR  := tests
FRONT_DIR := $(SRC_DIR)/frontend
BUILD_DIR := build/$(BUILD)$(if $(filter 1,$(CAPTURE)),-capture)$(if $(WINDOWS),-windows)$(if $(WEB),-web)
GEN_DIR   := $(BUILD_DIR)/gen

# Everything under src/ except main.c and src/frontend/ is plain C without
# raylib and is linked into the tests.
SRCS       := $(shell find $(SRC_DIR) -name '*.c')
FRONT_SRCS := $(SRC_DIR)/main.c $(wildcard $(FRONT_DIR)/*.c)
ifeq ($(CAPTURE),1)
  FRONT_SRCS += tools/capture.c
endif
ALL_SRCS   := $(sort $(SRCS) $(FRONT_SRCS))
OBJS       := $(ALL_SRCS:%.c=$(BUILD_DIR)/%.o)
FRONT_OBJS := $(FRONT_SRCS:%.c=$(BUILD_DIR)/%.o)
LIB_OBJS   := $(filter-out $(FRONT_OBJS),$(OBJS))
TEST_SRCS  := $(wildcard $(TEST_DIR)/*.c)
TEST_OBJS  := $(TEST_SRCS:%.c=$(BUILD_DIR)/%.o)
TEST_BINS  := $(TEST_OBJS:.o=$(EXE))
DEPS       := $(OBJS:.o=.d) $(TEST_OBJS:.o=.d)
BIN        := $(BUILD_DIR)/$(TARGET)$(EXE)

WARNINGS := -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion \
            -Wstrict-prototypes -Wmissing-prototypes -Wold-style-definition \
            -Wformat=2 -Wundef -Wcast-align -Wwrite-strings -Wpointer-arith \
            -Wnull-dereference -Wdouble-promotion

CPPFLAGS += -I$(SRC_DIR) -I$(GEN_DIR) -MMD -MP
CFLAGS   += -std=c11 $(WARNINGS)
LDFLAGS  +=
LDLIBS   += -lm

ifeq ($(BUILD),debug)
  CFLAGS += -O0 -g3
else ifeq ($(BUILD),release)
  CPPFLAGS += -DNDEBUG
  CFLAGS   += -O2
else ifeq ($(BUILD),sanitize)
  CFLAGS  += -O1 -g3 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
  LDFLAGS += -fsanitize=address,undefined
else
  $(error Unknown BUILD '$(BUILD)', expected debug, release or sanitize)
endif

ifeq ($(WEB)$(BUILD),1sanitize)
  $(error The web build has no sanitize mode)
endif
ifeq ($(WEB)$(CAPTURE),11)
  $(error The web build has no capture mode)
endif

RAYLIB_VERSION := 5.5
RAYLIB_DIR     := build/deps/raylib-$(RAYLIB_VERSION)$(if $(WINDOWS),-windows)$(if $(WEB),-web)
RAYLIB_URL     := https://github.com/raysan5/raylib/archive/refs/tags/$(RAYLIB_VERSION).tar.gz
UNAME_S        := $(shell uname -s)

ifeq ($(if $(WINDOWS)$(WEB),,$(shell pkg-config --exists raylib 2>/dev/null && echo yes)),yes)
  RAYLIB_CFLAGS := $(shell pkg-config --cflags raylib)
  RAYLIB_LIBS   := $(shell pkg-config --libs raylib)
  RAYLIB_DEP    :=
  RAYLIB_HEADER :=
else
  RAYLIB_CFLAGS := -isystem $(RAYLIB_DIR)/src
  RAYLIB_DEP    := $(RAYLIB_DIR)/src/libraylib.a
  RAYLIB_HEADER := $(RAYLIB_DIR)/src/raylib.h
  ifdef WEB
    RAYLIB_LIBS := $(RAYLIB_DEP)
  else ifdef WINDOWS
    RAYLIB_LIBS := $(RAYLIB_DEP) -lopengl32 -lgdi32 -lwinmm
  else ifeq ($(UNAME_S),Darwin)
    RAYLIB_LIBS := $(RAYLIB_DEP) -framework CoreVideo -framework IOKit \
                   -framework Cocoa -framework GLUT -framework OpenGL
  else
    RAYLIB_LIBS := $(RAYLIB_DEP) -lGL -lm -lpthread -ldl -lrt -lX11
  endif
endif

# Link the MinGW runtime statically so the .exe needs no extra DLLs, and
# make release builds GUI programs that open without a console window.
ifdef WINDOWS
  LDFLAGS += -static
  ifeq ($(BUILD),release)
    LDFLAGS += -mwindows
  endif
endif

# The page comes from web/shell.html and the browser glue from
# web/library.js. The assets and levels are compiled in, and saved files go
# to IndexedDB (IDBFS).
WEB_FILES := web/shell.html web/library.js
ifdef WEB
  LDFLAGS += -sUSE_GLFW=3 -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576 \
             -sENVIRONMENT=web -lidbfs.js \
             -sEXPORTED_FUNCTIONS=_main,_malloc,_free,_web_deliver_paste,_web_storage_ready \
             -sEXPORTED_RUNTIME_METHODS=HEAPF32 \
             --js-library web/library.js --shell-file web/shell.html
  # emcc optimizes the JavaScript at link time, and without an -O flag
  # there it ships the unoptimized runtime with its debug checks.
  ifeq ($(BUILD),release)
    LDFLAGS += -O2
  endif
endif

ifeq ($(WERROR),1)
  CFLAGS += -Werror
endif

FORMAT_FILES := $(shell find $(SRC_DIR) $(TEST_DIR) tools -name '*.[ch]' 2>/dev/null)

.PHONY: all run test web media social-preview level-tours enemy-pages site format format-check tidy install uninstall clean distclean help raylib

all: $(BIN)

$(BIN): $(OBJS) $(RAYLIB_DEP) $(if $(WEB),$(WEB_FILES))
	$(CC) $(LDFLAGS) $(OBJS) $(RAYLIB_LIBS) $(LDLIBS) -o $@

# Builds the game for browsers into build/release-web. Needs Emscripten's
# emcc on the PATH.
web:
	$(MAKE) CC=emcc BUILD=release

ASSETS      := $(sort $(wildcard assets/sprites/*.png assets/ui/*.png \
                 assets/sounds/*.ogg assets/sounds/*.mp3))
LEVEL_FILES := $(sort $(wildcard levels/*.txt))

# Writes every asset as a C byte array named ASSET_<FILE_NAME>, so
# assets/ui/panel_brown.png becomes ASSET_PANEL_BROWN_PNG.
$(GEN_DIR)/assets_data.h: $(ASSETS)
	@mkdir -p $(@D)
	@for f in $(ASSETS); do \
	  name=$$(basename "$$f" | tr 'a-z' 'A-Z' | tr -c 'A-Z0-9\n' '_'); \
	  echo "static const unsigned char ASSET_$$name[] = {"; \
	  od -An -v -tx1 "$$f" | sed -e 's/\([0-9a-f][0-9a-f]\)/0x\1,/g'; \
	  echo '};'; \
	done > $@

# Writes every built-in level as a NUL-terminated byte array, plus
# LEVEL_TEXTS listing them in file name order, and LEVEL_NAMES with their
# file names without .txt.
$(GEN_DIR)/levels_data.h: $(LEVEL_FILES) Makefile
	@mkdir -p $(@D)
	@{ i=0; for f in $(LEVEL_FILES); do \
	    echo "static const unsigned char LEVEL_$$i[] = {"; \
	    od -An -v -tx1 "$$f" | sed -e 's/\([0-9a-f][0-9a-f]\)/0x\1,/g'; \
	    echo '0x00};'; \
	    i=$$((i + 1)); \
	  done; \
	  echo 'static const unsigned char *const LEVEL_TEXTS[] = {'; \
	  i=0; for f in $(LEVEL_FILES); do echo "LEVEL_$$i,"; i=$$((i + 1)); done; \
	  echo '};'; \
	  echo 'static const char *const LEVEL_NAMES[] = {'; \
	  for f in $(LEVEL_FILES); do echo "\"$$(basename "$$f" .txt)\","; done; \
	  echo '};'; } > $@

$(BUILD_DIR)/$(SRC_DIR)/levels.o: $(GEN_DIR)/levels_data.h

$(FRONT_OBJS): CPPFLAGS += -I$(FRONT_DIR) $(RAYLIB_CFLAGS)
$(FRONT_OBJS): $(GEN_DIR)/assets_data.h | $(RAYLIB_HEADER)

# The capture build drives the game from scripts and records the README
# media. It uses the GIF encoder bundled with raylib's sources.
ifeq ($(CAPTURE),1)
  $(FRONT_OBJS): CPPFLAGS += -DPLATFORMER_CAPTURE -Itools -isystem $(RAYLIB_DIR)/src/external
endif

raylib: $(RAYLIB_DEP)

$(RAYLIB_DIR)/src/raylib.h:
	@mkdir -p $(RAYLIB_DIR)
	curl -fsSL $(RAYLIB_URL) | tar xz -C $(RAYLIB_DIR) --strip-components=1
	@touch $@

$(RAYLIB_DIR)/src/libraylib.a: | $(RAYLIB_DIR)/src/raylib.h
	$(MAKE) -C $(RAYLIB_DIR)/src MAKEFLAGS= CC=$(CC) \
		PLATFORM=$(if $(WEB),PLATFORM_WEB AR=emar,PLATFORM_DESKTOP) \
		RAYLIB_BUILD_MODE=RELEASE \
		$(if $(WINDOWS),OS=Windows_NT PLATFORM_SHELL=sh AR=$(patsubst %gcc,%ar,$(patsubst %gcc.exe,%ar.exe,$(CC))))

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(TEST_BINS): %$(EXE): %.o $(LIB_OBJS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

run: $(BIN)
	./$(BIN)

test: $(TEST_BINS)
	@set -e; for t in $(TEST_BINS); do echo "==> $$t"; ./$$t; done

# Re-records the screenshots and GIFs in docs/ by running the scripts in
# tools/media through a capture build. Needs a display.
MEDIA_SCRIPTS := $(sort $(wildcard tools/media/*.txt))

media:
	$(MAKE) CAPTURE=1 BUILD=release
	@for s in $(MEDIA_SCRIPTS); do \
	  args=$$(sed -n 's/^# args: *//p' "$$s"); \
	  ./build/release-capture/$(TARGET)$(EXE) $$args --capture "$$s" || exit 1; \
	done

# Renders the GitHub social preview into docs/ with the game's own renderer.
# Needs a display.
SOCIAL_BIN  := $(BUILD_DIR)/social_preview$(EXE)
SOCIAL_OBJS := $(LIB_OBJS) $(addprefix $(BUILD_DIR)/$(FRONT_DIR)/, \
                 render.o assets.o ui.o input.o web.o)

social-preview: $(SOCIAL_OBJS) $(RAYLIB_DEP)
	$(CC) $(filter-out -MMD -MP,$(CPPFLAGS)) -I$(FRONT_DIR) $(RAYLIB_CFLAGS) \
		$(CFLAGS) $(LDFLAGS) tools/social_preview.c $(SOCIAL_OBJS) \
		$(RAYLIB_LIBS) $(LDLIBS) -o $(SOCIAL_BIN)
	./$(SOCIAL_BIN) docs/social_preview.png

# Records a GIF of every built-in level into docs/levels: a bot plays each
# one from the start to the door without being hurt. Needs a display and
# raylib built by make. Built optimised even in debug, as the bot searches
# a lot of play.
TOURS_BIN := $(BUILD_DIR)/level_tours$(EXE)

level-tours: $(SOCIAL_OBJS) $(RAYLIB_DEP)
	$(CC) $(filter-out -MMD -MP,$(CPPFLAGS)) -I$(FRONT_DIR) $(RAYLIB_CFLAGS) \
		-isystem $(RAYLIB_DIR)/src/external \
		$(CFLAGS) -O2 $(LDFLAGS) tools/level_tours.c tools/autoplay.c \
		$(SOCIAL_OBJS) \
		$(RAYLIB_LIBS) $(LDLIBS) -o $(TOURS_BIN)
	@mkdir -p docs/levels
	./$(TOURS_BIN) docs/levels

# Writes the website's enemy pages into site/enemies/, with a clip of each
# enemy drawn by the game. Needs a display and raylib built by make.
ENEMY_PAGES_BIN := $(BUILD_DIR)/enemy_pages$(EXE)

enemy-pages: $(SOCIAL_OBJS) $(RAYLIB_DEP)
	$(CC) $(filter-out -MMD -MP,$(CPPFLAGS)) -I$(FRONT_DIR) $(RAYLIB_CFLAGS) \
		-isystem $(RAYLIB_DIR)/src/external \
		$(CFLAGS) $(LDFLAGS) tools/enemy_pages.c $(SOCIAL_OBJS) \
		$(RAYLIB_LIBS) $(LDLIBS) -o $(ENEMY_PAGES_BIN)
	@mkdir -p site/enemies
	./$(ENEMY_PAGES_BIN) site/enemies

# Assembles the GitHub Pages site in build/site from site/, the sprite and UI
# images it draws with, and the screenshots and GIFs in docs/. If make web
# has been run, the game itself goes in play/.
SITE_DIR := build/site
WEB_OUT  := build/release-web/$(TARGET)
# Tags the web build's file addresses, so each deploy bypasses old caches.
SITE_BUILD := $(or $(shell git rev-parse --short HEAD 2>/dev/null),$(shell date +%s))

site:
	rm -rf $(SITE_DIR)
	mkdir -p $(SITE_DIR)/assets $(SITE_DIR)/media
	cp -r site/. $(SITE_DIR)/
	cp -r assets/sprites assets/ui $(SITE_DIR)/assets/
	cp docs/*.png docs/*.gif $(SITE_DIR)/media/
	@set -e; if [ -f $(WEB_OUT).html ]; then \
	  mkdir -p $(SITE_DIR)/play; \
	  sed -E -e 's/__PLATFORMER_BUILD__/$(SITE_BUILD)/' \
	      -e 's/src="?$(TARGET)\.js"?/src="$(TARGET).js?v=$(SITE_BUILD)"/' \
	      $(WEB_OUT).html > $(SITE_DIR)/play/index.html; \
	  if ! grep -q 'src="$(TARGET).js?v=$(SITE_BUILD)"' $(SITE_DIR)/play/index.html || \
	     ! grep -q '"$(SITE_BUILD)"' $(SITE_DIR)/play/index.html; then \
	    echo "make site: could not stamp the build into play/index.html" >&2; \
	    exit 1; \
	  fi; \
	  cp $(WEB_OUT).js $(WEB_OUT).wasm $(SITE_DIR)/play/; \
	  echo "included the web build in play/ as version $(SITE_BUILD)"; \
	fi

format:
	$(CLANG_FORMAT) -i $(FORMAT_FILES)

format-check:
	$(CLANG_FORMAT) --dry-run --Werror $(FORMAT_FILES)

tidy: $(GEN_DIR)/assets_data.h $(GEN_DIR)/levels_data.h | $(RAYLIB_HEADER)
	clang-tidy $(SRCS) $(TEST_SRCS) -- $(filter-out -MMD -MP,$(CPPFLAGS)) -I$(FRONT_DIR) $(RAYLIB_CFLAGS) -std=c11

install: $(BIN)
	install -d $(DESTDIR)$(PREFIX)/bin
	install -m 755 $(BIN) $(DESTDIR)$(PREFIX)/bin/$(TARGET)

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/$(TARGET)

# Keeps the downloaded raylib; use distclean to remove it too.
clean:
	rm -rf build/debug* build/release* build/sanitize*

distclean:
	rm -rf build

help:
	@echo "Targets: all run test web media social-preview level-tours enemy-pages site raylib format format-check tidy install uninstall clean distclean help"
	@echo "Variables: BUILD=debug|release|sanitize CC=<compiler> WERROR=1 PREFIX=<path> CAPTURE=1"

-include $(DEPS)
