#ifndef ALTDOS_SDK_H
#define ALTDOS_SDK_H
#include <stdint.h>
#include <stddef.h>
#include "fonts.h"

#define DOS_SCREEN_W      640
#define DOS_SCREEN_H      480
#define DOS_VRAM          ((volatile uint8_t  *)0x120000)
#define DOS_BORDER        (*(volatile uint8_t  *)0xF00004)
#define DOS_FRAME_TICK    (*(volatile uint32_t *)0xF00008)
#define DMA_SRC           (*(volatile uint32_t *)0xF00010)
#define DMA_DST           (*(volatile uint32_t *)0xF00014)
#define DMA_LEN           (*(volatile uint32_t *)0xF00018)
#define DMA_VAL           (*(volatile uint8_t  *)0xF0001C)
#define DMA_CMD           (*(volatile uint8_t  *)0xF0001F)
#define DOS_PALETTE       ((volatile uint32_t *)0xF00100)
#define SPR_OAM_BASE      0xF00500
#define SPR_PAT_RAM       ((volatile uint8_t  *)0x1E0000)
#define DOS_KEY           (*(volatile uint8_t  *)0xF00900)
#define DOS_MOUSE_BTN     (*(volatile uint8_t  *)0xF00901)
#define DOS_MOUSE_X       (*(volatile uint16_t *)0xF00904)
#define DOS_MOUSE_Y       (*(volatile uint16_t *)0xF00906)
#define DOS_DISK_DEV      (*(volatile uint8_t  *)0xF0091D)
#define DOS_FILE_NAME_PTR (*(volatile uint32_t *)0xF00910)
#define DOS_FILE_BUF_PTR  (*(volatile uint32_t *)0xF00914)
#define DOS_FILE_CMD      (*(volatile uint8_t  *)0xF0091C)
#define DOS_FILE_LEN      (*(volatile uint32_t *)0xF00918)
#define DOS_CMD_ARG       ((const char *)0x1A0080)
#define BEEP_FREQ         (*(volatile uint16_t *)0xF00700)
#define BEEP_LEN          (*(volatile uint16_t *)0xF00702)
#define AY1_BASE          0xF00710
#define AY2_BASE          0xF00720

enum {
    COL_BLACK = 0, COL_BLUE = 1, COL_RED = 2, COL_MAGENTA = 3,
    COL_GREEN = 4, COL_CYAN = 5, COL_YELLOW = 6, COL_WHITE = 7,
    COL_BRIGHT_BLACK = 8, COL_BRIGHT_BLUE = 9, COL_BRIGHT_RED = 10,
    COL_BRIGHT_MAGENTA = 11, COL_BRIGHT_GREEN = 12, COL_BRIGHT_CYAN = 13,
    COL_BRIGHT_YELLOW = 14, COL_BRIGHT_WHITE = 15
};
enum { KEY_BACKSPACE = 8, KEY_TAB = 9, KEY_ENTER = 13, KEY_UP = 17, KEY_DOWN = 18, KEY_LEFT = 19, KEY_RIGHT = 20, KEY_ESC = 27 };

void *memset(void *s, int c, size_t n) { unsigned char *p = s; while (n--) *p++ = (unsigned char)c; return s; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *a = d; const unsigned char *b = s; while (n--) *a++ = *b++; return d; }
uint32_t __mulsi3(uint32_t a, uint32_t b) { uint32_t r = 0; while (b) { if (b & 1) r += a; a <<= 1; b >>= 1; } return r; }
uint32_t __udivsi3(uint32_t n, uint32_t d) { uint32_t q = 0, r = 0; if (!d) return 0; for (int i = 31; i >= 0; i--) { r = (r << 1) | ((n >> i) & 1); if (r >= d) { r -= d; q |= (1U << i); } } return q; }
int32_t __divsi3(int32_t a, int32_t b) { int neg = 0; uint32_t ua = a, ub = b; if (a < 0) { neg = !neg; ua = -ua; } if (b < 0) { neg = !neg; ub = -ub; } uint32_t q = __udivsi3(ua, ub); return neg ? -(int32_t)q : (int32_t)q; }
uint32_t __umodsi3(uint32_t a, uint32_t b) { return a - __udivsi3(a, b) * b; }
int32_t __modsi3(int32_t a, int32_t b) { int neg = (a < 0); uint32_t ua = neg ? -(uint32_t)a : (uint32_t)a, ub = (b < 0) ? -(uint32_t)b : (uint32_t)b, r = __umodsi3(ua, ub); return neg ? -(int32_t)r : (int32_t)r; }

static inline void dos_strcpy(char *dst, const char *src, int max_len) { int i = 0; while (src[i] && i < max_len - 1) { dst[i] = src[i]; i++; } dst[i] = 0; }
#define JOY1_IN    (*(volatile uint16_t *)0xF00930)
#define JOY2_IN    (*(volatile uint16_t *)0xF00932)
#define CFG_VIDEO  (*(volatile uint8_t  *)0xF00934)
#define CFG_JOY1   (*(volatile uint8_t  *)0xF00935)
#define CFG_JOY2   (*(volatile uint8_t  *)0xF00936)
#define JOY_RIGHT  0x0001
#define JOY_LEFT   0x0002
#define JOY_DOWN   0x0004
#define JOY_UP     0x0008
#define JOY_FIRE1  0x0010
#define JOY_FIRE2  0x0020
#define JOY_FIRE3  0x0040
#define JOY_FIRE4  0x0080
#define JOY_START  0x0100
#define JOY_SELECT 0x0200

static inline void dos_mouse_init(void) {
    uint8_t *pat = (uint8_t *)(0x1E0000 + 63 * 256);
    static const char *arrow[16] = {
        "1...............","11..............","121.............","1221............",
        "12221...........","122221..........","1222221.........","12222221........",
        "122222221.......","1222221111......","1221221.........","121.1221........",
        "11..1221........","1....1221.......",".....1221.......","......11........"
    };
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++)
            pat[y * 16 + x] = (arrow[y][x] == '1') ? 1 : ((arrow[y][x] == '2') ? 15 : 0);
    volatile uint16_t *s = (volatile uint16_t *)(0xF00500 + 63 * 8);
    volatile uint8_t  *b = (volatile uint8_t  *)(0xF00500 + 63 * 8);
    s[0] = DOS_MOUSE_X; s[1] = DOS_MOUSE_Y; b[4] = 63; b[5] = 0; b[6] = 1; b[7] = 0;
}
static inline void dos_mouse_update(void) {
    volatile uint16_t *s = (volatile uint16_t *)(0xF00500 + 63 * 8);
    s[0] = DOS_MOUSE_X; s[1] = DOS_MOUSE_Y;
}
static inline void dos_vsync(void) { dos_mouse_update(); uint32_t t = DOS_FRAME_TICK; while (DOS_FRAME_TICK == t) {} }
static inline void dos_cls(uint8_t c) { DMA_DST = 0x120000; DMA_LEN = 640 * 480; DMA_VAL = c; DMA_CMD = 1; while (DMA_CMD & 1) {} }
static inline void dos_pixel(int x, int y, uint8_t c) { if ((uint32_t)x < 640 && (uint32_t)y < 480) DOS_VRAM[y * 640 + x] = c; }
static inline void dos_fill_rect(int x, int y, int w, int h, uint8_t c) {
    if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; }
    if (x + w > 640) w = 640 - x; if (y + h > 480) h = 480 - y;
    for (int r = 0; r < h && w > 0; r++) { DMA_DST = 0x120000 + (uint32_t)(y + r) * 640 + (uint32_t)x; DMA_LEN = (uint32_t)w; DMA_VAL = c; DMA_CMD = 1; while (DMA_CMD & 1) {} }
}
static inline void dos_rect(int x, int y, int w, int h, uint8_t c) { dos_fill_rect(x, y, w, 1, c); dos_fill_rect(x, y + h - 1, w, 1, c); dos_fill_rect(x, y, 1, h, c); dos_fill_rect(x + w - 1, y, 1, h, c); }
static inline void dos_spr_set(int slot, int x, int y, uint8_t pat, uint8_t attr) { uint32_t b = SPR_OAM_BASE + (uint32_t)(slot & 63) * 8; *(volatile int16_t *)b = (int16_t)x; *(volatile int16_t *)(b + 2) = (int16_t)y; *(volatile uint8_t *)(b + 4) = pat; *(volatile uint8_t *)(b + 5) = attr; }
static inline void dos_spr_hide_all(void) { for (int i = 0; i < 63; i++) dos_spr_set(i, 700, 0, 0, 0); }
static inline void dos_beep(uint16_t f, uint16_t ms) { BEEP_FREQ = f; BEEP_LEN = ms; }
static inline void dos_ay_tone(int chip, int ch, uint16_t per, uint8_t vol) {
    uint32_t b = (chip == 2) ? AY2_BASE : AY1_BASE; ch &= 3;
    *(volatile uint8_t *)(b + ch * 2) = (uint8_t)(per & 0xFF); *(volatile uint8_t *)(b + ch * 2 + 1) = (uint8_t)((per >> 8) & 0x0F);
    uint8_t m = *(volatile uint8_t *)(b + 7); if (!m) m = 0x3F;
    if (vol > 0) m &= ~(1 << ch); else m |= (1 << ch);
    *(volatile uint8_t *)(b + 7) = m; *(volatile uint8_t *)(b + 8 + ch) = vol & 0x0F;
}
static inline void dos_ay_stop(void) { for (int c = 1; c <= 2; c++) for (int ch = 0; ch < 3; ch++) dos_ay_tone(c, ch, 0, 0); }
static uint32_t dos_file_load(const char *fn, void *dst, uint32_t max_l) { dos_strcpy((char *)0x1A0000, fn, 64); DOS_DISK_DEV = 1; DOS_FILE_NAME_PTR = 0x1A0000; DOS_FILE_BUF_PTR = (uint32_t)dst; DOS_FILE_LEN = max_l; DOS_FILE_CMD = 2; for (volatile uint32_t w = 0; w < 2000000UL && (DOS_FILE_CMD == 1 || DOS_FILE_CMD == 2); w++) {} return DOS_FILE_LEN; }
static void dos_file_save(const char *fn, const void *src, uint32_t len) { dos_strcpy((char *)0x1A0000, fn, 64); DOS_DISK_DEV = 1; DOS_FILE_NAME_PTR = 0x1A0000; DOS_FILE_BUF_PTR = (uint32_t)src; DOS_FILE_LEN = len; DOS_FILE_CMD = 1; for (volatile uint32_t w = 0; w < 2000000UL && DOS_FILE_CMD == 1; w++) {} }

static void dos_putc(int x, int y, char ch, uint8_t fg, uint8_t bg, int sc) {
    uint8_t idx = (uint8_t)ch;
    for (int r = 0; r < 8; r++) {
        uint8_t row = font8[idx][r];
        for (int c = 0; c < 8; c++) {
            uint8_t col = (row & (0x80 >> c)) ? fg : bg;
            if (col == 255) continue;
            if (sc <= 1) dos_pixel(x + c, y + r, col);
            else dos_fill_rect(x + c * sc, y + r * sc, sc, sc, col);
        }
    }
}
static void dos_puts(int x, int y, const char *s, uint8_t fg, uint8_t bg, int sc) {
    int step = 8 * (sc <= 1 ? 1 : sc);
    while (*s) { dos_putc(x, y, *s++, fg, bg, sc); x += step; }
}

void dos_main(void);
#define ALTDOS_CACHE_DIR "CACHE/"
#define ALTDOS_APP_CACHE(app, file) "CACHE/" app "/" file
#endif
