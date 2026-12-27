# CarPlay, a small program like micro_aap. So far only its protocol code and the tests for it.
#
#   make test                        tests on this PC, with a simulated phone
#   make compare REFERENCE=program   asks LIVI's own code the same questions (tests/setup_reference.sh)
#   make arm                         checks that it builds for the box

ARKMICRO_DIR         ?= $(abspath $(CURDIR)/../../../linux-arkmicro)
BUILDROOT_OUTPUT_DIR ?= $(ARKMICRO_DIR)/buildroot/output
CROSS_COMPILE        ?= $(BUILDROOT_OUTPUT_DIR)/host/bin/arm-buildroot-linux-gnueabihf-
OPENSSL_VERSION      := 3.5.10
OPENSSL_SRC          ?= $(abspath $(CURDIR)/../../build/openssl-$(OPENSSL_VERSION))
OPENSSL_BUILD        := $(OPENSSL_SRC)-arm

HOSTCC ?= gcc
WARN   := -std=gnu11 -D_GNU_SOURCE -Wall -Wextra -Wconversion -Wno-sign-conversion -Werror
SRCS   := $(wildcard src/*.c)
HDRS   := $(wildcard include/*.h)
ASK    := build/ask
ARM    := $(SRCS:src/%.c=build/arm/%.o)

.PHONY: test compare arm clean

test: $(ASK)
	python3 tests/compare.py $(ASK)

compare: $(ASK)
	@test -x "$(REFERENCE)" || { echo "Give REFERENCE=, the program tests/setup_reference.sh builds"; exit 1; }
	python3 tests/compare.py $(ASK) $(REFERENCE)

# The sanitizers stop the test at the first memory error.
$(ASK): $(SRCS) tests/ask.c $(HDRS)
	@mkdir -p build
	$(HOSTCC) $(WARN) -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -Iinclude -o $@ $(SRCS) tests/ask.c -lcrypto -lm

arm: $(ARM)
	@$(CROSS_COMPILE)size -t $(ARM) | tail -1

build/arm/%.o: src/%.c $(HDRS)
	@mkdir -p $(dir $@)
	$(CROSS_COMPILE)gcc $(WARN) -Os -ffunction-sections -fdata-sections -Iinclude -I$(OPENSSL_BUILD)/include -I$(OPENSSL_SRC)/include -c -o $@ $<

clean:
	rm -rf build
