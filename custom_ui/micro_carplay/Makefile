# CarPlay, a small program like micro_aap. Not tried with a real iPhone yet, see README.md.
#
#   make                             builds it for the box: build/carplay-sidecar
#   make codecs                      builds FFmpeg's AAC decoder and Opus (the others do it when needed)
#   make test                        tests on this PC, with simulated phones
#   make test-arm QEMU_ARM=qemu-arm-static   the same whole-program test with the box's build and libraries
#   make compare REFERENCE=program   asks LIVI's own code the same questions (tests/setup_reference.sh)

ARKMICRO_DIR         ?= $(abspath $(CURDIR)/../../../linux-arkmicro)
BUILDROOT_OUTPUT_DIR ?= $(ARKMICRO_DIR)/buildroot/output
CROSS_COMPILE        ?= $(BUILDROOT_OUTPUT_DIR)/host/bin/arm-buildroot-linux-gnueabihf-
OPENSSL_VERSION      := 3.5.10
OPENSSL_SRC          ?= $(abspath $(CURDIR)/../../build/openssl-$(OPENSSL_VERSION))
OPENSSL_BUILD        := $(OPENSSL_SRC)-arm

STAGING              ?= $(BUILDROOT_OUTPUT_DIR)/staging
DBUS_FLAGS           := -I$(STAGING)/usr/include/dbus-1.0 -I$(STAGING)/usr/lib/dbus-1.0/include

HOSTCC   ?= gcc
HOSTCXX  ?= g++
QEMU_ARM ?= qemu-arm-static
WARN   := -std=gnu11 -D_GNU_SOURCE -Wall -Wextra -Wconversion -Wno-sign-conversion -Werror
HDRS   := $(wildcard include/*.h)
# The protocol, which does no input or output itself, and the program around it.
OUTER  := $(addprefix src/,main.c cp_i2c.c cp_bluetooth.c iap2_conn.c cp_session.c cp_ui.c cp_codec.c cp_video.c cp_sound.c cp_mic.c)
# The video goes to video-decoder in the same way as in Android Auto.
SHARED := ../micro_aap/src/aap_video.c
CORE   := $(filter-out $(OUTER),$(wildcard src/*.c))
TARGET := build/carplay-sidecar
ASK    := build/ask
BOX    := build/box
ARM    := $(patsubst src/%.c,build/arm/%.o,$(CORE) $(OUTER)) build/arm/aap_video.o
LIBS   := -ldbus-1 -lasound -lpthread -ldl -lm

# The sanitizers stop a test at the first memory error.
HOST   := $(HOSTCC) $(WARN) -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -Iinclude

.PHONY: all test test-arm compare clean

all: $(TARGET)

include codecs.mk

$(TARGET): $(ARM) $(CODEC_LIBS)
	$(CROSS_COMPILE)gcc -s -Wl,--gc-sections -Wl,--as-needed -L$(STAGING)/usr/lib -o $@ $(ARM) $(CODEC_LIBS) $(OPENSSL_BUILD)/libcrypto.a $(LIBS)
	@$(CROSS_COMPILE)size $@

build/arm/%.o: src/%.c $(HDRS) $(CODEC_LIBS)
	@mkdir -p $(dir $@)
	$(CROSS_COMPILE)gcc $(WARN) -Os -ffunction-sections -fdata-sections -Iinclude $(DBUS_FLAGS) $(CODEC_FLAGS) -I$(OPENSSL_BUILD)/include -I$(OPENSSL_SRC)/include -c -o $@ $<

build/arm/aap_video.o: $(SHARED)
	@mkdir -p $(dir $@)
	$(CROSS_COMPILE)gcc -std=gnu11 -D_GNU_SOURCE -Wall -Os -ffunction-sections -fdata-sections -I../micro_aap/include -c -o $@ $<

# Stand-ins for the parts of the box: the Apple chip, the sound card and video-decoder.
FAKES     := tests/fake_i2c.c tests/fake_alsa.c
TEST_HELP := build/video-decoder build/sound build/ui-client

test: $(ASK) $(BOX) $(TEST_HELP)
	python3 tests/compare.py $(ASK)
	unshare -Urn python3 tests/box.py $(BOX)

test-arm: build/box-arm $(TEST_HELP)
	printf '#!/bin/sh\nexec %s -L %s %s "$$@"\n' "$(QEMU_ARM)" "$(BUILDROOT_OUTPUT_DIR)/target" "$(CURDIR)/build/box-arm" > build/run-arm
	chmod +x build/run-arm
	unshare -Urn python3 tests/box.py build/run-arm

build/box-arm: $(filter-out build/arm/cp_i2c.o,$(ARM)) $(FAKES) $(CODEC_LIBS)
	$(CROSS_COMPILE)gcc $(WARN) -Os -Iinclude -I$(OPENSSL_BUILD)/include -I$(OPENSSL_SRC)/include -L$(STAGING)/usr/lib -o $@ $^ $(OPENSSL_BUILD)/libcrypto.a $(filter-out -lasound,$(LIBS))

compare: $(ASK) $(BOX) $(TEST_HELP)
	@test -x "$(REFERENCE)" || { echo "Give REFERENCE=, the program tests/setup_reference.sh builds"; exit 1; }
	python3 tests/compare.py $(ASK) $(REFERENCE)
	REFERENCE=$(abspath $(REFERENCE)) unshare -Urn python3 tests/box.py $(BOX) livi

$(ASK): $(CORE) tests/ask.c tests/fake_i2c.c $(HDRS)
	@mkdir -p build
	$(HOST) -o $@ $(CORE) tests/ask.c tests/fake_i2c.c -lcrypto -lm

# The whole program, with a pretended Apple chip.
$(BOX): $(CORE) $(OUTER) $(SHARED) $(FAKES) $(HDRS) $(CODEC_LIBS_PC)
	@mkdir -p build
	$(HOST) $(DBUS_FLAGS) $(CODEC_FLAGS_PC) -I../micro_aap/include -idirafter $(STAGING)/usr/include -o $@ $(CORE) $(filter-out src/cp_i2c.c,$(OUTER)) $(SHARED) $(FAKES) \
		$(CODEC_LIBS_PC) -lcrypto -lm -lpthread -l:libdbus-1.so.3

build/video-decoder: tests/fake_decoder.c
	@mkdir -p build
	$(HOSTCC) -O1 -Wall -o $@ $<

UI_SRC := $(addprefix ../src/,hal/projection.cpp hal/androidauto_client.cpp core/config_store.cpp core/log_timing.cpp)
build/ui-client: tests/ui_client.cpp $(UI_SRC) $(wildcard ../src/hal/*.h ../src/core/*.h)
	@mkdir -p build
	$(HOSTCXX) -std=c++17 -g -O1 -Wall -fsanitize=address,undefined -I../src -o $@ $< $(UI_SRC) -lpthread

build/sound: tests/sound.c $(CODEC_LIBS_PC)
	@mkdir -p build
	$(HOSTCC) -O1 -Wall $(CODEC_FLAGS_PC) -o $@ $< $(CODEC_LIBS_PC) -lm

clean:
	rm -rf build
