#ifndef VIDEO_H
#define VIDEO_H

#include <stdint.h>
#include "fonts.h"

#define VIDEO_BASE   (*(volatile uint32_t *)0xF00000)
#define BORDER_COLOR (*(volatile uint8_t  *)0xF00004)
#define PALETTE      ((volatile uint32_t *)0xF00100)

static const uint32_t pal[16] = {
    0x000000, 0x0000CD, 0xCD0000, 0xCD00CD, 0x00CD00, 0x00CDCD, 0xCDCD00, 0xCDCDCD,
    0x000000, 0x0000FF, 0xFF0000, 0xFF00FF, 0x00FF00, 0x00FFFF, 0xFFFF00, 0xFFFFFF
};

uint8_t *vram = (uint8_t *)0x110000;
int cx = 0, cy = 0, fmode = 1, ink = 0, paper = 7;
int win_x = 0, win_y = 0, win_w = 640, win_h = 480;

int char_w(void) { return (fmode == 3) ? 16 : 8; }
int char_h(void) { return (fmode == 2) ? 8 : 16; }

void init_box_chars(void);
static int box_inited = 0;
void cls(void) {
    if (!box_inited) { init_box_chars(); box_inited = 1; }
    uint32_t fill = (uint32_t)paper * 0x01010101UL;
    if (win_x == 0 && win_y == 0 && win_w == 640 && win_h == 480) {
        uint32_t *v32 = (uint32_t *)vram;
        for (int i = 0; i < 76800; i++) v32[i] = fill;
    } else {
        for (int y = win_y; y < win_y + win_h; y++) {
            int x = win_x, end_x = win_x + win_w;
            while (x < end_x && (((uintptr_t)&vram[y * 640 + x]) & 3)) vram[y * 640 + x++] = paper;
            uint32_t *v32 = (uint32_t *)&vram[y * 640 + x];
            while (x + 4 <= end_x) { *v32++ = fill; x += 4; }
            while (x < end_x) vram[y * 640 + x++] = paper;
        }
    }
    cx = 0; cy = 0;
}

void putc_xy(int x, int y, char ch, uint8_t fg, uint8_t bg) {
    uint8_t c = (uint8_t)ch; 
    if (fmode == 3) {
        const uint8_t *g = font8[c];
        for (int r = 0; r < 8; r++) {
            uint8_t row = g[r];
            for (int col = 0; col < 8; col++) {
                uint8_t color = (row & (0x80 >> col)) ? fg : bg;
                int px = x + col * 2, py = y + r * 2;
                if (px + 1 < 640 && py + 1 < 480) {
                    vram[py * 640 + px] = color; vram[py * 640 + px + 1] = color;
                    vram[(py + 1) * 640 + px] = color; vram[(py + 1) * 640 + px + 1] = color;
                }
            }
        }
        return;
    }
    int h = (fmode == 2) ? 8 : 16;
    const uint8_t *g = (fmode == 2) ? font8[c] : font16[(uint8_t)c];
    for (int r = 0; r < h; r++) {
        uint8_t row = g[r];
        for (int col = 0; col < 8; col++)
            if (x + col < 640 && y + r < 480)
                vram[(y + r) * 640 + (x + col)] = (row & (0x80 >> col)) ? fg : bg;
    }
}

void print(const char *s) {
    int cw = char_w(), ch = char_h();
    int max_cols = win_w / cw;
    int max_h = (win_y == 0 && win_h == 480) ? 464 : win_h;
    while (*s) {
        if (*s == 10) { cx = 0; cy += ch; }
        else {
            if (cx >= max_cols) { cx = 0; cy += ch; }
            if (cy + ch > max_h) cls();
            putc_xy(win_x + cx * cw, win_y + cy, *s, ink, paper);
            cx++;
        }
        if (cy + ch > max_h) cls();
        s++;
    }
}

void print_int(int32_t v) {
    char buf[16]; int i = 0;
    if (v < 0) { print("-"); v = -v; }
    if (v == 0) { print("0"); return; }
    while (v > 0) { buf[i++] = '0' + (v % 10); v /= 10; }
    while (i > 0) { char s[2] = { buf[--i], 0 }; print(s); }
}


void print_fp(int32_t v) {
    if (v < 0) { print("-"); v = -v; }
    int32_t ip = v >> 16;
    uint32_t frac = (uint32_t)(v & 0xFFFF);
    print_int(ip);
    if (frac > 0) {
        uint32_t dec = (frac * 10000UL + 32768UL) >> 16;
        if (dec >= 10000) dec = 9999;
        if (dec > 0) {
            char buf[8];
            buf[0] = '.';
            buf[1] = '0' + (dec / 1000) % 10;
            buf[2] = '0' + (dec / 100) % 10;
            buf[3] = '0' + (dec / 10) % 10;
            buf[4] = '0' + dec % 10;
            int end = 4;
            while (end > 1 && buf[end] == '0') end--;
            buf[end + 1] = 0;
            print(buf);
        }
    }
}

void draw_copyright(void) {
    int saved = fmode; fmode = 3;
    const char *msg = "\x7F Kondrashkin Research Ltd 2016";
    int len = 0; while (msg[len]) len++;
    int x = (640 - len * 16) / 2;
    for (int i = 0; i < len; i++) putc_xy(x + i * 16, 452, msg[i], 0, 7);
    fmode = saved;
}
int plot_x = 0, plot_y = 0;

void init_palette(void) {
    for (int i = 0; i < 16; i++) PALETTE[i] = pal[i];
    for (int i = 16; i < 256; i++) {
        uint8_t r = ((i - 16) % 6) * 51;
        uint8_t g = (((i - 16) / 6) % 6) * 51;
        uint8_t b = (((i - 16) / 36) % 6) * 51;
        PALETTE[i] = ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
    }
}

void pset(int x, int y, uint8_t c) { if (x >= 0 && x < 640 && y >= 0 && y < 480) vram[y * 640 + x] = c; }

void draw_line(int x0, int y0, int x1, int y1, uint8_t c) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? -(y1 - y0) : -(y0 - y1), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;
    while (1) {
        pset(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void draw_circle(int xc, int yc, int r, uint8_t c) {
    int x = 0, y = r, d = 3 - 2 * r;
    while (y >= x) {
        pset(xc+x, yc+y, c); pset(xc-x, yc+y, c); pset(xc+x, yc-y, c); pset(xc-x, yc-y, c);
        pset(xc+y, yc+x, c); pset(xc-y, yc+x, c); pset(xc+y, yc-x, c); pset(xc-y, yc-x, c);
        x++;
        if (d > 0) { y--; d = d + 4 * (x - y) + 10; } else d = d + 4 * x + 6;
    }
}

void draw_box(int x0, int y0, int x1, int y1, uint8_t c) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    if (x1 > 639) x1 = 639; if (y1 > 479) y1 = 479;
    uint32_t fill = (uint32_t)c * 0x01010101UL;
    for (int y = y0; y <= y1; y++) {
        int x = x0;
        while (x <= x1 && (((uintptr_t)&vram[y * 640 + x]) & 3)) vram[y * 640 + x++] = c;
        uint32_t *v32 = (uint32_t *)&vram[y * 640 + x];
        while (x + 4 <= x1 + 1) { *v32++ = fill; x += 4; }
        while (x <= x1) vram[y * 640 + x++] = c;
    }
}

static const int16_t sin_tab[91] = {
    0,18,36,54,71,89,107,125,143,160,178,195,213,230,248,265,282,299,316,333,350,367,384,400,416,433,449,465,481,496,
    512,527,543,558,573,587,602,616,630,644,658,672,685,698,711,724,737,749,761,773,784,796,807,818,828,839,849,859,868,878,
    887,896,904,912,920,928,935,942,949,956,962,968,974,979,984,989,994,998,1002,1005,1008,1011,1014,1016,1018,1020,1022,1023,1023,1024,1024
};
int32_t isin(int deg) { deg%=360; if(deg<0)deg+=360; if(deg<=90)return sin_tab[deg]; if(deg<=180)return sin_tab[180-deg]; if(deg<=270)return -sin_tab[deg-180]; return -sin_tab[360-deg]; }
int32_t icos(int deg) { return isin(deg + 90); }

void draw_arc(int x0, int y0, int dx, int dy, int ang, uint8_t c) {
    if (ang == 0 || (dx == 0 && dy == 0)) { draw_line(x0, y0, x0 + dx, y0 + dy, c); return; }
    int half = ang / 2; int32_t sh = isin(half), ch = icos(half);
    if (sh == 0) { draw_line(x0, y0, x0 + dx, y0 + dy, c); return; }
    int32_t mx = x0 + dx / 2, my = y0 + dy / 2;
    int32_t cx = mx - (dy * ch) / (2 * sh), cy = my + (dx * ch) / (2 * sh);
    int32_t rx = x0 - cx, ry = y0 - cy;
    int steps = (ang < 0 ? -ang : ang) / 3; if (steps < 8) steps = 8;
    int px = x0, py = y0;
    for (int i = 1; i <= steps; i++) {
        int a = (ang * i) / steps; int32_t ca = icos(a), sa = isin(a);
        int nx = cx + (rx * ca - ry * sa) / 1024, ny = cy + (rx * sa + ry * ca) / 1024;
        draw_line(px, py, nx, ny, c); px = nx; py = ny;
    }
}

void flood_fill(int sx, int sy, uint8_t new_c) {
    if (sx < 0 || sx >= 640 || sy < 0 || sy >= 480) return;
    uint8_t old_c = vram[sy * 640 + sx];
    if (old_c == new_c) return;
    uint32_t *stk = (uint32_t *)0x1C0000; int sp = 0;
    stk[sp++] = ((uint32_t)sy << 16) | (uint32_t)sx;
    while (sp > 0 && sp < 65000) {
        uint32_t pt = stk[--sp]; int x = pt & 0xFFFF, y = pt >> 16;
        if (x < 0 || x >= 640 || y < 0 || y >= 480 || vram[y * 640 + x] != old_c) continue;
        int lx = x, rx = x;
        while (lx > 0 && vram[y * 640 + lx - 1] == old_c) lx--;
        while (rx < 639 && vram[y * 640 + rx + 1] == old_c) rx++;
        for (int i = lx; i <= rx; i++) {
            vram[y * 640 + i] = new_c;
            if (y > 0 && vram[(y - 1) * 640 + i] == old_c && sp < 65000) stk[sp++] = ((uint32_t)(y - 1) << 16) | (uint32_t)i;
            if (y < 479 && vram[(y + 1) * 640 + i] == old_c && sp < 65000) stk[sp++] = ((uint32_t)(y + 1) << 16) | (uint32_t)i;
        }
    }
}
#endif
