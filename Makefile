# Settlers II Gold recompilation.
#
#   make GAME=/path/to/settlers2    recompile S2.EXE from that directory and build
#   make run GAME=/path/to/settlers2
#
# GAME must contain S2.EXE and the game data (DATA/, GFX/, ...). Nothing
# from the game is part of this repository.
#
# The binary holds the code of one S2.EXE. To keep builds of two game
# versions side by side, give the second its own directories:
#   make GAME=orig-en GEN=gen/en BUILD=build/en

GAME ?= orig
GEN ?= gen
BUILD ?= build
BIN := $(BUILD)/resettlered

# Python is only needed for the developer tools (tools/addrmap.py, peek.py,
# logo.py) and for recomp-check; `make setup` makes their venv.
PYTHON ?= python3
VENV := .venv
PY := $(VENV)/bin/python
VENV_STAMP := $(VENV)/.capstone

CC ?= cc
OPT ?= -O2
CFLAGS ?= $(OPT) -g
CFLAGS += -std=gnu11 -fno-strict-aliasing -fwrapv -MMD -MP -Iruntime
WARN := -Wall -Wextra -Wno-unused-parameter
# Generated code: labels and temporaries are emitted generously.
GEN_WARN := -w

# SDL3: pkg-config when available, else the bundled headers plus the
# system library.
SDL_CFLAGS := $(shell pkg-config --cflags sdl3 2>/dev/null)
SDL_LIBS := $(shell pkg-config --libs sdl3 2>/dev/null)
ifeq ($(strip $(SDL_LIBS)),)
SDL_CFLAGS := -Ithird_party/SDL3/include
SDL_LIBS := $(firstword $(wildcard /usr/lib64/libSDL3.so.0 /usr/lib/x86_64-linux-gnu/libSDL3.so.0 /usr/lib/libSDL3.so.0) -lSDL3)
endif

RT_SRCS := $(wildcard runtime/*.c)
ifneq ($(findstring mingw,$(shell $(CC) -dumpmachine 2>/dev/null)),)
# MSYS2 UCRT64 (docs/porting.md). Its Python comes with capstone from
# pacman, which pip would have to compile, so the venv sees system packages.
RT_SRCS := $(filter-out runtime/host_posix.c,$(RT_SRCS))
LIBS := $(SDL_LIBS)
# localtime_r
CFLAGS += -D_POSIX_THREAD_SAFE_FUNCTIONS
VENV_FLAGS := --system-site-packages
SDL_DLL := $(BUILD)/SDL3.dll
SDL_DLL_SRC := $(firstword $(wildcard $(shell pkg-config --variable=prefix sdl3 2>/dev/null)/bin/SDL3.dll))
BIN := $(BIN).exe
EXE := .exe
# next to the program, where runtime/music.c looks
SOUNDFONT_DIR ?= $(BUILD)/soundfonts
else
RT_SRCS := $(filter-out runtime/host_win32.c,$(RT_SRCS))
LIBS := $(SDL_LIBS) -lm -lpthread
endif

GAME_EXE := $(firstword $(wildcard $(GAME)/S2.EXE $(GAME)/s2.exe $(GAME)/S2.exe))

# module_static.c links gen/ in; module_tcc.c compiles it at start
RT_SRCS := $(filter-out runtime/module_tcc.c,$(RT_SRCS))
RT_OBJS := $(RT_SRCS:runtime/%.c=$(BUILD)/rt/%.o)

RECOMP := $(BUILD)/recomp/recomp$(EXE)
RC_OBJS := $(patsubst %.c,$(BUILD)/%.o,$(wildcard recomp/*.c))
CS_OBJS := $(patsubst %.c,$(BUILD)/%.o,$(wildcard third_party/capstone/*.c third_party/capstone/arch/X86/*.c))
CS_FLAGS := -DCAPSTONE_HAS_X86 -DCAPSTONE_USE_SYS_DYN_MEM -Ithird_party/capstone/include

# The program that compiles the game code with TinyCC when it starts
# (docs/launcher.md): no gen/ linked in, the files TinyCC reads in tcc/.
TCC_BIN := $(BUILD)/resettlered-tcc$(suffix $(BIN))
TCC_OBJS := $(filter-out $(BUILD)/rt/module_static.o,$(RT_OBJS)) $(BUILD)/rt/module_tcc.o $(BUILD)/third_party/libtcc.o
TCC_DIR := $(BUILD)/tcc
TCC_STAMP := $(TCC_DIR)/.stamp
TCC_FILES := $(wildcard third_party/tinycc/include/*.h runtime/tcclibc/*.h runtime/*.h \
    third_party/tinycc/lib/*.c) $(shell find patches -name '*.[ch]')
# Nuked OPL3 (LGPL 2.1), the FM synthesizer
OPL_OBJ := $(BUILD)/third_party/opl3.o

# Mods: every directory in mods/, or the ones MODS names ("make MODS=" for
# none). mods.list changes with the selection so the game is relinked.
MODS ?= $(notdir $(patsubst %/.,%,$(wildcard mods/*/.)))
MOD_SRCS := $(foreach m,$(MODS),$(wildcard mods/$(m)/*.c))
MOD_OBJS := $(MOD_SRCS:mods/%.c=$(BUILD)/mods/%.o)
MOD_LIST := $(BUILD)/mods.list

# The git revision, shown on the main menu; "+" marks changes not committed.
# version.h is rewritten only when the text changes.
REV := $(shell git rev-parse --short HEAD 2>/dev/null)
REV := $(if $(REV),$(REV)$(if $(shell git status --porcelain --untracked-files=no 2>/dev/null),+),dev)
VERSION_H := $(BUILD)/version.h

# Targets that do not build skip the generated source list, so they work
# without a game directory.
NOBUILD_GOALS := clean distclean setup soundfont recomp-check
ifeq ($(filter-out $(NOBUILD_GOALS),$(or $(MAKECMDGOALS),all)),)
else
-include $(GEN)/files.mk
endif
GEN_OBJS := $(GEN_SRCS:$(GEN)/%.c=$(BUILD)/gen/%.o) $(GEN_ASM:$(GEN)/%.S=$(BUILD)/gen/%.o)
# Fixes for the recompiled executable (config "patches"), built like mods
PATCH_SRCS := $(if $(PATCH_DIR),$(wildcard $(PATCH_DIR)/*.c))
PATCH_OBJS := $(PATCH_SRCS:%.c=$(BUILD)/%.o)

SOUNDFONT_DIR ?= $(HOME)/.local/share/soundfonts
SOUNDFONT_URL := https://github.com/mrbumpy409/GeneralUser-GS/raw/main/GeneralUser-GS.sf2

# The window icon: the pictures tools/logo.py drew, as C data in the program
ICON_PNGS := $(wildcard assets/icon-*.png)
ICON_OBJ := $(BUILD)/icon.o

# Maps that come with ReSettlered go next to the program (patches/s2/maps.c)
MAP_SRCS := $(wildcard maps/*.SWD)
MAP_OUT := $(MAP_SRCS:maps/%=$(BUILD)/maps/%)

.PHONY: all run clean distclean setup soundfont tcc recomp-check FORCE
all: $(BIN) $(MAP_OUT) $(SDL_DLL)

# Windows looks for DLLs next to the program first
$(SDL_DLL): $(SDL_DLL_SRC)
	@test -n "$<" || { echo "SDL3.dll not found; install mingw-w64-ucrt-x86_64-sdl3"; exit 1; }
	@mkdir -p $(dir $@)
	cp $< $@

$(BUILD)/maps/%: maps/%
	@mkdir -p $(dir $@)
	cp $< $@

setup: $(VENV_STAMP)

$(VENV_STAMP):
	$(PYTHON) -m venv $(VENV_FLAGS) $(VENV)
	$(VENV)/bin/pip install --quiet capstone
	touch $@

# Which S2.EXE gen/ was made from. An executable from another directory may
# be older than gen/, so its date alone would not trigger a new recompile.
GAME_STAMP := $(GEN)/game.path
$(GAME_STAMP): FORCE
	@mkdir -p $(GEN)
	@echo '$(abspath $(GAME_EXE))' | cmp -s - $@ || echo '$(abspath $(GAME_EXE))' > $@

# Rebuilding files.mk makes GNU make restart with the new source list.
$(GEN)/files.mk: $(RECOMP) $(wildcard config/*.json) $(GAME_EXE) $(GAME_STAMP)
	@test -n "$(GAME_EXE)" || { echo "No S2.EXE in GAME=$(GAME). Run: make GAME=/path/to/settlers2"; exit 1; }
	$(RECOMP) $(GAME) -o $(GEN)

# The recompiler (recomp/, with Capstone 5.0.7 for x86) runs on the build
# machine; the launcher will carry the same code.
$(RECOMP): $(RC_OBJS) $(CS_OBJS)
	$(CC) -o $@ $^

$(BUILD)/recomp/%.o: recomp/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(WARN) $(CS_FLAGS) -c -o $@ $<

$(BUILD)/third_party/capstone/%.o: third_party/capstone/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -w $(CS_FLAGS) -Ithird_party/capstone -c -o $@ $<

# The recompiler in C must write the same gen/ as tools/recomp.py, which
# stays as the reference until every version has been compared.
RC_CHECK := $(BUILD)/recomp-check
recomp-check: $(RECOMP) $(VENV_STAMP)
	rm -rf $(RC_CHECK)
	mkdir -p $(RC_CHECK)/c $(RC_CHECK)/py
	cd $(RC_CHECK)/c && $(abspath $(RECOMP)) $(abspath $(GAME)) -o gen -c $(abspath config) > /dev/null
	cd $(RC_CHECK)/py && $(abspath $(PY)) $(abspath tools/recomp.py) $(abspath $(GAME)) -o gen -c $(abspath config) > /dev/null
	diff -r $(RC_CHECK)/c/gen $(RC_CHECK)/py/gen
	@echo "recomp-check: identical"

$(BIN): $(RT_OBJS) $(OPL_OBJ) $(ICON_OBJ) $(GEN_OBJS) $(PATCH_OBJS) $(MOD_OBJS) $(MOD_LIST)
	$(CC) -o $@ $(filter %.o,$^) $(LIBS)

tcc: $(TCC_BIN) $(TCC_STAMP) $(MAP_OUT) $(SDL_DLL)

$(TCC_BIN): $(TCC_OBJS) $(OPL_OBJ) $(ICON_OBJ)
	$(CC) -o $@ $^ $(LIBS)

$(BUILD)/third_party/libtcc.o: third_party/tinycc/libtcc.c $(wildcard third_party/tinycc/*.[ch]) | $(BUILD)/third_party
	$(CC) $(CFLAGS) -w -Ithird_party/tinycc -c -o $@ $<

$(TCC_STAMP): $(TCC_FILES)
	rm -rf $(TCC_DIR)
	mkdir -p $(TCC_DIR)/include $(TCC_DIR)/runtime $(TCC_DIR)/lib
	cp third_party/tinycc/include/*.h runtime/tcclibc/*.h $(TCC_DIR)/include/
	cp runtime/*.h $(TCC_DIR)/runtime/
	cp third_party/tinycc/lib/*.c $(TCC_DIR)/lib/
	cp -R patches $(TCC_DIR)/
	touch $@

$(MOD_LIST): FORCE
	@mkdir -p $(BUILD)
	@echo '$(strip $(MODS))' | cmp -s - $@ || echo '$(strip $(MODS))' > $@
	@$(foreach m,$(MODS),test -d mods/$(m) || { echo "MODS: no directory mods/$(m)"; exit 1; };)

$(VERSION_H): FORCE
	@mkdir -p $(BUILD)
	@echo '#define RESETTLERED_REV "$(REV)"' | cmp -s - $@ || echo '#define RESETTLERED_REV "$(REV)"' > $@

$(BUILD)/rt/version.o: $(VERSION_H)
$(BUILD)/rt/version.o: CFLAGS += -I$(BUILD)

$(BUILD)/icon.c: $(ICON_PNGS) tools/pngtoc.py
	@mkdir -p $(BUILD)
	$(PYTHON) tools/pngtoc.py $(ICON_PNGS) > $@

$(ICON_OBJ): $(BUILD)/icon.c
	$(CC) $(CFLAGS) $(WARN) -c -o $@ $<

$(BUILD)/rt/%.o: runtime/%.c | $(BUILD)/rt
	$(CC) $(CFLAGS) $(WARN) $(SDL_CFLAGS) -c -o $@ $<

$(BUILD)/gen/%.o: $(GEN)/%.c | $(BUILD)/gen
	$(CC) $(CFLAGS) $(GEN_WARN) -c -o $@ $<

$(BUILD)/mods/%.o: mods/%.c $(GEN)/files.mk
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(WARN) -I$(GEN) $(if $(PATCH_ADDR),-I$(PATCH_ADDR)) -c -o $@ $<

$(BUILD)/patches/%.o: patches/%.c $(GEN)/files.mk
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(WARN) -I$(GEN) $(if $(PATCH_ADDR),-I$(PATCH_ADDR)) -c -o $@ $<

$(OPL_OBJ): third_party/nuked-opl3/opl3.c | $(BUILD)/third_party
	$(CC) $(CFLAGS) -w -c -o $@ $<

$(BUILD)/gen/imagedata.o: $(GEN)/imagedata.S $(GEN)/image.bin | $(BUILD)/gen
	$(CC) -c -Wa,-I$(GEN) -o $@ $<

$(BUILD)/rt $(BUILD)/gen $(BUILD)/third_party:
	mkdir -p $@

# Music needs a General MIDI SoundFont; this fetches GeneralUser GS
# (free, see its documentation/LICENSE.txt) to where the runtime looks.
soundfont:
	mkdir -p $(SOUNDFONT_DIR)
	curl -L -o $(SOUNDFONT_DIR)/GeneralUser-GS.sf2 $(SOUNDFONT_URL)

run: all
	./$(BIN) -g $(GAME)

clean:
	rm -rf $(BUILD)

distclean: clean
	rm -rf $(GEN) $(VENV)

-include $(RC_OBJS:.o=.d) $(RT_OBJS:.o=.d) $(OPL_OBJ:.o=.d) $(GEN_OBJS:.o=.d) $(PATCH_OBJS:.o=.d) $(MOD_OBJS:.o=.d)
