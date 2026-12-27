#ifndef EMU_TEST_HOOKS_H
#define EMU_TEST_HOOKS_H

#include <stdint.h>

typedef struct { int frame; int key; } emu_key_evt_t;
typedef struct { int frame; char path[512]; } emu_shot_evt_t;

int emu_parse_keys(const char *s, emu_key_evt_t *ev, int max);
int emu_parse_shots(const char *s, emu_shot_evt_t *ev, int max);
void emu_write_ppm(const char *path, const uint32_t *px, int w, int h);

#endif
