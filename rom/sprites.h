#ifndef SPRITES_H
#define SPRITES_H
#include <stdint.h>

#define SPR_REGS ((volatile uint8_t *)0xF00500)
#define SPR_BANK ((uint8_t *)0x1E0000)

/* 6 готовых образов 16x16 в ПЗУ (каждый описан 16 строками по 16 символов цвета 0..F) */
static const char *rom_sprites[6][16] = {
    /* 0: Звездолет (Galaxian / R-Type) */
    {
        "0000000F00000000",
        "0000000F00000000",
        "000000FFF0000000",
        "000000F9F0000000",
        "00000FF9FF000000",
        "00000FFFFF000000",
        "0000FFFFFFF00000",
        "000AFFFFFFFA0000",
        "00AAFFFFFFFAA000",
        "0AAAFF666FFAAA00",
        "AAAAFF666FFAAAA0",
        "A00AFFFFFFFA00A0",
        "0000FF000FF00000",
        "0000EE000EE00000",
        "0000AA000AA00000",
        "0000000000000000"
    },
    /* 1: Летающая тарелка (НЛО) */
    {
        "0000000000000000",
        "000000DDDD000000",
        "00000DDDDDD00000",
        "0000DDDDDDDD0000",
        "000DDDDDDDDDD000",
        "00BBBBBBBBBBBB00",
        "0BBBBBBBBBBBBBB0",
        "BBBB0E0BB0E0BBBB",
        "BBBBBBBBBBBBBBBB",
        "0BBBBBBBBBBBBBB0",
        "00BBBBBBBBBBBB00",
        "0000EE0000EE0000",
        "000EE000000EE000",
        "0000000000000000",
        "0000000000000000",
        "0000000000000000"
    },
    /* 2: Золотая звезда */
    {
        "0000000E00000000",
        "0000000E00000000",
        "000000EEE0000000",
        "000000EEE0000000",
        "0EEEEEEEEEEEEE00",
        "00EEEEEEEEEEE000",
        "000EEEEEEEEE0000",
        "0000EEEEEEE00000",
        "0000EEEEEEE00000",
        "000EEEEEEEEE0000",
        "000EEEE0EEEE0000",
        "00EEEE000EEEE000",
        "0EEEE00000EEEE00",
        "EEEE0000000EEEE0",
        "0000000000000000",
        "0000000000000000"
    },
    /* 3: Веселый смайл */
    {
        "00000EEEEE000000",
        "000EEEEEEEEE0000",
        "00EEEEEEEEEEE000",
        "0EEEEEEEEEEEEE00",
        "0EEE00EEE00EEE00",
        "EEEE00EEE00EEEEE",
        "EEEEEEEEEEEEEEEE",
        "EEEEEEEEEEEEEEEE",
        "EEEEEEEEEEEEEEEE",
        "EEE00EEEEEEE00EE",
        "0EEE00EEEEE00EE0",
        "0EEEE0000000EEE0",
        "00EEEEEEEEEEE000",
        "000EEEEEEEEE0000",
        "00000EEEEE000000",
        "0000000000000000"
    },
    /* 4: Ярко-красный мяч */
    {
        "00000AAAAA000000",
        "000AAAAAAAAA0000",
        "00AAAAFFFAAAA000",
        "0AAAAFFFFFAAAA00",
        "0AAAAFFFFFAAAA00",
        "AAAAAAFFFAAAAAAA",
        "AAAAAAAAAAAAAAAA",
        "AAAAAAAAAAAAAAAA",
        "AAAAAAAAAAAAAAAA",
        "AAAAAAAAAAAAAAAA",
        "0AAAAAAAAAAAAAA0",
        "0AAAAAAAAAAAAAA0",
        "00AAAAAAAAAAAA00",
        "000AAAAAAAAA0000",
        "00000AAAAA000000",
        "0000000000000000"
    },
    /* 5: Зеленый кристалл */
    {
        "0000000C00000000",
        "000000CCC0000000",
        "00000CCCCC000000",
        "0000CCCFCCC00000",
        "000CCCCFCCCC0000",
        "00CCCCCFCCCCC000",
        "0CCCCCCFCCCCCC00",
        "CCCCCCCCCCCCCCC0",
        "0CCCCCCFCCCCCC00",
        "00CCCCCFCCCCC000",
        "000CCCCFCCCC0000",
        "0000CCCFCCC00000",
        "00000CCCCC000000",
        "000000CCC0000000",
        "0000000C00000000",
        "0000000000000000"
    }
};

void spr_clear_all(void) {
    for (int i = 0; i < 512; i++) SPR_REGS[i] = 0;
}

static uint8_t spr_col(char ch) {
    if (ch >= '0' && ch <= '9') return (uint8_t)(ch - '0');
    if (ch >= 'A' && ch <= 'F') return (uint8_t)(ch - 'A' + 10);
    return 0;
}

void init_sprites(void) {
    spr_clear_all();
    for (int p = 0; p < 6; p++) {
        /* OAM pattern memory is packed 4bpp: two pixels per byte, high nibble
         * is the even X column, 128 bytes per 16x16 pattern. */
        uint8_t *dst = SPR_BANK + p * 128;
        for (int y = 0; y < 16; y++) {
            for (int bx = 0; bx < 8; bx++) {
                uint8_t hi = spr_col(rom_sprites[p][y][bx * 2]);
                uint8_t lo = spr_col(rom_sprites[p][y][bx * 2 + 1]);
                dst[y * 8 + bx] = (uint8_t)((hi << 4) | lo);
            }
        }
    }
}

void spr_set(int n, int16_t x, int16_t y, int pat) {
    if (n < 0 || n >= 64) return;
    int off = n * 8;
    SPR_REGS[off + 0] = (x >> 8) & 0xFF;
    SPR_REGS[off + 1] = x & 0xFF;
    SPR_REGS[off + 2] = (y >> 8) & 0xFF;
    SPR_REGS[off + 3] = y & 0xFF;
    if (pat >= 0) SPR_REGS[off + 4] = pat & 0xFF;
    SPR_REGS[off + 5] |= 1; /* Включаем видимость */
}

void spr_attr(int n, uint8_t flags) {
    if (n >= 0 && n < 64) SPR_REGS[n * 8 + 5] = flags;
}
#endif
