#!/bin/bash
# Start the emulator.  It locates the checkout root itself, so this works from
# any current directory.  Build first with emu/build.sh.
DIR="$(cd "$(dirname "$0")" && pwd)"
exec "$DIR/myspectrum32" "$@"
