#!/bin/bash
# Build a standalone .BIN application for ALT-DOS 68.
# Usage: ./build_app.sh <source.c> <OUTPUT.BIN>
# The output is placed in <repo>/disk/.
set -euo pipefail
if [ $# -lt 2 ]; then
    echo "Usage: ./build_app.sh <source.c> <OUTPUT.BIN>" >&2
    exit 1
fi

DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$DIR/../.." && pwd)"

if [ ! -f "$DIR/sdk_start.o" ]; then
    m68k-linux-gnu-gcc -m68000 -c "$DIR/sdk_start.s" -o "$DIR/sdk_start.o"
fi

m68k-linux-gnu-gcc -O2 -m68000 -Os -I"$DIR" -I"$ROOT/rom" \
    -fno-tree-loop-distribute-patterns -ffreestanding -nostdlib \
    -c "$1" -o /tmp/sdk_app.o
m68k-linux-gnu-ld -T "$DIR/sdk.ld" "$DIR/sdk_start.o" /tmp/sdk_app.o -o /tmp/sdk_app.elf
m68k-linux-gnu-objcopy -O binary /tmp/sdk_app.elf "$ROOT/disk/$2"
echo "[OK] Deployed: $ROOT/disk/$2 ($(stat -c%s "$ROOT/disk/$2") bytes)"
