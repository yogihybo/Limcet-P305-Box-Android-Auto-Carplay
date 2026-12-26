CROSS_COMPILE ?= arm-linux-gnueabihf-
CFLAGS ?= -Wall -Wextra -O2

apple-chip: apple-chip.c
	$(CROSS_COMPILE)gcc $(CFLAGS) -static -o $@ $<

test: test.c apple-chip.c
	@mkdir -p ../../build && $(HOSTCC) $(CFLAGS) -o ../../build/apple-chip-test $< && ../../build/apple-chip-test

HOSTCC ?= gcc

clean:
	rm -f apple-chip ../../build/apple-chip-test

.PHONY: test clean
