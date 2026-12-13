ENTRY(_start)
MEMORY {
    ROM (rx)  : ORIGIN = 0x000000, LENGTH = 256K
    RAM (rwx) : ORIGIN = 0x100000, LENGTH = 1024K
}
SECTIONS {
    .text 0x000000 : {
        KEEP(*(.vectors))
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > ROM
    _etext = .;
    .data : AT(_etext) {
        . = ALIGN(4);
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM
    .bss : {
        . = ALIGN(4);
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM
}
