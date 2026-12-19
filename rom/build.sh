#!/bin/bash
pkill -x myspectrum32 2>/dev/null
m68k-linux-gnu-gcc -O2 -m68000 -Os -fno-tree-loop-distribute-patterns -ffreestanding -nostdlib -c main.c -o main.o && \
m68k-linux-gnu-ld -T linker.ld start.o main.o -o rom.elf && \
m68k-linux-gnu-objcopy -O binary --pad-to=0x20000 --gap-fill=0xFF rom.elf boot.rom && \
cd /mnt/f/MySpectrum32/emu && ./myspectrum32 >/dev/null 2>&1 &
