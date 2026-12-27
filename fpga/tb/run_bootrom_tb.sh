#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
OUT="${TMPDIR:-/tmp}/tb_bootrom_ddr.vvp"
iverilog -g2012 -Wall -o "$OUT" tb_bootrom_ddr.v ../rtl/bootrom_ddr.v
vvp "$OUT"
