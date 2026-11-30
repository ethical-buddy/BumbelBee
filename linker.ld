OUTPUT_FORMAT(elf64-x86-64)
ENTRY(_start)

SECTIONS
{
    . = 0x10000;

    .text : ALIGN(4096) {
        *(.text*)
    }

    .rodata : ALIGN(4096) {
        *(.rodata*)
    }

    .data : ALIGN(4096) {
        *(.data*)
    }

    /* Keep large zero-initialized kernel objects out of the legacy PC memory
       hole (0xA0000-0xFFFFF). */
    . = 0x100000;
    .bss (NOLOAD) : ALIGN(4096) {
        __bss_start = .;
        *(COMMON)
        *(.bss*)
        *(.lbss*)
        __bss_end = .;
    }
}
