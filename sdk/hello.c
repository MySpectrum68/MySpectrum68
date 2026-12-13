#include "altdos_sdk.h"
void dos_main(void) {
    DOS_BORDER = COL_BLUE; dos_mouse_init(); dos_cls(COL_BLACK);
    dos_fill_rect(60, 40, 520, 380, COL_BLUE);
    dos_rect(60, 40, 520, 380, COL_BRIGHT_WHITE);
    dos_fill_rect(60, 40, 520, 28, COL_CYAN);
    dos_puts(74, 46, "ALT-DOS 68 SDK :: HELLO.BIN (M68000)", COL_BLACK, 255, 2);
    dos_puts(80, 90, "Mouse LMB: Draw | RMB: Color | SPACE: AY Chord | ESC: Exit", COL_BRIGHT_YELLOW, 255, 1);
    dos_fill_rect(80, 120, 480, 280, COL_BLACK);
    dos_rect(80, 120, 480, 280, COL_BRIGHT_CYAN);
    uint8_t br = COL_BRIGHT_YELLOW;
    for (;;) {
        dos_vsync();
        int mx = DOS_MOUSE_X, my = DOS_MOUSE_Y; uint8_t mb = DOS_MOUSE_BTN;
        if ((mb & 1) && mx >= 84 && mx <= 554 && my >= 124 && my <= 394) dos_fill_rect(mx - 2, my - 2, 5, 5, br);
        if (mb & 2) { br = (uint8_t)(((br + 1) & 15) | 8); dos_beep(600, 20); while (DOS_MOUSE_BTN & 2) {} }
        uint8_t k = DOS_KEY;
        if (k == KEY_ESC) break;
        if (k == ' ') { dos_ay_tone(1, 0, 284, 13); dos_ay_tone(1, 1, 225, 13); dos_ay_tone(1, 2, 190, 13); for (int d = 0; d < 12; d++) dos_vsync(); dos_ay_stop(); }
    }
    dos_ay_stop(); dos_spr_hide_all();
}
