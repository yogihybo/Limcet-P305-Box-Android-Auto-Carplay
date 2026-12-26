# ==============================================================================
# Makefile for STM32F105 Companion MCU Firmware (can_app.bin)
# ==============================================================================

# Toolchain detection
CC      := $(shell which arm-none-eabi-gcc 2>/dev/null || which arm-linux-gnueabihf-gcc)
OBJCOPY := $(shell which arm-none-eabi-objcopy 2>/dev/null || which arm-linux-gnueabihf-objcopy || which objcopy)
OBJDUMP := $(shell which arm-none-eabi-objdump 2>/dev/null || which arm-linux-gnueabihf-objdump || which objdump)
SIZE    := $(shell which arm-none-eabi-size 2>/dev/null || which arm-linux-gnueabihf-size || which size)

# Project Name
TARGET   = can_app
BUILD_DIR = build

# make BENCH=1: bench-board build that treats ignition (PD2) as always on,
# written to build_bench/ so build/can_app.bin is always the vehicle build.
ifeq ($(BENCH),1)
BUILD_DIR = build_bench
BENCH_DEFS = -DBENCH_FORCE_ACC_ON
endif

# make RAM=1: the vehicle build, linked to run from the chip's memory, written to build_ram/.
# tools/run_mcu_in_ram.py loads it with the probe. A power cycle brings the flash firmware back.
LDSCRIPT = stm32f105_app.ld
ifeq ($(RAM),1)
BUILD_DIR = build_ram
BENCH_DEFS = -DAPP_BASE=0x20008000UL
LDSCRIPT = build_ram/stm32f105_ram.ld
endif

# Source Files
C_SOURCES = \
    src/startup_stm32f105.c \
    src/main.c \
    src/can_driver.c \
    src/uart_protocol.c \
    src/vehicle_profiles.c \
    src/tea_crypto.c \
    src/swc_driver.c \
    src/touch_driver.c \
    src/touch_relay.c \
    src/screen_switch.c \
    src/sound.c \
    src/gpio_driver.c \
    src/power_manager.c

# Includes
INCLUDES = -Iinclude

# Compiler Flags
MCU_FLAGS = -mcpu=cortex-m3 -mthumb -mfloat-abi=soft
CFLAGS    = $(MCU_FLAGS) $(INCLUDES) -Os -Wall -Wextra -ffreestanding -nostdlib -fdata-sections -ffunction-sections -fno-builtin -fno-pic -fno-pie $(BENCH_DEFS)
LDFLAGS   = $(MCU_FLAGS) -T$(LDSCRIPT) -nostdlib -static -no-pie -Wl,--build-id=none -Wl,--gc-sections -Wl,-Map=$(BUILD_DIR)/$(TARGET).map

# Object Files
OBJECTS = $(addprefix $(BUILD_DIR)/,$(notdir $(C_SOURCES:.c=.o)))
vpath %.c $(sort $(dir $(C_SOURCES)))

all: $(BUILD_DIR)/$(TARGET).bin $(BUILD_DIR)/$(TARGET).hex $(BUILD_DIR)/$(TARGET).lst
	@echo "======================================================================"
	@echo " Build Completed Successfully: $(BUILD_DIR)/$(TARGET).bin"
	@echo "======================================================================"
	@$(SIZE) $(BUILD_DIR)/$(TARGET).elf

$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	@echo "  CC    $<"
	@$(CC) -c $(CFLAGS) -o $@ $<

build_ram/stm32f105_ram.ld: stm32f105_app.ld | build_ram
	@sed -e 's/ORIGIN = 0x08003000, LENGTH = 116K/ORIGIN = 0x20008000, LENGTH = 32K/' \
	     -e 's/ORIGIN = 0x20000000, LENGTH = 64K/ORIGIN = 0x20000000, LENGTH = 32K/' $< > $@
	@grep -q 0x20008000 $@

$(BUILD_DIR)/$(TARGET).elf: $(OBJECTS) $(LDSCRIPT)
	@echo "  LD    $@"
	@$(CC) $(OBJECTS) $(LDFLAGS) -o $@

$(BUILD_DIR)/$(TARGET).bin: $(BUILD_DIR)/$(TARGET).elf
	@echo "  BIN   $@"
	@$(OBJCOPY) -O binary -S $< $@

$(BUILD_DIR)/$(TARGET).hex: $(BUILD_DIR)/$(TARGET).elf
	@echo "  HEX   $@"
	@$(OBJCOPY) -O ihex $< $@

$(BUILD_DIR)/$(TARGET).lst: $(BUILD_DIR)/$(TARGET).elf
	@echo "  DISAS $@"
	@$(OBJDUMP) -d -S $< > $@

$(BUILD_DIR):
	@mkdir -p $@

clean:
	@rm -rf $(BUILD_DIR)

# CAN decoding on this PC, with frames in the public Toyota format.
test: | $(BUILD_DIR)
	@$${HOSTCC:-gcc} -Wall -Wextra -Wno-int-to-pointer-cast $(INCLUDES) -o $(BUILD_DIR)/test_can_decode tests/test_can_decode.c src/vehicle_profiles.c
	@$(BUILD_DIR)/test_can_decode

# The same, against the factory app's own code. Needs qemu-arm (Debian: qemu-user-static).
QEMU_ARM ?= $(shell which qemu-arm-static 2>/dev/null || which qemu-arm)
DUMPS     = ../live_dumps
test-factory: | $(BUILD_DIR)
	@test -n "$(QEMU_ARM)" || { echo "qemu-arm not found: install qemu-user-static"; exit 1; }
	@arm-linux-gnueabihf-gcc -static -marm -O1 -Wall -Wextra $(INCLUDES) -o $(BUILD_DIR)/compare_with_factory tests/compare_with_factory.c src/vehicle_profiles.c
	@$(QEMU_ARM) $(BUILD_DIR)/compare_with_factory $(DUMPS)/combined_factory_boot_factory_app_64k.bin $(DUMPS)/bench_snapshot_reconstructed_factory_2026-11-15/sram.bin
	@arm-linux-gnueabihf-gcc -static -marm -O1 -Wall -Wextra $(INCLUDES) -o $(BUILD_DIR)/compare_screen tests/compare_screen.c src/screen_switch.c src/vehicle_profiles.c src/uart_protocol.c
	@$(QEMU_ARM) $(BUILD_DIR)/compare_screen $(DUMPS)/combined_factory_boot_factory_app_64k.bin $(DUMPS)/bench_snapshot_reconstructed_factory_2026-11-15/sram.bin

.PHONY: all clean test test-factory
