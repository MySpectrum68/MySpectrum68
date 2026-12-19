#include "altdos_sdk.h"

static void btn(int x, int y, int w, int h, const char *lbl, int active, uint8_t on_col) {
    uint8_t bg = active ? on_col : 8;
    uint8_t fg = active ? 0 : 15;
    dos_fill_rect(x, y, w, h, bg);
    dos_rect(x, y, w, h, active ? 15 : 7);
    dos_puts(x + 6, y + (h - 16) / 2, lbl, fg, bg, 1);
}

static void draw_pad(int px, int py, const char *name, uint16_t j) {
    dos_fill_rect(px, py, 260, 185, 0);
    dos_rect(px, py, 260, 185, 15);
    dos_puts(px + 12, py + 8, name, 14, 0, 1);
    char hx[8] = "0x0000";
    const char *hd = "0123456789ABCDEF";
    hx[2] = hd[(j >> 12) & 15]; hx[3] = hd[(j >> 8) & 15];
    hx[4] = hd[(j >> 4) & 15];  hx[5] = hd[j & 15];
    dos_puts(px + 196, py + 8, hx, j ? 10 : 7, 0, 1);

    btn(px + 16,  py + 34, 60, 20, "  L  ", (j & 0x400) != 0, 10);
    btn(px + 184, py + 34, 60, 20, "  R  ", (j & 0x800) != 0, 10);

    btn(px + 44, py + 66,  28, 28, "U", (j & JOY_UP) != 0, 14);
    btn(px + 44, py + 126, 28, 28, "D", (j & JOY_DOWN) != 0, 14);
    btn(px + 16, py + 96,  28, 28, "L", (j & JOY_LEFT) != 0, 14);
    btn(px + 72, py + 96,  28, 28, "R", (j & JOY_RIGHT) != 0, 14);

    btn(px + 108, py + 82,  44, 22, "SEL", (j & JOY_SELECT) != 0, 11);
    btn(px + 108, py + 112, 44, 22, "STA", (j & JOY_START) != 0, 11);

    btn(px + 194, py + 66,  28, 28, "Y", (j & JOY_FIRE4) != 0, 12);
    btn(px + 194, py + 126, 28, 28, "A", (j & JOY_FIRE1) != 0, 10);
    btn(px + 166, py + 96,  28, 28, "X", (j & JOY_FIRE3) != 0, 9);
    btn(px + 222, py + 96,  28, 28, "B", (j & JOY_FIRE2) != 0, 12);
}

void dos_main(void) {
    dos_cls(1);
    dos_puts(136, 24, "MySpectrum68 / MiSTer FPGA - JOYSTICK TESTER", 14, 1, 1);
    dos_puts(116, 440, "Press ESC to return to ALT-DOS 68 | F11 -> 3: Setup", 15, 1, 1);
    uint16_t p1 = 0xFFFF, p2 = 0xFFFF;
    while (1) {
        uint16_t j1 = JOY1_IN, j2 = JOY2_IN;
        if (j1 != p1) { draw_pad(40, 120, "JOY1 (0xF00930)", j1); p1 = j1; }
        if (j2 != p2) { draw_pad(340, 120, "JOY2 (0xF00932)", j2); p2 = j2; }
        if (DOS_KEY == 27) break;
        dos_vsync();
    }
}
