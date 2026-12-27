#ifndef MYSPECTRUM_CHUNK_DEMO_H
#define MYSPECTRUM_CHUNK_DEMO_H

#include "chunks.h"

/* Demo scene for the background chunk layer.  It builds a small procedural
 * tileset, four chunk definitions for every size code and a wrapped 1024x512
 * world in DDR RAM at 0x200000, then animates the chunk scroll.
 * Keys: 1=16x16, 2=32x32, 3=64x64, 4=128x128, 5=256x256, ESC=exit.
 * Requires KEY_IN, TEXT_RAM and TEXT_MODE macros from data.h/video.h. */

#define CD_BASE          0x200000UL
#define CD_META_ADDR     (CD_BASE + 0x0000UL)   /* 8 metatiles x 128 B */
#define CD_DEF_ADDR      (CD_BASE + 0x1000UL)   /* size code sc at + sc*0x800 */
#define CD_MAP_ADDR      (CD_BASE + 0x4000UL)   /* up to 64x32 u16 = 4096 B */

static int cd_map_w, cd_map_h;

static void cd_build_metas(void) {
    volatile uint8_t *base = (volatile uint8_t *)CD_META_ADDR;
    for (int id = 0; id < 8; id++) {
        for (int y = 0; y < 16; y++) {
            uint8_t row[8];
            for (int k = 0; k < 8; k++) row[k] = 0;
            for (int x = 0; x < 16; x++) {
                int c;
                switch (id) {
                case 0: c = ((x ^ y) & 1) ? 1 : 9; break;
                case 1: c = (((x & 7) == 0) || ((y & 3) == 0)) ? 7
                          : ((((x >> 3) + (y >> 2)) & 1) ? 2 : 10); break;
                case 2: c = (((x + y) % 7) == 0) ? 8 : 7; break;
                case 3: c = (y < 4) ? (((x + y) & 1) ? 12 : 4)
                          : ((((x * 3 + y * 2) % 15) + 1)); break;
                case 4: c = (((x + 2 * y) % 6) == 0) ? 13
                          : (((x + y) & 1) ? 1 : 5); break;
                case 5: c = (((x + y) & 7) < 4) ? 6 : 14; break;
                case 6: c = (((x & 3) == 0) || ((y & 3) == 0)) ? 8
                          : (((((x >> 2) + (y >> 2)) & 1) ? 3 : 15)); break;
                default: c = ((x + y * 2) % 15) + 1; break;
                }
                if (x & 1) row[x >> 1] |= (uint8_t)c;
                else       row[x >> 1] |= (uint8_t)(c << 4);
            }
            for (int k = 0; k < 8; k++) base[id * 128 + y * 8 + k] = row[k];
        }
    }
}

static void cd_build_chunks(void) {
    for (int sc = 0; sc <= 4; sc++) {
        int cells = 1 << sc;
        int n = cells * cells;
        volatile uint16_t *p = (volatile uint16_t *)(CD_DEF_ADDR + (uint32_t)sc * 0x800u);
        for (int id = 0; id < 4; id++) {
            for (int cy = 0; cy < cells; cy++) {
                for (int cx = 0; cx < cells; cx++) {
                    int m;
                    if (id == 0)      m = ((cx / 2) * 3 + cy * 2 + ((cx ^ cy) & 1)) & 7;
                    else if (id == 1) m = ((cx ^ cy) + (cx >> 1)) & 7;
                    else if (id == 2) m = ((cx == 0) || (cy == 0) ||
                                           (cx == cells - 1) || (cy == cells - 1)) ? 7
                                          : ((cx * 3 + cy * 5) & 7);
                    else              m = (((cx >> 1) + (cy >> 1) + ((cx + cy) & 1)) ^
                                           ((cx & 1) ? 4 : 0)) & 7;
                    p[id * n + cy * cells + cx] = (uint16_t)m;
                }
            }
        }
    }
}

static void cd_build_map(int sc) {
    uint32_t chunk_px = 16u << sc;
    cd_map_w = (int)(1024u / chunk_px);
    cd_map_h = (int)(512u / chunk_px);
    volatile uint16_t *map = (volatile uint16_t *)CD_MAP_ADDR;
    for (int y = 0; y < cd_map_h; y++) {
        for (int x = 0; x < cd_map_w; x++) {
            uint16_t e = (uint16_t)(1 + ((((x * 3 + y * 5) ^ (x >> 1)) & 3)));
            map[y * cd_map_w + x] = e;
        }
    }
}

static void cd_apply_mode(int sc, uint16_t sx, uint16_t sy) {
    chunk_layer_disable();
    cd_build_map(sc);
    chunk_layer_configure(CD_MAP_ADDR, (uint16_t)cd_map_w, (uint16_t)cd_map_h,
                          CD_DEF_ADDR + (uint32_t)sc * 0x800u, CD_META_ADDR,
                          (uint8_t)sc, 0);
    CHUNK_SCROLL_X = sx;
    CHUNK_SCROLL_Y = sy;
}

static void cd_row_clear(int row) {
    volatile uint16_t *tr = TEXT_RAM;
    for (int i = 0; i < 80; i++) tr[row * 80 + i] = 0x0020;
}

static void cd_puts(int row, int col, const char *s, uint8_t fg) {
    volatile uint16_t *tr = TEXT_RAM;
    while (*s && col < 80) {
        tr[row * 80 + col] = (uint16_t)(((uint16_t)fg << 8) | (uint8_t)(*s));
        s++; col++;
    }
}

static void cd_update_label(int sc) {
    static const char *names[5] = { "16x16  ", "32x32  ", "64x64  ", "128x128", "256x256" };
    cd_row_clear(0);
    cd_row_clear(29);
    cd_puts(0, 2, "MYSPECTRUM68 CHUNK BACKGROUND LAYER", 15);
    cd_puts(0, 42, names[sc], 14);
    cd_puts(0, 56, "SCROLL", 11);
    cd_puts(29, 2, "1=16  2=32  3=64  4=128  5=256      ESC=EXIT", 11);
}

static void run_chunk_demo(void) {
    uint16_t saved_text = TEXT_MODE;
    chunk_layer_disable();
    cd_build_metas();
    cd_build_chunks();
    for (uint32_t i = 0; i < 2400; i++) TEXT_RAM[i] = 0x0020;
    TEXT_MODE = 0x0005u;            /* 8x16 characters, transparent background */
    int sc = 4;                     /* start with 256x256 chunks */
    cd_update_label(sc);
    cd_apply_mode(sc, 0, 0);
    uint32_t t = 0;
    volatile uint32_t d;
    for (;;) {
        uint16_t sx = (uint16_t)((t * 2u) & 1023u);
        uint16_t sy = (uint16_t)(t & 511u);
        CHUNK_SCROLL_X = sx;
        CHUNK_SCROLL_Y = sy;
        for (d = 0; d < 60000u; d++) { }
        uint8_t k = KEY_IN;
        if (k) {
            if (k == 27) {
                chunk_layer_disable();
                TEXT_MODE = saved_text;
                return;
            }
            if (k >= '1' && k <= '5') {
                sc = (int)(k - '1');
                cd_update_label(sc);
                cd_apply_mode(sc, sx, sy);
            }
        }
        t++;
    }
}

#endif
