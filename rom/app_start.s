.section .entry, "ax"
.global _app_entry
_app_entry:
    lea _app_sbss, %a0
    lea _app_ebss, %a1
1:  cmp.l %a1, %a0
    bge 2f
    clr.l (%a0)+
    bra 1b
2:  jmp app_main
