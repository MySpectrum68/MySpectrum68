#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test_hooks.h"

int emu_parse_keys(const char *s, emu_key_evt_t *ev, int max) {
    int n = 0;
    const char *p = s;
    if (!p) return 0;
    while (*p && n < max) {
        char *e;
        long frame = strtol(p, &e, 10);
        if (e == p || *e != ':') break;
        char *e2;
        long key = strtol(e + 1, &e2, 10);
        if (e2 == e + 1) break;
        ev[n].frame = (int)frame;
        ev[n].key = (int)key;
        n++;
        p = e2;
        while (*p == ',' || *p == ' ' || *p == '\n') p++;
    }
    return n;
}

int emu_parse_shots(const char *s, emu_shot_evt_t *ev, int max) {
    int n = 0;
    const char *p = s;
    if (!p) return 0;
    while (*p && n < max) {
        char *e;
        long frame = strtol(p, &e, 10);
        if (e == p || *e != ':') break;
        p = e + 1;
        const char *q = p;
        while (*q && *q != ',' && *q != '\n') q++;
        size_t len = (size_t)(q - p);
        if (len >= sizeof(ev[n].path)) len = sizeof(ev[n].path) - 1;
        memcpy(ev[n].path, p, len);
        ev[n].path[len] = 0;
        ev[n].frame = (int)frame;
        n++;
        p = q;
        while (*p == ',' || *p == ' ' || *p == '\n') p++;
    }
    return n;
}

void emu_write_ppm(const char *path, const uint32_t *px, int w, int h) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int i = 0; i < w * h; i++) {
        uint32_t c = px[i];
        fputc((int)((c >> 16) & 0xFF), f);
        fputc((int)((c >> 8) & 0xFF), f);
        fputc((int)(c & 0xFF), f);
    }
    fclose(f);
}
