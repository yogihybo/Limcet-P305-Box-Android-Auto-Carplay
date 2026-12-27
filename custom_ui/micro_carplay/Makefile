# CarPlay, a small program like micro_aap. It can't show anything yet, see README.md.
#
#   make                             builds it for the box: build/carplay-sidecar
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
QEMU_ARM ?= qemu-arm-static
WARN   := -std=gnu11 -D_GNU_SOURCE -Wall -Wextra -Wconversion -Wno-sign-conversion -Werror
HDRS   := $(wildcard include/*.h)
# The protocol, which does no input or output itself, and the program around it.
OUTER  := src/main.c src/cp_i2c.c src/cp_bluetooth.c src/iap2_conn.c
CORE   := $(filter-out $(OUTER),$(wildcard src/*.c))
TARGET := build/carplay-sidecar
ASK    := build/ask
BOX    := build/box
ARM    := $(patsubst src/%.c,build/arm/%.o,$(CORE) $(OUTER))

# The sanitizers stop a test at the first memory error.
HOST   := $(HOSTCC) $(WARN) -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -Iinclude

.PHONY: all test test-arm compare clean

all: $(TARGET)

$(TARGET): $(ARM)
	$(CROSS_COMPILE)gcc -s -Wl,--gc-sections -Wl,--as-needed -L$(STAGING)/usr/lib -o $@ $(ARM) $(OPENSSL_BUILD)/libcrypto.a -ldbus-1 -lpthread -ldl -lm
	@$(CROSS_COMPILE)size $@

build/arm/%.o: src/%.c $(HDRS)
	@mkdir -p $(dir $@)
	$(CROSS_COMPILE)gcc $(WARN) -Os -ffunction-sections -fdata-sections -Iinclude $(DBUS_FLAGS) -I$(OPENSSL_BUILD)/include -I$(OPENSSL_SRC)/include -c -o $@ $<

test: $(ASK) $(BOX)
	python3 tests/compare.py $(ASK)
	unshare -Urn python3 tests/box.py $(BOX)

test-arm: build/box-arm
	printf '#!/bin/sh\nexec %s -L %s %s "$$@"\n' "$(QEMU_ARM)" "$(BUILDROOT_OUTPUT_DIR)/target" "$(CURDIR)/build/box-arm" > build/run-arm
	chmod +x build/run-arm
	unshare -Urn python3 tests/box.py build/run-arm

build/box-arm: $(filter-out build/arm/cp_i2c.o,$(ARM)) tests/fake_i2c.c
	$(CROSS_COMPILE)gcc $(WARN) -Os -Iinclude -I$(OPENSSL_BUILD)/include -I$(OPENSSL_SRC)/include -L$(STAGING)/usr/lib -o $@ $^ $(OPENSSL_BUILD)/libcrypto.a -ldbus-1 -lpthread -ldl -lm

compare: $(ASK)
	@test -x "$(REFERENCE)" || { echo "Give REFERENCE=, the program tests/setup_reference.sh builds"; exit 1; }
	python3 tests/compare.py $(ASK) $(REFERENCE)

$(ASK): $(CORE) tests/ask.c tests/fake_i2c.c $(HDRS)
	@mkdir -p build
	$(HOST) -o $@ $(CORE) tests/ask.c tests/fake_i2c.c -lcrypto -lm

# The whole program, with a pretended Apple chip.
$(BOX): $(CORE) $(OUTER) tests/fake_i2c.c $(HDRS)
	@mkdir -p build
	$(HOST) $(DBUS_FLAGS) -o $@ $(CORE) $(filter-out src/cp_i2c.c,$(OUTER)) tests/fake_i2c.c -lcrypto -lm -l:libdbus-1.so.3

clean:
	rm -rf build
