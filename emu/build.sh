#!/bin/bash
# Build the desktop SDL2 emulator.  Run it from anywhere: the binary finds the
# checkout root via /proc/self/exe (override with MYSPEC_ROOT).
set -euo pipefail
cd "$(dirname "$0")"

gcc -O2 -Wall \
    emu.c chunk_layer.c test_hooks.c \
    Musashi/m68kcpu.c Musashi/m68kops.c Musashi/softfloat/softfloat.c \
    -IMusashi -I. \
    -lSDL2 -lpthread -lm \
    -o myspectrum32

echo "[OK] emu/myspectrum32 built"
