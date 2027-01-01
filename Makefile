PREFIX ?= $(HOME)/.local
BINDIR ?= $(PREFIX)/bin
APPDIR ?= $(PREFIX)/share/applications
BUILD ?= build
VERSION := $(shell cat VERSION)
LUA ?= lua5.5
TIMING ?= 1
export TIMING

# The timer needs Lua 5.5 with the bit and ffi modules that tam-moon installs.
# Without them, or with "make MAKE_TIMER=", the same stages run without
# progress lines, times, stall checks or the block on sudo and pkexec in tests.
ifneq ($(origin MAKE_TIMER),command line)
MAKE_TIMER  := $(LUA) $(CURDIR)/tools/make-timer.lua
ifneq ($(shell TAM_MAKE_STAGE_WAIT_FILE= $(MAKE_TIMER) wait true >/dev/null 2>&1 && echo yes),yes)
MAKE_TIMER  :=
ifeq ($(MAKELEVEL),0)
$(warning no timing, stall checks or root block: $(LUA) cannot load bit and ffi; install tam-moon)
endif
endif
endif
RUN_SESSION  = $(if $(MAKE_TIMER),$(MAKE_TIMER) session,sh -c 'shift; exec "$$@"' _)
RUN_STAGE    = $(if $(MAKE_TIMER),$(MAKE_TIMER) run,sh -c 'shift; exec "$$@"' _)
RUN_EACH     = $(if $(MAKE_TIMER),$(MAKE_TIMER) each,sh -c 'shift; for c; do sh -c "$$c" || exit 1; done' _)
# Build stages use every CPU, or share the jobs of an outer "make -j".
JOBS        ?= $(shell nproc)
PAR          = $(if $(findstring jobserver,$(MAKEFLAGS)),,-j$(JOBS))

# libtam and tam-atom come from these folders, never from a checkout beside
# this one, which may hold unfinished work.
PANE_DIR ?= ../tam-pane
LIBTAM_PREFIX ?= $(HOME)/.local
ATOM_PREFIX ?= $(HOME)/.local
LIBTAM_LIB ?= $(LIBTAM_PREFIX)/lib/libtam.a
ATOM_LIB ?= $(ATOM_PREFIX)/lib/libatom.a
LIBTAM_TUI_LIB ?= $(dir $(LIBTAM_LIB))libtam-tui.a
LIBTAM_ACTIONS_LIB ?= $(dir $(LIBTAM_LIB))libtam-actions.a
# Ta matches Compose sequences with libtam-keymap, beside libtam.a.
LIBTAM_KEYMAP_LIB ?= $(dir $(LIBTAM_LIB))libtam-keymap.a
LIBTAM_INCLUDE ?= $(LIBTAM_PREFIX)/include
ATOM_INCLUDE ?= $(ATOM_PREFIX)/include

CPPFLAGS += -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700 -Iinclude -Isrc -I$(ATOM_INCLUDE) -I$(LIBTAM_INCLUDE)
CFLAGS ?= -O2 -g
override CFLAGS += -std=c17 -Wall -Wextra -Wpedantic -Wshadow -Wvla
TUI_LIBS = $(LIBTAM_TUI_LIB) $(LIBTAM_ACTIONS_LIB) $(LIBTAM_KEYMAP_LIB) $(LIBTAM_LIB)
LDLIBS += $(ATOM_LIB) $(TUI_LIBS) -lm

ENGINE = lex parse eval func vars format
CORE = calc binds tui
UI = app keys simple scientific graph formula plot view2d plot1d plot2d \
     plot3d mathdisplay palette history
ENGINE_OBJ = $(addprefix $(BUILD)/engine/,$(addsuffix .o,$(ENGINE)))
CORE_OBJ = $(addprefix $(BUILD)/,$(addsuffix .o,$(CORE)))
UI_OBJ = $(addprefix $(BUILD)/ui/,$(addsuffix .o,$(UI)))

all:
	+@$(RUN_SESSION) "tam-math: all" $(MAKE) --no-print-directory _all

_all:
	@$(RUN_STAGE) "Build tam-math" $(MAKE) $(PAR) --no-print-directory $(BUILD)/tam-math

$(BUILD)/tam-math: $(BUILD)/main.o $(CORE_OBJ) $(UI_OBJ) $(ENGINE_OBJ) $(ATOM_LIB) $(TUI_LIBS)
	$(CC) $(LDFLAGS) -o $@ $(BUILD)/main.o $(CORE_OBJ) $(UI_OBJ) $(ENGINE_OBJ) $(LDLIBS)

$(BUILD)/%.o: src/%.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c -o $@ $<

$(BUILD)/main.o: CPPFLAGS += -DTAM_MATH_VERSION='"$(VERSION)"'
$(BUILD)/main.o: VERSION

$(BUILD)/test-engine: tests/test_engine.c $(ENGINE_OBJ) $(LIBTAM_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(ENGINE_OBJ) $(LIBTAM_LIB) -lm

$(BUILD)/test-ui: tests/test_ui.c $(CORE_OBJ) $(UI_OBJ) $(ENGINE_OBJ) $(ATOM_LIB) $(TUI_LIBS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(CORE_OBJ) $(UI_OBJ) $(ENGINE_OBJ) $(LDLIBS)

$(BUILD)/test-tui: tests/test_tui.c $(CORE_OBJ) $(UI_OBJ) $(ENGINE_OBJ) $(ATOM_LIB) $(TUI_LIBS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(CORE_OBJ) $(UI_OBJ) $(ENGINE_OBJ) $(LDLIBS)

$(BUILD)/test-pty: tests/test_pty.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< -lutil

test:
	+@$(RUN_SESSION) "tam-math: test" $(MAKE) --no-print-directory _test

_test:
	@$(RUN_STAGE) "Build tam-math and test binaries" $(MAKE) $(PAR) --no-print-directory $(BUILD)/tam-math $(BUILD)/test-engine $(BUILD)/test-ui $(BUILD)/test-tui $(BUILD)/test-pty
	@$(RUN_STAGE) "Engine unit tests" $(BUILD)/test-engine
	@mkdir -p $(BUILD)/renders
	@$(RUN_STAGE) "UI unit tests" $(BUILD)/test-ui $(BUILD)/renders
	@$(RUN_STAGE) "TUI unit tests" $(BUILD)/test-tui
	@$(RUN_STAGE) "PTY tests" $(BUILD)/test-pty $(BUILD)/tam-math
	@$(RUN_STAGE) "CLI tests" sh tests/cli.sh $(BUILD)/tam-math $(VERSION)

# A real window on a headless tam-pane; skipped without a tam-pane build.
headless:
	+@$(RUN_SESSION) "tam-math: headless" $(MAKE) --no-print-directory _headless

_headless:
	@$(RUN_STAGE) "Build tam-math" $(MAKE) $(PAR) --no-print-directory $(BUILD)/tam-math
	@$(RUN_STAGE) "Headless compositor check" sh tests/headless.sh $(BUILD)/tam-math $(PANE_DIR)/build/tam-pane

sanitize:
	+@$(RUN_SESSION) "tam-math: sanitize" $(MAKE) --no-print-directory _sanitize

_sanitize:
	+@$(MAKE) --no-print-directory BUILD=build/sanitize \
	  CFLAGS='-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer' \
	  LDFLAGS='-fsanitize=address,undefined' _test

install:
	+@$(RUN_SESSION) "tam-math: install" $(MAKE) --no-print-directory _install

_install:
	@$(RUN_STAGE) "Build tam-math" $(MAKE) $(PAR) --no-print-directory $(BUILD)/tam-math
	@$(RUN_STAGE) "Install tam-math" sh -c 'install -Dm755 "$$1" "$$2" && install -Dm644 "$$3" "$$4"' _ \
	  "$(BUILD)/tam-math" "$(DESTDIR)$(BINDIR)/tam-math" tam-math.desktop "$(DESTDIR)$(APPDIR)/tam-math.desktop"

uninstall:
	+@$(RUN_SESSION) "tam-math: uninstall" $(MAKE) --no-print-directory _uninstall

_uninstall:
	@$(RUN_STAGE) "Uninstall tam-math" rm -f "$(DESTDIR)$(BINDIR)/tam-math" "$(DESTDIR)$(APPDIR)/tam-math.desktop"

clean:
	+@$(RUN_SESSION) "tam-math: clean" $(MAKE) --no-print-directory _clean

_clean:
	@$(RUN_STAGE) "Remove build output" rm -rf build

.PHONY: all _all test _test headless _headless sanitize _sanitize install _install uninstall _uninstall clean _clean

-include $(ENGINE_OBJ:.o=.d) $(CORE_OBJ:.o=.d) $(UI_OBJ:.o=.d) $(BUILD)/main.d
