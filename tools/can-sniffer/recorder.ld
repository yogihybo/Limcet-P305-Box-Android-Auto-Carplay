/* Everything below the shared area; the stack grows down from the start of the ring. */
MEMORY { RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 4K }
SECTIONS {
    .text : { KEEP(*(.vectors)) *(.text* .rodata* .data*) } > RAM
    .bss  : { *(.bss* COMMON) } > RAM
    /DISCARD/ : { *(.ARM.*) *(.comment) *(.note*) }
}
