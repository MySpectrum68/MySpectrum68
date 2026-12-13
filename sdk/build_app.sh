#!/bin/bash
if [ $# -lt 2 ]; then echo "Usage: ./build_app.sh <source.c> <OUTPUT.BIN>"; exit 1; fi
DIR="$(cd "$(dirname "$0")" && pwd)"
m68k-linux-gnu-gcc -O2 -m68000 -Os -I"$DIR" -I/mnt/f/MySpectrum32/rom -fno-tree-loop-distribute-patterns -ffreestanding -nostdlib -c "$1" -o /tmp/sdk_app.o && \
m68k-linux-gnu-ld -T "$DIR/sdk.ld" "$DIR/sdk_start.o" /tmp/sdk_app.o -o /tmp/sdk_app.elf && \
m68k-linux-gnu-objcopy -O binary /tmp/sdk_app.elf "/mnt/f/MySpectrum32/disk/$2" && \
echo "Deployed: /mnt/f/MySpectrum32/disk/$2 ($(stat -c%s "/mnt/f/MySpectrum32/disk/$2") bytes)"
