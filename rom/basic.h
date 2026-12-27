#ifndef BASIC_H
#define BASIC_H
/* ALT-DOS 68 BASIC: thin umbrella header.
 *   basic_core.h    - state, lexer, variables, expressions, procedures
 *   compiler.h      - BASIC -> M68000 compiler (separate module)
 *   basic_io.h      - tape/disk/network I/O and file commands
 *   basic_gfx.h     - screen, text and graphics commands
 *   basic_sound.h   - beeper/AY/PCM commands and players
 *   basic_runtime.h - control flow, statement dispatch, program store */
#include "basic_core.h"
#include "compiler.h"
#include "basic_io.h"
#include "basic_gfx.h"
#include "basic_sound.h"
#include "basic_runtime.h"
#endif
