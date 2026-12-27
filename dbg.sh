#!/bin/bash
# Rebuild ROM + emulator and start the emulator.  All paths are relative to the
# repository root, so the script works from any current directory.
set -uo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
LOG="$ROOT/debug.log"

echo "=== MY-SPECTRUM68 DEBUG BUILD $(date) ===" > "$LOG"

echo "[1/3] Building ROM..." | tee -a "$LOG"
if ! "$ROOT/rom/build.sh" >> "$LOG" 2>&1; then
    echo "[ERR] ROM build failed! Details:"
    tail -30 "$LOG"
    exit 1
fi

echo "[2/3] Building emulator..." | tee -a "$LOG"
if ! "$ROOT/emu/build.sh" >> "$LOG" 2>&1; then
    echo "[ERR] Emulator build failed! Details:"
    tail -30 "$LOG"
    exit 1
fi

echo "[3/3] Starting emulator..." | tee -a "$LOG"
pkill -x myspectrum32 2>/dev/null
"$ROOT/emu/myspectrum32" >> "$LOG" 2>&1 &
echo "[OK] Emulator started. Log -> $LOG"
