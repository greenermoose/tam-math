PREFIX ?= $(HOME)/.local
BINDIR ?= $(PREFIX)/bin
APPDIR ?= $(PREFIX)/share/applications
BUILD ?= build
VERSION := $(shell cat VERSION)

# libtam and tam-atom: the sibling checkout's build when there is one,
# otherwise the development install in ~/.local.
LIBTAM_DIR ?= ../libtam
ATOM_DIR ?= ../tam-atom
PANE_DIR ?= ../tam-pane
LIBTAM_PREFIX ?= $(HOME)/.local
ATOM_PREFIX ?= $(HOME)/.local
LIBTAM_LIB ?= $(or $(wildcard $(LIBTAM_PREFIX)/lib/libtam.a),$(LIBTAM_DIR)/build/libtam.a)
ATOM_LIB ?= $(or $(wildcard $(ATOM_DIR)/build/libatom.a),$(ATOM_PREFIX)/lib/libatom.a)
LIBTAM_INCLUDE ?= $(if $(wildcard $(LIBTAM_PREFIX)/include/tam.h),$(LIBTAM_PREFIX)/include,$(LIBTAM_DIR)/include)
ATOM_INCLUDE ?= $(if $(filter $(ATOM_DIR)/build/libatom.a,$(ATOM_LIB)),$(ATOM_DIR)/include -I$(ATOM_DIR)/build/include,$(ATOM_PREFIX)/include)

CPPFLAGS += -D_XOPEN_SOURCE=700 -Iinclude -Isrc -I$(ATOM_INCLUDE) -I$(LIBTAM_INCLUDE)
CFLAGS ?= -O2 -g
override CFLAGS += -std=c17 -Wall -Wextra -Wpedantic -Wshadow -Wvla
LDLIBS += $(ATOM_LIB) $(LIBTAM_LIB) -lm

ENGINE = lex parse eval func vars format
UI = app keys simple scientific graph formula plot view2d plot1d plot2d \
     plot3d mathdisplay palette history
ENGINE_OBJ = $(addprefix $(BUILD)/engine/,$(addsuffix .o,$(ENGINE)))
UI_OBJ = $(addprefix $(BUILD)/ui/,$(addsuffix .o,$(UI)))

all: $(BUILD)/tam-math

$(BUILD)/tam-math: $(BUILD)/main.o $(UI_OBJ) $(ENGINE_OBJ) $(ATOM_LIB) $(LIBTAM_LIB)
	$(CC) $(LDFLAGS) -o $@ $(BUILD)/main.o $(UI_OBJ) $(ENGINE_OBJ) $(LDLIBS)

$(BUILD)/%.o: src/%.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c -o $@ $<

$(BUILD)/main.o: CPPFLAGS += -DTAM_MATH_VERSION='"$(VERSION)"'
$(BUILD)/main.o: VERSION

$(BUILD)/test-engine: tests/test_engine.c $(ENGINE_OBJ) $(LIBTAM_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(ENGINE_OBJ) $(LIBTAM_LIB) -lm

$(BUILD)/test-ui: tests/test_ui.c $(UI_OBJ) $(ENGINE_OBJ) $(ATOM_LIB) $(LIBTAM_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(UI_OBJ) $(ENGINE_OBJ) $(LDLIBS)

test: $(BUILD)/tam-math $(BUILD)/test-engine $(BUILD)/test-ui
	$(BUILD)/test-engine
	@mkdir -p $(BUILD)/renders
	$(BUILD)/test-ui $(BUILD)/renders
	sh tests/cli.sh $(BUILD)/tam-math $(VERSION)

# A real window on a headless tam-pane; skipped without a tam-pane build.
headless: $(BUILD)/tam-math
	sh tests/headless.sh $(BUILD)/tam-math $(PANE_DIR)/build/tam-pane

sanitize:
	$(MAKE) BUILD=build/sanitize \
	  CFLAGS='-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer' \
	  LDFLAGS='-fsanitize=address,undefined' test

install: $(BUILD)/tam-math
	install -Dm755 $(BUILD)/tam-math $(DESTDIR)$(BINDIR)/tam-math
	install -Dm644 tam-math.desktop $(DESTDIR)$(APPDIR)/tam-math.desktop

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/tam-math $(DESTDIR)$(APPDIR)/tam-math.desktop

clean:
	rm -rf build

.PHONY: all test headless sanitize install uninstall clean

-include $(ENGINE_OBJ:.o=.d) $(UI_OBJ:.o=.d) $(BUILD)/main.d
