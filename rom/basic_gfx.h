#ifndef BASIC_GFX_H
#define BASIC_GFX_H
#include "basic_core.h"

static int basic_gfx_stmt(void) {
    const char *start_p = p;
    if (match_kw("CLS")) cls();
    else if (match_kw("FONT")) {
        int32_t m = eval_expr() >> 16;
        if (m >= 1 && m <= 3) { fmode = m; cls(); }
    }
    else if (match_kw("PAGE")) {
        int32_t p1 = eval_expr() >> 16;
        uint32_t base = p1 ? 0x220000UL : 0x120000UL;
        *(volatile uint32_t *)0xF00000 = base;
        vram = (uint8_t *)base;
    }
    else if (match_kw("CHAR")) { int32_t px = eval_expr() >> 16; skip_sp(); if (*p==44) p++; int32_t py = eval_expr() >> 16; skip_sp(); if (*p==44) p++; char cb[256]; eval_str(cb, 256); int cw = (fmode == 3) ? 16 : 8; for (int i = 0; cb[i]; ++i) putc_xy(px + i * cw, py, cb[i], ink, paper); }
else if (match_kw("WSCROLL")) { int32_t x1 = eval_expr() >> 16; skip_sp(); if (*p==44) p++; int32_t y1 = eval_expr() >> 16; skip_sp(); if (*p==44) p++; int32_t x2 = eval_expr() >> 16; skip_sp(); if (*p==44) p++; int32_t y2 = eval_expr() >> 16; skip_sp(); if (*p==44) p++; int32_t dx = eval_expr() >> 16; skip_sp(); if (*p==44) p++; int32_t dy = eval_expr() >> 16; if (x1 < 0) x1 = 0; if (y1 < 0) y1 = 0; if (x2 > 639) x2 = 639; if (y2 > 479) y2 = 479; uint8_t *vr = (uint8_t *)(*(volatile uint32_t *)0xF00000); for (int32_t y = (dy > 0 ? y2 : y1); (dy > 0 ? y >= y1 : y <= y2); ) { int32_t sy = y - dy; for (int32_t x = (dx > 0 ? x2 : x1); (dx > 0 ? x >= x1 : x <= x2); ) { int32_t sx = x - dx; vr[y * 640 + x] = (sx >= x1 && sx <= x2 && sy >= y1 && sy <= y2) ? vr[sy * 640 + sx] : paper; x += (dx > 0 ? -1 : 1); } y += (dy > 0 ? -1 : 1); } }
else if (match_kw("SPECTRUM")) { BORDER_COLOR = 7; paper = 7; ink = 0; fmode = 3; cls(); }
else if (match_kw("STRIP")) { paper = (eval_expr() >> 16) & 15; }
else if (match_kw("CSIZE")) { int32_t cw_s = eval_expr() >> 16; skip_sp(); if (*p == 44) p++; int32_t ch_s = eval_expr() >> 16; fmode = (cw_s > 0 && ch_s > 0) ? 3 : ((ch_s == 0) ? 2 : 1); }
else if (match_kw("CURSOR")) { int32_t px = eval_expr() >> 16; skip_sp(); if (*p == 44) p++; int32_t py = eval_expr() >> 16; int cw = (fmode == 3) ? 16 : 8; cx = px / cw; cy = py; }
    else if (match_kw("PAN")) { int32_t dx = eval_expr() >> 16; int32_t nx = ((int32_t)*(volatile uint16_t *)0xF00008 + dx) % 640; if (nx < 0) nx += 640; *(volatile uint16_t *)0xF00008 = (uint16_t)nx; }
    else if (match_kw("SCROLL")) { int32_t dy = eval_expr() >> 16; int32_t ny = ((int32_t)*(volatile uint16_t *)0xF0000A + dy) % 480; if (ny < 0) ny += 480; *(volatile uint16_t *)0xF0000A = (uint16_t)ny; }
    else if (match_kw("HWSCROLL")) { int32_t sx = (eval_expr() >> 16) % 640; skip_sp(); if (*p == 44) p++; int32_t sy = (eval_expr() >> 16) % 480; if (sx < 0) sx += 640; if (sy < 0) sy += 480; *(volatile uint16_t *)0xF00008 = (uint16_t)sx; *(volatile uint16_t *)0xF0000A = (uint16_t)sy; }
else if (match_kw("BORDER")) BORDER_COLOR = (eval_expr() >> 16) & 15;
    else if (match_kw("INK"))    ink = (eval_expr() >> 16) & 15;
    else if (match_kw("PAPER"))  paper = (eval_expr() >> 16) & 15;
    else if (match_kw("PLOT")) {
        int32_t x = (eval_expr() + 32768) >> 16; skip_sp(); if (*p == 44) p++;
        int32_t y = (eval_expr() + 32768) >> 16; plot_x = x; plot_y = y; pset(plot_x, plot_y, ink);
    }
    else if (match_kw("DRAW")) {
        int32_t dx = (eval_expr() + 32768) >> 16; skip_sp(); if (*p == 44) p++;
        int32_t dy = (eval_expr() + 32768) >> 16; skip_sp();
        if (*p == 44) { p++; int32_t ang = (eval_expr() + 32768) >> 16; draw_arc(plot_x, plot_y, dx, dy, ang, ink); }
        else draw_line(plot_x, plot_y, plot_x + dx, plot_y + dy, ink);
        plot_x += dx; plot_y += dy;
    }
    else if (match_kw("LINE")) {
        int32_t x1 = (eval_expr() + 32768) >> 16; skip_sp(); if (*p == 44) p++;
        int32_t y1 = (eval_expr() + 32768) >> 16; skip_sp(); if (*p == 44) p++; else match_kw("TO");
        int32_t x2 = (eval_expr() + 32768) >> 16; skip_sp(); if (*p == 44) p++;
        int32_t y2 = (eval_expr() + 32768) >> 16; draw_line(x1, y1, x2, y2, ink);
    }
    else if (match_kw("CIRCLE")) {
        int32_t x = (eval_expr() + 32768) >> 16; skip_sp(); if (*p == 44) p++;
        int32_t y = (eval_expr() + 32768) >> 16; skip_sp(); if (*p == 44) p++;
        int32_t r = (eval_expr() + 32768) >> 16; if (ql_fill) { for (int32_t dy = -r; dy <= r; dy++) for (int32_t dx = -r; dx <= r; dx++) if (dx*dx + dy*dy <= r*r) pset(x + dx, y + dy, ink); } else draw_circle(x, y, r, ink);
    }
    else if (match_kw("SPRITE")) {
        int32_t n = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        int32_t x = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        int32_t y = eval_expr() >> 16; skip_sp();
        int32_t pat = -1;
        if (*p == 44) { p++; pat = eval_expr() >> 16; }
        spr_set(n, x, y, pat);
    }
    else if (match_kw("SPRATTR")) {
        int32_t n = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        int32_t fl = eval_expr() >> 16;
        spr_attr(n, fl & 0xFF);
    }
    else if (match_kw("SPRCLR")) spr_clear_all();
    else if (match_kw("BOX")) {
        int32_t x1 = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        int32_t y1 = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        int32_t x2 = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        int32_t y2 = eval_expr() >> 16; if (ql_fill) { int32_t ax = x1 < x2 ? x1 : x2, bx = x1 < x2 ? x2 : x1, ay = y1 < y2 ? y1 : y2, by = y1 < y2 ? y2 : y1; for (int32_t yy = ay; yy <= by; yy++) for (int32_t xx = ax; xx <= bx; xx++) pset(xx, yy, ink); } else draw_box(x1, y1, x2, y2, ink);
    }
    else if (match_kw("FILL")) {
        int32_t x = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        int32_t y = eval_expr() >> 16; flood_fill(x, y, ink);
    }
    else if (match_kw("WINDOW")) {
        int32_t x = eval_expr() >> 16; skip_sp();
        if (*p == 44) {
            p++; int32_t y = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
            int32_t w = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
            int32_t h = eval_expr() >> 16;
            if (x < 0) x = 0; if (y < 0) y = 0;
            if (x + w > 640) w = 640 - x; if (y + h > 480) h = 480 - y;
            win_x = x; win_y = y; win_w = w; win_h = h; cx = 0; cy = 0;
            /* The hardware text overlay is not clipped to WINDOW.  Use the
             * graphics path while a sub-window is active. */
            TEXT_MODE = 0;
        } else {
            win_x = 0; win_y = 0; win_w = 640; win_h = 480; cx = 0; cy = 0;
            TEXT_MODE = check_hw_text() ? (((fmode == 2) ? 2 : ((fmode == 3) ? 3 : 1)) | 4) : 0;
        }
    }
    else if (match_kw("BRIGHT")) { zx_bright = (eval_expr() != 0) ? 1 : 0; if (zx_bright) { ink |= 8; paper |= 8; } else { ink &= 7; paper &= 7; } }
    else if (match_kw("INVERSE")) { if (eval_expr() != 0) { uint8_t t = ink; ink = paper; paper = t; } }
    else if (match_kw("OVER"))  { zx_over  = (eval_expr() != 0) ? 1 : 0; }
    else if (match_kw("FLASH")) { zx_flash = (eval_expr() != 0) ? 1 : 0; }
    else if (match_kw("PRINT")) {
        int nl = 1;
        if (match_kw("AT")) {
            int32_t row = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
            int32_t col = eval_expr() >> 16; skip_sp(); if (*p == ';') p++;
            int cw = (fmode == 3) ? 16 : 8, ch = (fmode == 2) ? 8 : 16;
            cx = col; cy = row * ch;
        }
        while (*p) {
            skip_sp(); if (!*p) break;
            if (is_str_expr()) { char sbuf[256]; eval_str(sbuf, 256); print(sbuf); }
            else print_fp(eval_expr());
            skip_sp();
            if (*p == ';') { p++; nl = 0; } else if (*p == 44) { p++; print("  "); nl = 0; } else { nl = 1; break; }
        }
        if (nl) print("\n");
    }
    return p != start_p;
}

#endif
