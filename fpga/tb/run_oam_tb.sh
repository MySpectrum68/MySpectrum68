#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
OUT="${TMPDIR:-/tmp}/tb_oam_sprites.vvp"
iverilog -g2012 -Wall -o "$OUT" tb_oam_sprites.v ../rtl/oam_sprites.v
vvp "$OUT"
