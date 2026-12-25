ENTRY(_start)

SECTIONS
{
    . = 0x80000000;

    .text : {
        KEEP(*(.text.start))
        *(.text*)
    }

    .rodata : {
        *(.rodata*)
    }

    .data : {
        *(.data*)
    }

    .bss (NOLOAD) : {
        *(.bss*)
        *(COMMON)
    }

    ASSERT(_start == 0x80000000,
           "Invalid user entry address")

    ASSERT(. <= 0x80001000,
           "User program exceeds one page")
}
