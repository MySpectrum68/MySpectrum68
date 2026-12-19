#ifndef PAINT_H
#define PAINT_H

#include <stdint.h>
#include "video.h"
#include "data.h"
#include "mouse.h"

#ifndef DISK_DEV
#define DISK_DEV      (*(volatile uint8_t  *)0xF0091D)
#define TAPE_NAME_PTR (*(volatile uint32_t *)0xF00910)
#define TAPE_BUF_PTR  (*(volatile uint32_t *)0xF00914)
#define TAPE_LEN      (*(volatile uint32_t *)0xF00918)
#endif

#define ART_W 640
#define ART_H 480
#define ART_X0 0
#define ART_Y0 0

static uint8_t *art_canvas = (uint8_t *)0x320000;
static uint8_t *art_undo   = (uint8_t *)0x380000;
static char art_filename[32] = "ART01.BMP";

static void art_rect_outline(int x0, int y0, int x1, int y1, uint8_t c) {
    draw_line(x0, y0, x1, y0, c);
    draw_line(x0, y1, x1, y1, c);
    draw_line(x0, y0, x0, y1, c);
    draw_line(x1, y0, x1, y1, c);
}

static void art_puts(int col, int row, const char *s, uint8_t fg, uint8_t bg) {
    for (int i = 0; s[i] && (col + i) < 80; i++)
        putc_xy((col + i) * 8, row * 16, s[i], fg, bg);
}

static void art_save_undo(void) { memcpy(art_undo, art_canvas, ART_W * ART_H); }

static void art_pset(int x, int y, uint8_t c) {
    if (x >= 0 && x < ART_W && y >= 0 && y < ART_H) art_canvas[y * ART_W + x] = c;
}

static uint8_t art_pget(int x, int y) {
    if (x >= 0 && x < ART_W && y >= 0 && y < ART_H) return art_canvas[y * ART_W + x];
    return 0;
}

static void art_brush_dot(int x, int y, uint8_t c, int sz) {
    int r = sz / 2;
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++) art_pset(x + dx, y + dy, c);
}

static void art_line(int x0, int y0, int x1, int y1, uint8_t c, int sz) {
    int dx = x1 - x0; if (dx < 0) dx = -dx;
    int dy = y1 - y0; if (dy < 0) dy = -dy;
    int sx = (x0 < x1) ? 1 : -1, sy = (y0 < y1) ? 1 : -1, err = dx - dy;
    while (1) {
        art_brush_dot(x0, y0, c, sz);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

static void art_rect(int x0, int y0, int x1, int y1, uint8_t c, int filled) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (filled) {
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) art_pset(x, y, c);
    } else {
        art_line(x0, y0, x1, y0, c, 1); art_line(x0, y1, x1, y1, c, 1);
        art_line(x0, y0, x0, y1, c, 1); art_line(x1, y0, x1, y1, c, 1);
    }
}

static void art_circle(int cx0, int cy0, int r, uint8_t c) {
    int x = r, y = 0, err = 0;
    while (x >= y) {
        art_pset(cx0 + x, cy0 + y, c); art_pset(cx0 + y, cy0 + x, c);
        art_pset(cx0 - y, cy0 + x, c); art_pset(cx0 - x, cy0 + y, c);
        art_pset(cx0 - x, cy0 - y, c); art_pset(cx0 - y, cy0 - x, c);
        art_pset(cx0 + y, cy0 - x, c); art_pset(cx0 + x, cy0 - y, c);
        y++;
        if (err <= 0) err += 2 * y + 1;
        if (err > 0) { x--; err -= 2 * x + 1; }
    }
}

static void art_fill(int sx, int sy, uint8_t new_c) {
    if (sx < 0 || sx >= ART_W || sy < 0 || sy >= ART_H) return;
    uint8_t old_c = art_pget(sx, sy);
    if (old_c == new_c) return;
    uint32_t *stk = (uint32_t *)0x480000; int sp = 0;
    stk[sp++] = ((uint32_t)sy << 16) | (uint32_t)sx;
    art_pset(sx, sy, new_c);
    while (sp > 0 && sp < 65000) {
        uint32_t p = stk[--sp];
        int x = (int)(p & 0xFFFF), y = (int)(p >> 16);
        if (x > 0 && art_pget(x - 1, y) == old_c) { art_pset(x - 1, y, new_c); stk[sp++] = ((uint32_t)y << 16) | (x - 1); }
        if (x + 1 < ART_W && art_pget(x + 1, y) == old_c) { art_pset(x + 1, y, new_c); stk[sp++] = ((uint32_t)y << 16) | (x + 1); }
        if (y > 0 && art_pget(x, y - 1) == old_c) { art_pset(x, y - 1, new_c); stk[sp++] = ((uint32_t)(y - 1) << 16) | x; }
        if (y + 1 < ART_H && art_pget(x, y + 1) == old_c) { art_pset(x, y + 1, new_c); stk[sp++] = ((uint32_t)(y + 1) << 16) | x; }
    }
}

static void art_save_bmp(const char *fname) {
    uint8_t *bmp = (uint8_t *)0x3E0000;
    uint32_t img_size = ART_W * ART_H * 3, file_size = 54 + img_size;
    for (int i = 0; i < 54; i++) bmp[i] = 0;
    bmp[0] = 'B'; bmp[1] = 'M';
    bmp[2] = file_size & 0xFF; bmp[3] = (file_size >> 8) & 0xFF;
    bmp[4] = (file_size >> 16) & 0xFF; bmp[5] = (file_size >> 24) & 0xFF;
    bmp[10] = 54; bmp[14] = 40;
    bmp[18] = ART_W & 0xFF; bmp[19] = (ART_W >> 8) & 0xFF;
    bmp[22] = ART_H & 0xFF; bmp[23] = (ART_H >> 8) & 0xFF;
    bmp[26] = 1; bmp[28] = 24;
    bmp[34] = img_size & 0xFF; bmp[35] = (img_size >> 8) & 0xFF;
    bmp[36] = (img_size >> 16) & 0xFF; bmp[37] = (img_size >> 24) & 0xFF;
    volatile uint32_t *pal = (volatile uint32_t *)0xF00100;
    uint8_t *dst = &bmp[54];
    for (int y = ART_H - 1; y >= 0; y--) {
        for (int x = 0; x < ART_W; x++) {
            uint32_t rgb = pal[art_canvas[y * ART_W + x]];
            *dst++ = (uint8_t)(rgb & 0xFF); *dst++ = (uint8_t)((rgb >> 8) & 0xFF); *dst++ = (uint8_t)((rgb >> 16) & 0xFF);
        }
    }
    scpy((char *)0x1A0000, fname, 64); for (int j = 0; j < 63 && fname[j]; j++) ((volatile char *)0xF00E00)[j] = fname[j];
    DISK_DEV = 1; TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x3E0000; TAPE_LEN = file_size; tape_exec(1);
}


static int art_prompt_name(const char *title, char *buf) {
    char tmp[32];
    scpy(tmp, buf, 31);
    int len = slen(tmp);
    while (1) {
        draw_box(160, 190, 480, 270, 1);
        art_rect_outline(160, 190, 480, 270, 15);
        art_puts(22, 12, title, 14, 1);
        for (int c = 22; c < 56; c++) putc_xy(c * 8, 14 * 16, ' ', 15, 4);
        art_puts(22, 14, tmp, 15, 4);
        putc_xy((22 + len) * 8, 14 * 16, '_', 14, 4);
        uint8_t k = 0;
        while (!(k = KEY_IN)) {}
        if (k == 13 && len > 0) { scpy(buf, tmp, 31); return 1; }
        else if (k == 27) return 0;
        else if (k == 8 && len > 0) tmp[--len] = 0;
        else if (k >= 32 && k != 127 && len < 26) { tmp[len++] = (char)k; tmp[len] = 0; }
    }
}

static void art_draw_icon(int x0, int y0, int tid, int act) {
    uint8_t bg = act ? 15 : 7, hi = act ? 8 : 15, lo = act ? 15 : 8;
    draw_box(x0, y0, x0 + 21, y0 + 21, bg);
    draw_line(x0, y0, x0 + 21, y0, hi); draw_line(x0, y0, x0, y0 + 21, hi);
    draw_line(x0, y0 + 21, x0 + 21, y0 + 21, lo); draw_line(x0 + 21, y0, x0 + 21, y0 + 21, lo);
    static const char *ic[10][16] = {
        {"................","...........11...","..........1221..",".........12221..","........12221...",".......12221....","......12221.....",".....12221......","....12221.......","...12221........","..13321.........","..1331..........","..111...........","..1.............","................","................"},
        {"................","............11..","...........1221.","..........12221.",".........12221..","........12221...",".......11111....","......13331.....",".....13331......","....13331.......","...13331........","..1331..........",".111............","................","................","................"},
        {"................","..............11",".............121","............11..","...........1....","..........1.....",".........1......","........1.......",".......1........","......1.........",".....1..........","....1...........","..11............",".121............",".11.............","................"},
        {"................","................","..111111111111..","..1..........1..","..1..........1..","..1..........1..","..1..........1..","..1..........1..","..1..........1..","..1..........1..","..1..........1..","..111111111111..","................","................","................","................"},
        {"................","................","..111111111111..","..133333333331..","..133333333331..","..133333333331..","..133333333331..","..133333333331..","..133333333331..","..133333333331..","..133333333331..","..111111111111..","................","................","................","................"},
        {"................",".....111111.....","...11......11...","..1..........1..","..1..........1..",".1............1.",".1............1.",".1............1.",".1............1.",".1............1.","..1..........1..","..1..........1..","...11......11...",".....111111.....","................","................"},
        {"................",".......11.......","......1..1......",".....1....1.....","....11111111....","...1222222221...","..122222222221..",".131222222221...",".131.1222221....",".131..12221.....","..1....111......","..3.............",".333............","..3.............","................","................"},
        {"................","...........111..","..........11111.","..........11111.",".........11111..","........12221...",".......12221....","......12221.....",".....12221......","....12221.......","...12221........","..12221.........","..111...........",".1..............","................","................"},
        {"................","................",".......1111111..","......12222221..",".....12222221...","....12222221....","...13333331.....","..13333331......",".13333331.......",".1333331........",".111111.........","................","................","................","................","................"},
        {"................","....11111.......","..112222211.....",".12222222221....",".12221222221....",".12211122221....",".12221222221....",".12222222221....","..112222211.....","....11111.11....","...........111..","............111.",".............111","..............11","................","................"}
    };
    int ox = x0 + 3 + (act ? 1 : 0), oy = y0 + 3 + (act ? 1 : 0);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        char ch = ic[tid][y][x]; if (ch == '.') continue;
        vram[(oy + y) * 640 + (ox + x)] = (ch == '1') ? 0 : ((ch == '2') ? 14 : 1);
    }
}

void run_paint(const char *open_file) {
    uint16_t saved_tmode = TEXT_MODE; TEXT_MODE = 0;
    int saved_fmode = fmode;
    fmode = 1;
    mouse_show(1);

    memset(art_canvas, 15, ART_W * ART_H);
    if (open_file && open_file[0]) {
        scpy(art_filename, open_file, 31);
        scpy((char *)0x1A0000, open_file, 64);
        DISK_DEV = 1;
        TAPE_NAME_PTR = 0x1A0000;
        tape_exec(5);
        memcpy(art_canvas, (const void *)0x120000, ART_W * ART_H);
    }
    art_save_undo();

    const char *t_names[9] = {
        "[P]Pen ", "[B]Brsh", "[L]Line", "[R]Rect", "[M]Box ",
        "[C]Circ", "[F]Fill", "[I]Pick", "[E]Eras"
    };
    int tool = 0;
    uint8_t fg_col = 0;
    uint8_t bg_col = 15;
    int show_hud = 1;
    int zoom_mode = 0;
    int zoom_ox = 0, zoom_oy = 0;

    int drawing = 0;
    int prev_cx = -1, prev_cy = -1;
    int start_cx = -1, start_cy = -1;
    char status_txt[32] = "640x480";
    int redraw = 1;

    while (1) {
        if (redraw) {
            redraw = 0;
            BORDER_COLOR = 0;

            if (!zoom_mode) {
                memcpy((void *)0x120000, art_canvas, ART_W * ART_H);
            } else {
                for (int y = 0; y < 120; y++) {
                    for (int x = 0; x < 160; x++) {
                        uint8_t col = art_pget(zoom_ox + x, zoom_oy + y);
                        int sx = x * 4, sy = y * 4;
                        for (int dy = 0; dy < 4; dy++)
                            for (int dx = 0; dx < 4; dx++)
                                vram[(sy + dy) * 640 + (sx + dx)] = col;
                    }
                }
            }

            if (show_hud) {
                // Верхняя панель управления
                for (int c = 0; c < 80; c++) putc_xy(c * 8, 0, ' ', 15, 1);
                art_puts(1, 0, "ARTSTUDIO-68:", 14, 1);
                art_puts(15, 0, art_filename, 15, 1);
                art_puts(30, 0, "[Tab]Hide [S]Save [O]Open [Z]Zoom [U]Undo [N]New [Esc]", 11, 1);

                draw_box(2, 18, 55, 198, 8);
                art_rect_outline(2, 18, 55, 198, 15);
                for (int t = 0; t < 10; t++) {
                    int ix = 5 + (t & 1) * 24, iy = 22 + (t >> 1) * 24;
                    art_draw_icon(ix, iy, t, (t == 9) ? zoom_mode : (t == tool));
                }
                draw_box(22, 154, 48, 178, bg_col); art_rect_outline(22, 154, 48, 178, 15);
                draw_box(8, 146, 34, 170, fg_col);  art_rect_outline(8, 146, 34, 170, 15);
                for (int i = 0; status_txt[i] && i < 6; i++) putc_xy(6 + i * 8, 181, status_txt[i], 14, 8);

                // Нижняя выдвижная палитра 256 цветов
                draw_box(2, 438, 637, 478, 8);
                art_rect_outline(2, 438, 637, 478, 15);
                for (int c = 0; c < 16; c++) {
                    draw_box(6 + c * 7, 441, 6 + c * 7 + 5, 475, (uint8_t)c);
                    art_rect_outline(6 + c * 7, 441, 6 + c * 7 + 5, 475, 0);
                }
                for (int c = 16; c < 256; c++) {
                    int idx = c - 16;
                    int px = 124 + (idx % 120) * 4;
                    int py = 441 + (idx / 120) * 18;
                    draw_box(px, py, px + 3, py + 16, (uint8_t)c);
                }
            }
        }

        int mx = MOUSE_X, my = MOUSE_Y;
        uint8_t mb = MOUSE_BTN;
        uint8_t mc = mouse_click();
        int over_hud = 0;

        if (show_hud) {
            if (my < 18 || (mx <= 55 && my >= 18 && my <= 198) || my >= 438) over_hud = 1;
            if (over_hud && (mc & 3)) {
                if (mx >= 5 && mx < 53 && my >= 22 && my < 22 + 5 * 24) {
                    int tid = ((my - 22) / 24) * 2 + ((mx - 5) / 24);
                    if (tid == 9) { zoom_mode = !zoom_mode; if (zoom_mode) { zoom_ox = 240; zoom_oy = 180; } }
                    else if (tid >= 0 && tid < 9) tool = tid;
                    redraw = 1;
                } else if (my >= 441 && my <= 475) {
                    uint8_t picked = fg_col;
                    if (mx >= 6 && mx < 6 + 16 * 7) picked = (uint8_t)((mx - 6) / 7);
                    else if (mx >= 124 && mx < 604) {
                        int col_i = (mx - 124) / 4;
                        int row_i = (my - 441) / 18;
                        picked = (uint8_t)(16 + row_i * 120 + col_i);
                    }
                    if (mc & 1) fg_col = picked;
                    if (mc & 2) bg_col = picked;
                    redraw = 1;
                }
            }
        }

        if (!over_hud || drawing) {
            int cx_p = zoom_mode ? (zoom_ox + mx / 4) : mx;
            int cy_p = zoom_mode ? (zoom_oy + my / 4) : my;
            uint8_t active_c = (mb & 2) ? bg_col : fg_col;

            if ((mc & 3) && !drawing) {
                art_save_undo();
                drawing = 1;
                start_cx = prev_cx = cx_p;
                start_cy = prev_cy = cy_p;
                if (tool == 0) { art_pset(cx_p, cy_p, active_c); redraw = 1; }
                else if (tool == 1) { art_brush_dot(cx_p, cy_p, active_c, 5); redraw = 1; }
                else if (tool == 8) { art_brush_dot(cx_p, cy_p, bg_col, 7); redraw = 1; }
                else if (tool == 6) { art_fill(cx_p, cy_p, active_c); drawing = 0; redraw = 1; }
                else if (tool == 7) {
                    uint8_t pc = art_pget(cx_p, cy_p);
                    if (mc & 1) fg_col = pc; else bg_col = pc;
                    drawing = 0; redraw = 1;
                }
            } else if (drawing && (mb & 3)) {
                if (tool == 0 && (cx_p != prev_cx || cy_p != prev_cy)) {
                    art_line(prev_cx, prev_cy, cx_p, cy_p, active_c, 1);
                    prev_cx = cx_p; prev_cy = cy_p; redraw = 1;
                } else if (tool == 1 && (cx_p != prev_cx || cy_p != prev_cy)) {
                    art_line(prev_cx, prev_cy, cx_p, cy_p, active_c, 5);
                    prev_cx = cx_p; prev_cy = cy_p; redraw = 1;
                } else if (tool == 8 && (cx_p != prev_cx || cy_p != prev_cy)) {
                    art_line(prev_cx, prev_cy, cx_p, cy_p, bg_col, 7);
                    prev_cx = cx_p; prev_cy = cy_p; redraw = 1;
                }
            } else if (drawing && !(mb & 3)) {
                if (tool == 2) art_line(start_cx, start_cy, cx_p, cy_p, fg_col, 1);
                else if (tool == 3) art_rect(start_cx, start_cy, cx_p, cy_p, fg_col, 0);
                else if (tool == 4) art_rect(start_cx, start_cy, cx_p, cy_p, fg_col, 1);
                else if (tool == 5) {
                    int dx = cx_p - start_cx, dy = cy_p - start_cy;
                    int r = 0; while (r * r < dx * dx + dy * dy) r++;
                    art_circle(start_cx, start_cy, r, fg_col);
                }
                drawing = 0;
                redraw = 1;
            }
        }

        uint8_t k = KEY_IN;
        if (!k) continue;

        if (k == 27) { fmode = saved_fmode; return; }
        else if (k == 9 || k == 32) { show_hud = !show_hud; redraw = 1; }
        else if (k == '[') { fg_col--; redraw = 1; }
        else if (k == ']') { fg_col++; redraw = 1; }
        else if (k == 'p' || k == 'P') { tool = 0; redraw = 1; }
        else if (k == 'b' || k == 'B') { tool = 1; redraw = 1; }
        else if (k == 'l' || k == 'L') { tool = 2; redraw = 1; }
        else if (k == 'r' || k == 'R') { tool = 3; redraw = 1; }
        else if (k == 'm' || k == 'M') { tool = 4; redraw = 1; }
        else if (k == 'c' || k == 'C') { tool = 5; redraw = 1; }
        else if (k == 'f' || k == 'F') { tool = 6; redraw = 1; }
        else if (k == 'i' || k == 'I') { tool = 7; redraw = 1; }
        else if (k == 'e' || k == 'E') { tool = 8; redraw = 1; }
        else if (k == 'u' || k == 'U') { memcpy(art_canvas, art_undo, ART_W * ART_H); redraw = 1; }
        else if (k == 'n' || k == 'N') { art_save_undo(); memset(art_canvas, bg_col, ART_W * ART_H); redraw = 1; }
        else if (k == 'z' || k == 'Z') {
            zoom_mode = !zoom_mode;
            if (zoom_mode) {
                zoom_ox = mx - 80; if (zoom_ox < 0) zoom_ox = 0; if (zoom_ox > ART_W - 160) zoom_ox = ART_W - 160;
                zoom_oy = my - 60; if (zoom_oy < 0) zoom_oy = 0; if (zoom_oy > ART_H - 120) zoom_oy = ART_H - 120;
            }
            redraw = 1;
        } else if (k == 's' || k == 'S') {
            if (art_prompt_name("Save 640x480 BMP to Disk A:", art_filename)) {
                art_save_bmp(art_filename);
                scpy(status_txt, "Saved!", 32);
            }
            redraw = 1;
        } else if (k == 'o' || k == 'O') {
            if (art_prompt_name("Open Image from Disk A:", art_filename)) {
                art_save_undo();
                scpy((char *)0x1A0000, art_filename, 64);
                DISK_DEV = 1; TAPE_NAME_PTR = 0x1A0000; tape_exec(5);
                memcpy(art_canvas, (const void *)0x120000, ART_W * ART_H);
                scpy(status_txt, "Loaded", 32);
            }
            redraw = 1;
        }
    }
}

#endif
