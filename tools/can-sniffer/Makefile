# The recorder that runs in the MCU's memory. `make test` checks it on the PC, with simulated registers.
CROSS := $(shell command -v arm-none-eabi-gcc >/dev/null && echo arm-none-eabi- || echo arm-linux-gnueabihf-)
INC   := ../../hardware/MCU/source/include

build/recorder.bin: recorder.c recorder.h recorder.ld $(INC)/stm32f105.h
	@mkdir -p build
	$(CROSS)gcc -mcpu=cortex-m3 -mthumb -mfloat-abi=soft -Os -Wall -Wextra -ffreestanding -fno-builtin -fno-pic -fno-pie \
		-I$(INC) -nostdlib -static -no-pie -Wl,--build-id=none -T recorder.ld -o build/recorder.elf recorder.c
	$(CROSS)objcopy -O binary build/recorder.elf $@

test: build/recorder.bin
	gcc -O1 -g -Wall -DHOST_TEST -Wno-int-to-pointer-cast -I$(INC) -o build/test test_recorder.c -lpthread
	timeout 60 build/test build/ring.bin
	python3 test_record.py build/ring.bin

clean:
	rm -rf build

.PHONY: test clean
