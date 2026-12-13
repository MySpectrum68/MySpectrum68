ENTRY(_sdk_entry)
MEMORY { APP (rwx) : ORIGIN = 0x1C0000, LENGTH = 128K }
SECTIONS {
    .text 0x1C0000 : { KEEP(*(.entry)) *(.text*) *(.rodata*) . = ALIGN(4); } > APP
    .data : { . = ALIGN(4); *(.data*) . = ALIGN(4); } > APP
    .bss : { . = ALIGN(4); _sdk_sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _sdk_ebss = .; } > APP
}
