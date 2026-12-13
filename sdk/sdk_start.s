.section .entry, "ax"
.global _sdk_entry
_sdk_entry:
    lea _sdk_sbss, %a0
    lea _sdk_ebss, %a1
1:  cmp.l %a1, %a0
    bge 2f
    clr.l (%a0)+
    bra 1b
2:  jmp dos_main
