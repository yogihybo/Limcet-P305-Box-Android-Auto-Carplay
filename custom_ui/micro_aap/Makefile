# Micro-AAP standalone Makefile
# Zero Boost, Zero Google Protobuf, Zero Abseil dependencies.

ARKMICRO_DIR         ?= $(abspath $(CURDIR)/../../../linux-arkmicro)
BUILDROOT_OUTPUT_DIR ?= $(ARKMICRO_DIR)/buildroot/output
BUILDROOT_STAGING    ?= $(BUILDROOT_OUTPUT_DIR)/staging
CROSS_COMPILE        ?= $(BUILDROOT_OUTPUT_DIR)/host/bin/arm-buildroot-linux-gnueabihf-

# OpenSSL is linked in statically. Nothing else in the image uses it. `make setup` fetches it.
OPENSSL_VERSION := 3.5.10
OPENSSL_SRC     ?= $(abspath $(CURDIR)/../../build/openssl-$(OPENSSL_VERSION))
OPENSSL_BUILD   := $(abspath $(CURDIR)/../../build/openssl-$(OPENSSL_VERSION)-arm)
OPENSSL_LIBS    := $(OPENSSL_BUILD)/libssl.a $(OPENSSL_BUILD)/libcrypto.a
# Only a TLS client is needed. Post-quantum key exchange is off to keep the first
# message to the phone the same size as before.
OPENSSL_OPTIONS := no-shared no-module no-tests no-apps no-docs no-legacy no-dtls no-quic \
                   no-comp no-cmp no-cms no-ct no-ocsp no-ts no-srp no-psk no-ui-console \
                   no-ml-kem no-ml-dsa no-slh-dsa no-autoload-config

CC      := $(CROSS_COMPILE)gcc
CFLAGS  := -std=gnu11 -Wall -Wextra -Os \
           -ffunction-sections -fdata-sections \
           -fno-unwind-tables -fno-asynchronous-unwind-tables \
           -fvisibility=hidden \
           -Iinclude \
           -Iproto_gen \
           -I../third_party/nanopb \
           -I$(OPENSSL_BUILD)/include -I$(OPENSSL_SRC)/include \
           -I$(BUILDROOT_STAGING)/usr/include

LDFLAGS := -s -Wl,--gc-sections -Wl,--as-needed -L$(BUILDROOT_STAGING)/usr/lib
LIBS    := $(OPENSSL_LIBS) -lasound -lpthread -ldl -lrt -lm

# This program must never load libmfc.so, a closed library: ../video_decoder/ does that.

BUILD_DIR := build

SRCS_CORE  := src/aap_wire.c src/aap_cryptor.c src/aap_audio.c src/aap_microphone.c src/aap_video.c src/aap_session.c src/aap_wifi_setup.c src/aap_wifi_password.c src/main.c
SRCS_NANOPB := ../third_party/nanopb/pb_common.c ../third_party/nanopb/pb_encode.c ../third_party/nanopb/pb_decode.c
SRCS_PROTO := $(shell find proto_gen -name "*.pb.c")

OBJS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRCS_CORE)) \
        $(patsubst ../third_party/nanopb/%.c,$(BUILD_DIR)/nanopb/%.o,$(SRCS_NANOPB)) \
        $(patsubst proto_gen/%.pb.c,$(BUILD_DIR)/proto/%.pb.o,$(SRCS_PROTO))

TARGET := $(BUILD_DIR)/micro-androidauto-sidecar

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS) $(OPENSSL_LIBS)
	@mkdir -p $(dir $@)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(LIBS)
	@echo "Built $(TARGET)"
	@ls -lh $(TARGET)
	@size $(TARGET)

# Takes several minutes the first time, then is kept.
$(OPENSSL_LIBS) &: $(OPENSSL_BUILD)/.done ;
$(OPENSSL_BUILD)/.done:
	@test -x $(OPENSSL_SRC)/Configure || { echo "OpenSSL $(OPENSSL_VERSION) not found: run make setup"; exit 1; }
	@mkdir -p $(OPENSSL_BUILD)
	cd $(OPENSSL_BUILD) && $(OPENSSL_SRC)/Configure linux-armv4 --cross-compile-prefix=$(CROSS_COMPILE) \
		--prefix=/usr --openssldir=/etc/ssl $(OPENSSL_OPTIONS) -Os -ffunction-sections -fdata-sections
	$(MAKE) -C $(OPENSSL_BUILD) build_libs
	@touch $@

$(BUILD_DIR)/src/aap_cryptor.o: $(OPENSSL_BUILD)/.done
$(BUILD_DIR)/src/aap_video.o: ../video_decoder/video_protocol.h include/aap_video.h

$(BUILD_DIR)/src/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/nanopb/%.o: ../third_party/nanopb/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/proto/%.pb.o: proto_gen/%.pb.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -rf $(BUILD_DIR)
