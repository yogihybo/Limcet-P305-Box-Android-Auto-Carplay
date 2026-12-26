# ==============================================================================
# custom_ui Makefile
#
# Primary Targets:
#   - ui                  : LVGL 9 GUI + Hardware Abstraction Layer + BlueZ Client
#   - androidauto-sidecar : Micro-AAP C sidecar (Nanopb + OpenSSL + ALSA)
#   - carplay-sidecar     : CarPlay projection sidecar daemon
# ==============================================================================

ARKMICRO_DIR         ?= $(abspath $(CURDIR)/../../linux-arkmicro)
BUILDROOT_OUTPUT_DIR ?= $(ARKMICRO_DIR)/buildroot/output
BUILDROOT_STAGING    ?= $(BUILDROOT_OUTPUT_DIR)/staging
CROSS_COMPILE        ?= $(BUILDROOT_OUTPUT_DIR)/host/bin/arm-buildroot-linux-gnueabihf-

CXX           := $(CROSS_COMPILE)g++
CC            := $(CROSS_COMPILE)gcc
BUILD_DIR     := build

LVGL_DIR      := third_party/lvgl
INCLUDES      := -I. -Isrc -Iinclude -I$(LVGL_DIR)
CXXFLAGS      := -std=c++17 -Wall -Wextra -O2 -MMD -MP $(INCLUDES)
CFLAGS        := -Wall -Wextra -O2 -MMD -MP $(INCLUDES)
LDFLAGS       := -s
LIBS          := -lpthread

# D-Bus configuration from Buildroot staging sysroot
DBUS_INCLUDES := -I$(BUILDROOT_STAGING)/usr/include/dbus-1.0 -I$(BUILDROOT_STAGING)/usr/lib/dbus-1.0/include
DBUS_LIBS     := -L$(BUILDROOT_STAGING)/usr/lib -ldbus-1

# --- LVGL Sources ---
LVGL_SRCS     := $(shell find $(LVGL_DIR)/src -name '*.c')
LVGL_OBJS     := $(patsubst $(LVGL_DIR)/%.c,$(BUILD_DIR)/lvgl-obj/%.o,$(LVGL_SRCS))

# --- Main custom_ui Binary ---
UI_TARGET     := $(BUILD_DIR)/custom_ui
UI_SRCS       := $(filter-out src/androidauto/% src/ui/icons.cpp src/ui/icons_m3.cpp,$(shell find src -name '*.cpp'))
UI_OBJS       := $(patsubst src/%.cpp,$(BUILD_DIR)/ui-obj/%.o,$(UI_SRCS))
UI_C_SRCS     := $(filter-out src/androidauto/%,$(shell find src -name '*.c'))
UI_C_OBJS     := $(patsubst src/%.c,$(BUILD_DIR)/ui-obj/%.o,$(UI_C_SRCS))

# --- CarPlay Sidecar Binary ---
SIDECAR_TARGET   := $(BUILD_DIR)/carplay-sidecar
SIDECAR_SRCS     := $(shell find carplay -name '*.cpp')
SIDECAR_OBJS     := $(patsubst carplay/%.cpp,$(BUILD_DIR)/sidecar-obj/%.o,$(SIDECAR_SRCS))
SIDECAR_INCLUDES := -Icarplay

# --- Android Auto Sidecar Target ---
ANDROIDAUTO_SIDECAR_TARGET := $(BUILD_DIR)/androidauto-sidecar

# ==============================================================================
# Rules & Targets
# ==============================================================================

# --- Video decoder, a separate program. Uses the open Hantro driver in our kernel. ---
VIDEO_DECODER_TARGET := $(BUILD_DIR)/video-decoder
VIDEO_DECODER_SRCS := video_decoder.c decode_v4l2.c h264.c
VIDEO_DECODER_FLAGS := -isystem video_decoder/kernel-headers

.PHONY: all clean ui carplay-sidecar androidauto-sidecar ladspa-eq

all: ui carplay-sidecar androidauto-sidecar ladspa-eq

ui: $(UI_TARGET) $(BUILD_DIR)/hal.conf $(BUILD_DIR)/default_settings.conf androidauto-sidecar
carplay-sidecar: $(SIDECAR_TARGET)
androidauto-sidecar: $(ANDROIDAUTO_SIDECAR_TARGET) $(VIDEO_DECODER_TARGET) $(BUILD_DIR)/video-play $(BUILD_DIR)/hal.conf $(BUILD_DIR)/alsa/alsa.conf

# --- System-wide EQ/Loudness LADSPA plugin ---
# Hosted via ALSA's own built-in "type ladspa" PCM plugin (confirmed
# compiled directly into this target's libasound.so, no separate staged
# module needed for the hosting mechanism itself -- see
# image/rootfs/etc/asound.conf's own comment). Real, plain-C
# shared library, zero dependency beyond the vendored ladspa.h (a single,
# stable, 20+ year old interface header, not a build/runtime dependency
# on any actual LADSPA SDK or plugin collection). See
# ladspa_eq/carpi_eq.c's own header comment for the full design
# reasoning (why a params file instead of ALSA controls, why inserted at
# dmix rather than per-source).
LADSPA_EQ_TARGET := $(BUILD_DIR)/ladspa/carpi_eq.so
ladspa-eq: $(LADSPA_EQ_TARGET)

$(LADSPA_EQ_TARGET): ladspa_eq/carpi_eq.c ladspa_eq/ladspa.h
	@mkdir -p $(dir $@)
	$(CC) -shared -fPIC -O2 -Wall -Wextra -Iladspa_eq -o $@ ladspa_eq/carpi_eq.c -lm
	@echo "Built $@"

# Staged runtime configuration files
$(BUILD_DIR)/hal.conf: etc/hal.conf
	@mkdir -p $(dir $@)
	cp $< $@

$(BUILD_DIR)/default_settings.conf: etc/default_settings.conf
	@mkdir -p $(dir $@)
	cp $< $@

$(BUILD_DIR)/alsa/alsa.conf: $(shell find etc/alsa -type f)
	@mkdir -p $(dir $@)
	cp -a etc/alsa/. $(BUILD_DIR)/alsa/

# --- Main UI Target ---
$(UI_TARGET): $(UI_OBJS) $(UI_C_OBJS) $(LVGL_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(LDFLAGS) -o $@ $^ $(DBUS_LIBS) $(LIBS)
	@echo "Built $@"

# Build revision for Settings -> System Information. build/git_rev.h is
# rewritten only when the revision actually changes, so an unchanged tree
# doesn't recompile/relink on every make.
# Pass GIT_REV=... to skip asking git (the image builder does).
ifndef GIT_REV
GIT_REV := $(shell git describe --always --dirty 2>/dev/null || echo unknown)
endif

$(BUILD_DIR)/git_rev.h: FORCE
	@mkdir -p $(dir $@)
	@echo '#define CUSTOM_UI_GIT_REV "$(GIT_REV)"' > $@.tmp
	@cmp -s $@.tmp $@ || mv $@.tmp $@
	@rm -f $@.tmp

$(BUILD_DIR)/ui-obj/core/build_info.o: src/core/build_info.cpp $(BUILD_DIR)/git_rev.h
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -I$(BUILD_DIR) -c -o $@ $<

# Files requiring D-Bus client headers
$(BUILD_DIR)/ui-obj/hal/bluez_aa_profile.o: src/hal/bluez_aa_profile.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(DBUS_INCLUDES) -c -o $@ $<

$(BUILD_DIR)/ui-obj/hal/ble_cts.o: src/hal/ble_cts.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(DBUS_INCLUDES) -c -o $@ $<

$(BUILD_DIR)/ui-obj/hal/bluetooth.o: src/hal/bluetooth.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(DBUS_INCLUDES) -c -o $@ $<

$(BUILD_DIR)/ui-obj/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD_DIR)/ui-obj/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/lvgl-obj/%.o: $(LVGL_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

# --- Micro-AAP Sidecar Target ---
# Real fix (2026-08-30): this target's own file path was previously
# marked .PHONY -- a real anti-pattern, not a deliberate "always
# rebuild" choice. .PHONY means Make never checks this file's
# timestamp at all, so `androidauto-sidecar`/`all` could never tell
# whether the staged copy was actually current; every build silently
# re-ran the full recursive sub-make and re-copied unconditionally,
# and anything depending on this target's mtime downstream would see
# it as perpetually "just rebuilt." FORCE (a genuinely phony dummy
# target, not this real file) still forces re-entry into the recursive
# sub-make every time -- unavoidable, since micro_aap's own staleness
# can't be known without invoking it -- but that sub-make already does
# real dependency tracking internally (confirmed: reports "Nothing to
# be done" when genuinely current), and the final copy is now only
# performed, with output, when the sub-build's own result is actually
# newer than what's already staged.
.PHONY: FORCE
FORCE:

$(ANDROIDAUTO_SIDECAR_TARGET): FORCE
	@mkdir -p $(dir $@)
	$(MAKE) -C micro_aap BUILDROOT_OUTPUT_DIR=$(BUILDROOT_OUTPUT_DIR)
	@if [ micro_aap/build/micro-androidauto-sidecar -nt $@ ] || [ ! -e $@ ]; then \
		cp -f micro_aap/build/micro-androidauto-sidecar $@; \
		echo "Staged micro-androidauto-sidecar -> $@"; \
	else \
		echo "$@ already up to date"; \
	fi

$(VIDEO_DECODER_TARGET): $(addprefix video_decoder/,$(VIDEO_DECODER_SRCS)) $(wildcard video_decoder/*.h)
	@mkdir -p $(dir $@)
	$(CROSS_COMPILE)gcc -std=gnu11 -Wall -Wextra -Os -s -o $@ \
		$(addprefix video_decoder/,$(VIDEO_DECODER_SRCS)) $(VIDEO_DECODER_FLAGS)
	@echo "Built $@"

$(BUILD_DIR)/video-play: video_decoder/video_play.c video_decoder/video_protocol.h
	@mkdir -p $(dir $@)
	$(CROSS_COMPILE)gcc -std=gnu11 -Wall -Wextra -Os -s -o $@ $<

# --- CarPlay Sidecar Target ---
$(SIDECAR_TARGET): $(SIDECAR_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LIBS)
	@echo "Built $@"

$(BUILD_DIR)/sidecar-obj/%.o: carplay/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(SIDECAR_INCLUDES) -c -o $@ $<

# --- Clean Target ---
clean:
	rm -rf $(BUILD_DIR)
	$(MAKE) -C micro_aap clean

-include $(shell find $(BUILD_DIR) -name '*.d' 2>/dev/null)

# --- README picture of the System Information page, drawn on the PC. See tools/ui-screenshot/README.md ---
comma     := ,
SHOT_DIR  := ../tools/ui-screenshot
SHOT_OUT  ?= ../docs/images/system-info.png
QEMU_ARM  ?= qemu-arm-static
VERSION   ?= $(GIT_REV)
SHOT_WRAP := open fopen popen pclose system uname _ZN4core13build_git_revEv _ZN3hal21get_mcu_board_variantEv _ZN3hal15get_mcu_versionB5cxx11Ev
SHOT_DEFS  = -DKERNEL_VERSION='"$(shell cat $(ARKMICRO_DIR)/kernel/build/include/config/kernel.release)"' \
             -DBLUEZ_VERSION='"$(shell sed -n 's|.*/bluez-\([0-9.]*\)\.tar\.xz$$|\1|p' ../tools/build-bluez.sh)"'

.PHONY: screenshot
screenshot: $(UI_OBJS) $(UI_C_OBJS) $(LVGL_OBJS)
	$(CXX) $(filter-out -MMD -MP,$(CXXFLAGS)) $(SHOT_DEFS) $(addprefix -Wl$(comma)--wrap=,$(SHOT_WRAP)) -o $(BUILD_DIR)/ui-screenshot \
		$(SHOT_DIR)/main.cpp $(filter-out %/main.o,$(UI_OBJS)) $(UI_C_OBJS) $(LVGL_OBJS) $(DBUS_LIBS) $(LIBS)
	$(QEMU_ARM) -L $(BUILDROOT_OUTPUT_DIR)/target $(BUILD_DIR)/ui-screenshot "$(VERSION)" $(BUILD_DIR)/screenshot.ppm
	python3 $(SHOT_DIR)/ppm2png.py $(BUILD_DIR)/screenshot.ppm $(SHOT_OUT)
