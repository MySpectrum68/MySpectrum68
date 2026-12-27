#!/bin/bash
# Build the 128 KB ALT-DOS 68 system ROM (boot.rom).
# Requires the m68k-linux-gnu cross toolchain:
#   sudo apt install gcc-m68k-linux-gnu binutils-m68k-linux-gnu
set -euo pipefail
cd "$(dirname "$0")"

m68k-linux-gnu-gcc -m68000 -c start.s -o start.o
m68k-linux-gnu-gcc -O2 -m68000 -Os -fno-tree-loop-distribute-patterns \
    -ffreestanding -nostdlib -c main.c -o main.o
m68k-linux-gnu-ld -T linker.ld start.o main.o -o rom.elf
m68k-linux-gnu-objcopy -O binary --pad-to=0x20000 --gap-fill=0xFF rom.elf boot.rom

size=$(stat -c%s boot.rom)
if [ "$size" -ne 131072 ]; then
    echo "ERROR: boot.rom is $size bytes, expected 131072" >&2
    exit 1
fi
echo "[OK] boot.rom built: $size bytes"
