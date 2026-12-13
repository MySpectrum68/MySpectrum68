#!/bin/bash
LOG="/mnt/f/MySpectrum32/debug.log"
echo "=== MY-SPECTRUM68 DEBUG BUILD $(date) ===" > "$LOG"

cd /mnt/f/MySpectrum32/rom
m68k-linux-gnu-gcc -O2 -m68000 -Os -fno-tree-loop-distribute-patterns -ffreestanding -nostdlib -c main.c -o main.o >> "$LOG" 2>&1
if [ $? -ne 0 ]; then
    echo "[ERR] ROM compile failed! Details:"
    cat "$LOG"
    exit 1
fi

m68k-linux-gnu-ld -T linker.ld start.o main.o -o rom.elf >> "$LOG" 2>&1 && \
m68k-linux-gnu-objcopy -O binary --pad-to=0x40000 --gap-fill=0xFF rom.elf boot.rom >> "$LOG" 2>&1
if [ $? -ne 0 ]; then
    echo "[ERR] ROM link failed! Details:"
    cat "$LOG"
    exit 1
fi

echo "[OK] boot.rom built ($(stat -c%s rom.elf) bytes ELF)" | tee -a "$LOG"
ls -lh /mnt/f/MySpectrum32/disk/*.BIN /mnt/f/MySpectrum32/tape/*.T68 2>/dev/null >> "$LOG"

pkill -x myspectrum32 2>/dev/null
cd /mnt/f/MySpectrum32/emu
./myspectrum32 >> "$LOG" 2>&1 &
echo "[OK] Emulator started. Log -> $LOG"
