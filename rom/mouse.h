#ifndef MOUSE_H
#define MOUSE_H

#include <stdint.h>

#define MOUSE_BTN (*(volatile uint8_t  *)0xF00901)
#define MOUSE_X   (*(volatile uint16_t *)0xF00904)
#define MOUSE_Y   (*(volatile uint16_t *)0xF00906)

static uint8_t mouse_prev_btn = 0;

void mouse_init_cursor(void) {
    // Спрайт №63 в таблице паттернов (0x1E0000 + 63 * 256)
    uint8_t *pat = (uint8_t *)(0x1E0000 + 63 * 256);
    static const char *arrow[16] = {
        "1...............",
        "11..............",
        "121.............",
        "1221............",
        "12221...........",
        "122221..........",
        "1222221.........",
        "12222221........",
        "122222221.......",
        "1222221111......",
        "1221221.........",
        "121.1221........",
        "11..1221........",
        "1....1221.......",
        ".....1221.......",
        "......11........"
    };
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            char c = arrow[y][x];
            // 0=прозрачный, 1=чёрный контур, 15=белая заливка (на аппаратной спрайтовой палитре 0=транспарент, 1=чёрный/синий, 15=белый)
            pat[y * 16 + x] = (c == '1') ? 1 : ((c == '2') ? 15 : 0);
        }
    }
    volatile uint16_t *spr63 = (volatile uint16_t *)(0xF00500 + 63 * 8);
    volatile uint8_t  *spr63_b = (volatile uint8_t *)(0xF00500 + 63 * 8);
    spr63[0] = 320;
    spr63[1] = 240;
    spr63_b[4] = 63; // pattern 63
    spr63_b[5] = 0;
    spr63_b[5] = 1; spr63_b[5] = 1; spr63_b[6] = 1;  // visible = 1
    spr63_b[7] = 0;
}

void mouse_show(int vis) {
    volatile uint8_t *spr63_b = (volatile uint8_t *)(0xF00500 + 63 * 8);
    spr63_b[6] = vis ? 1 : 0;
}

uint8_t mouse_click(void) {
    uint8_t b = MOUSE_BTN;
    uint8_t edge = b & (uint8_t)(~mouse_prev_btn);
    mouse_prev_btn = b;
    return edge;
}

#endif
