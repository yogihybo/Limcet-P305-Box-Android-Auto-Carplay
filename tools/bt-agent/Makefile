ARKMICRO_DIR ?= $(abspath $(CURDIR)/../../../linux-arkmicro)
CROSS_COMPILE ?= $(ARKMICRO_DIR)/buildroot/output/host/bin/arm-buildroot-linux-gnueabihf-
CC = $(CROSS_COMPILE)gcc
STRIP = $(CROSS_COMPILE)strip

BR_STAGING ?= $(ARKMICRO_DIR)/buildroot/output/staging
STAGE_DIR ?= $(BR_STAGING)

CFLAGS ?= -O2 \
	-I$(STAGE_DIR)/usr/include/dbus-1.0 \
	-I$(STAGE_DIR)/usr/lib/dbus-1.0/include

LDFLAGS ?= \
	-L$(STAGE_DIR)/usr/lib \
	-ldbus-1

TARGET = bt-agent
SRCS = src/main.c

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) $(LDFLAGS) -o $(TARGET)
	$(STRIP) $(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: all clean
