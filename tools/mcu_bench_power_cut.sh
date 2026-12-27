#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# BENCH BOARD ONLY: switches the MCU's core and memory off for about 2 s, like a power cut, without touching a plug.
#
# A read-protected chip can't run its flash again after a probe was attached until its power is cut. This puts it into
# standby mode from a two-instruction program in memory; the watchdog wakes it. The memory is lost and the flash runs
# again. The pins and the rest of the board keep their power, so it isn't a full replacement for pulling the plug.
#
# Refuses any chip that isn't the bench board: by chip ID, or on a protected chip by the option bytes' user data
# 0xB07B, written before it was locked ("stm32f1x options_write 0 SWWDG USEROPT 0xB07B").
cd "$(dirname "$0")/.." || exit 1
out=$(timeout 30 openocd -f tools/pico_stm32.cfg -c "gdb_port disabled; telnet_port disabled; tcl_port disabled; init" \
  -c 'if {[mrw 0x4002201C] != 0x02c1effe && [catch {mrw 0x1FFFF7E8} id] == 0 && $id != 0x05d6ff39 || [mrw 0x4002201C] != 0x02c1effe && [catch {mrw 0x1FFFF7E8}]} {echo "NOT the bench board"; shutdown error}' \
  -c "reset halt" -c "mww 0x20000400 0xE7FDBF30" \
  -c "mww 0x4002101c 0x10000000; mww 0x40007000 0xE; mww 0xE000ED10 4; mww 0xE0042004 0" \
  -c "mww 0x40003000 0x5555; mww 0x40003004 4; mww 0x40003008 0x4ff; mww 0x40003000 0xAAAA; mww 0x40003000 0xCCCC" \
  -c "reg primask 1; reg sp 0x20002000; reg pc 0x20000400; reg xpsr 0x01000000; echo GOING-TO-STANDBY; resume; shutdown" 2>&1)
case "$out" in
  *"NOT the bench board"*) echo "This isn't the bench board. Nothing was changed."; exit 1 ;;
  *GOING-TO-STANDBY*) echo "The MCU is off and starts again in about 2 s." ;;
  *) echo "$out" | grep -i error; exit 1 ;;
esac
