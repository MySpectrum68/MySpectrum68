.section .vectors, "a"
    .long 0x00200000
    .long _start
    .rept 29
    .long _ignore_isr
    .endr
    .long _nmi_isr

.section .text
.global _start
.global _nmi_isr
_start:
    move.w #0x2700, %sr
    lea _etext, %a0
    lea _sdata, %a1
    lea _edata, %a2
copy_data:
    cmp.l %a1, %a2
    beq clear_bss
    move.b (%a0)+, (%a1)+
    bra copy_data
clear_bss:
    lea _sbss, %a1
    lea _ebss, %a2
zero_bss:
    cmp.l %a1, %a2
    beq run_main
    clr.l (%a1)+
    bra zero_bss
run_main:
    move.w #0x2000, %sr
    jsr main
halt:
    bra halt

_ignore_isr:
    rte

_nmi_isr:
    movem.l %d0-%d7/%a0-%a6, -(%a7)
    jsr nmi_handler
    movem.l (%a7)+, %d0-%d7/%a0-%a6
    rte
