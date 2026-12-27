#include "fat16.h"
#include <stdint.h>
#include <stddef.h>

void *memset(void *d, int c, size_t n) { uint8_t *a = d; while (n--) *a++ = c; return d; }
void *memcpy(void *d, const void *s, size_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; return d; }


int32_t __mulsi3(int32_t a, int32_t b) {
    uint32_t ua = a, ub = b, r = 0;
    while (ub) { if (ub & 1) r += ua; ua <<= 1; ub >>= 1; }
    return (int32_t)r;
}
int32_t __divsi3(int32_t a, int32_t b) {
    if (b == 0) return 0;
    int neg = (a < 0) ^ (b < 0);
    uint32_t ua = a < 0 ? -a : a, ub = b < 0 ? -b : b, q = 0, r = 0;
    for (int i = 31; i >= 0; i--) {
        r = (r << 1) | ((ua >> i) & 1);
        if (r >= ub) { r -= ub; q |= (1U << i); }
    }
    return neg ? -(int32_t)q : (int32_t)q;
}
int32_t __modsi3(int32_t a, int32_t b) {
    return a - __divsi3(a, b) * b;
}


uint32_t __udivsi3(uint32_t a, uint32_t b) {
    if (b == 0) return 0;
    uint32_t q = 0, r = 0;
    for (int i = 31; i >= 0; i--) {
        r = (r << 1) | ((a >> i) & 1);
        if (r >= b) { r -= b; q |= (1U << i); }
    }
    return q;
}
uint32_t __umodsi3(uint32_t a, uint32_t b) {
    return a - __udivsi3(a, b) * b;
}

#include "mouse.h"
#include "viewer.h"
#include "basic.h"
#include "boronul.h"
#include "modern.h"
#include "bios.h"
#include "browser.h"
#include "mesh.h"
#include "chunk_demo.h"

/* External .BIN programs assume page 0.  Save the current ROM page/scroll
 * state, run the staged program, then put the ROM state back on return. */
static int run_staged_app(void) {
    uint32_t saved_base = VIDEO_BASE;
    uint8_t *saved_vram = vram;
    uint16_t saved_sx = SCROLL_X, saved_sy = SCROLL_Y;
    VIDEO_BASE = 0x120000UL;
    vram = (uint8_t *)0x120000;
    SCROLL_X = 0; SCROLL_Y = 0;
    ((void (*)(void))0x1C0000)();
    VIDEO_BASE = saved_base;
    vram = saved_vram;
    SCROLL_X = saved_sx; SCROLL_Y = saved_sy;
    return 1;
}

int run_disk_bin(const char *fname) {
    volatile char *ext_name = (volatile char *)0xF00E00;
    char *emu_name = (char *)0x1A0000;
    int idx = 0;
    while (fname[idx] && idx < 126) {
        ext_name[idx] = fname[idx];
        emu_name[idx] = fname[idx];
        idx++;
    }
    ext_name[idx] = 0;
    emu_name[idx] = 0;

    DISK_DEV = 1;
    TAPE_NAME_PTR = 0x1A0000;
    uint32_t saved_f2_len = TAPE_LEN;
    /* Stage the OSD load in the large scratch buffer.  Writing directly to
     * 0x1C0000 lets an oversized .BIN overwrite the stack before the length
     * check below can run. */
    TAPE_BUF_PTR = LOAD_BUF_BASE;
    TAPE_LEN = 0;
    TAPE_CMD = 2;
    for (volatile uint32_t tw = 0; tw < 2000000UL && (TAPE_CMD == 1 || TAPE_CMD == 2); tw++) {}
    if (TAPE_LEN != 0xFFFFFFFF && TAPE_LEN > 0 && TAPE_LEN <= 0x38000) {
        memcpy((void *)0x1C0000, (const void *)LOAD_BUF_BASE, (size_t)TAPE_LEN);
        TEXT_MODE = 0;
        return run_staged_app();
    }
    if (SD_CTRL & 2) {
        uint32_t full = 0;
        uint32_t len = fat16_load_file(fname, (uint8_t *)0x1C0000, 0x38000, &full);
        if (len != 0xFFFFFFFF && len > 0 && len <= 0x38000 && full == len) {
            TEXT_MODE = 0;
            return run_staged_app();
        }
    }
    if (saved_f2_len != 0xFFFFFFFF && saved_f2_len > 0 && saved_f2_len <= 0x38000) {
        uint8_t *src = (uint8_t *)0x1A0100;
        uint8_t *dst = (uint8_t *)0x1C0000;
        for (uint32_t i = 0; i < saved_f2_len; i++) dst[i] = src[i];
        TEXT_MODE = 0;
        return run_staged_app();
    }
    cls();
    print("File not found in /games/MySpectrum68/programm: ");
    print(fname);
    print("\nCheck myspec68d daemon or boot.vhd\nPress any key...");
    while (!KEY_IN && !JOY1_IN) {}
    return 0;
}

static void set_app_arg(const char *s) {
    char *dst = (char *)0x1A0080;
    int i = 0;
    if (s) { while (s[i] && i < 120) { dst[i] = s[i]; i++; } }
    dst[i] = 0;
}
void run_paint(const char *open_file) { set_app_arg(open_file); run_disk_bin("PAINT.BIN"); }
// builtin browser
void run_irc(void) { set_app_arg(0); run_disk_bin("IRC.BIN"); }
// builtin mesh

static const char *cmds[] = {
    "PRINT ", "DIM ", "SAVE ", "LOAD ", "DSAVE ", "DLOAD ", "DIR", "CAT", "ERA ", "TYPE ", "INKEY$", "RND(", "GOSUB ", "RETURN", "WHILE ", "ENDWHILE", "REPEAT", "UNTIL ", "ELSE ", "ENDIF", "PAUSE ", "STOP", "REM ", "PLOT ", "DRAW ", "LINE ", "CIRCLE ", "BOX ", "SPRITE ", "SPRATTR ", "SPRCLR", "FOR ", "NEXT ", "IF ", "THEN ", "LET ", "GOTO ",
    "BORDER ", "INK ", "PAPER ", "CLS", "LIST", "RUN", "NEW", "FONT 1", "FONT 2", "HELP", 0
};

int sel_line = 0;

static int last_in_rows = 1;
static int ready_pending = 0;
void draw_editor_screen_rows(int in_rows) {
if (in_rows < 1) in_rows = 1; if (in_rows > 6) in_rows = 6;
last_in_rows = in_rows;
cls();
if (ready_pending) { ready_pending = 0; print("ALT-DOS 68 BASIC Ready\n"); }
int ch = char_h(), cw = char_w();
int bar_y = 480 - in_rows * ch;
int sep_y = bar_y - ch;
int max_rows = sep_y / ch;
int start = 0;
if (sel_line >= prog_cnt && prog_cnt > 0) sel_line = prog_cnt - 1;
if (sel_line >= max_rows) start = sel_line - max_rows + 1;
uint8_t base_ink = ink, base_pap = paper;
for (int i = start; i < prog_cnt && (i - start) < max_rows; i++) {
int is_sel = (i == sel_line);
ink = is_sel ? 15 : base_ink;
paper = is_sel ? 1 : base_pap;
cx = 0; cy = (i - start) * ch;
print_int(prog[i].num);
print(is_sel ? ">" : " ");
print(prog[i].text);
int max_c = 640 / cw;
while (cx < max_c) { putc_xy(cx * cw, cy, ' ', ink, paper); cx++; }
}
ink = base_ink; paper = base_pap;
for (int x = 0; x < 640; x += cw) putc_xy(x, sep_y, (char)196, ink, paper);
}
void draw_editor_screen(void) { draw_editor_screen_rows(last_in_rows); }
void draw_input_bar(const char *line, int len, int pos, int cur_vis) {
int cw = char_w(), ch = char_h();
int max_c = 640 / cw;
int in_rows = ((len > pos ? len : pos) / max_c) + 1;
if (in_rows < 1) in_rows = 1; if (in_rows > 6) in_rows = 6;
if (in_rows != last_in_rows) draw_editor_screen_rows(in_rows);
int bar_y = 480 - in_rows * ch;
for (int r = 0; r < in_rows; r++)
for (int c = 0; c < max_c; c++) putc_xy(c * cw, bar_y + r * ch, ' ', ink, paper);
for (int i = 0; i < len && i < in_rows * max_c; i++)
putc_xy((i % max_c) * cw, bar_y + (i / max_c) * ch, line[i], ink, paper);
int cw_b = char_w(), ch_b = char_h(), mc_b = 640 / cw_b, by_b = 480 - last_in_rows * ch_b;
 char cur_ch = (pos < len) ? line[pos] : 'K';
 if (pos < last_in_rows * mc_b) putc_xy((pos % mc_b) * cw_b, by_b + (pos / mc_b) * ch_b, cur_vis ? cur_ch : (pos < len ? line[pos] : ' '), cur_vis ? 7 : ink, cur_vis ? 0 : paper);
 }
void int_to_str(uint16_t v, char *out, int *out_len) {
    char tmp[8]; int i = 0, p = 0;
    if (v == 0) { out[p++] = '0'; }
    else { while (v > 0) { tmp[i++] = '0' + (v % 10); v /= 10; } while (i > 0) out[p++] = tmp[--i]; }
    out[p++] = ' ';
    *out_len = p;
}

void boot_click(void) {
    if (!BIOS_CFG->key_click) return;
    *(volatile uint16_t *)0xF00700 = 45;
    *(volatile uint16_t *)0xF00702 = 2;
    for (volatile uint32_t d = 0; d < 4000; d++) {}
    *(volatile uint16_t *)0xF00700 = 0;
}

void menu_puts3(int x, int y, const char *s, uint8_t fg, uint8_t bg) {
    if ((TEXT_MODE & 3) == 3 && (x & 15) == 0 && (y & 15) == 0 && x >= 0 && y >= 0 && y < 480) {
        int col = x >> 4, row = y >> 4;
        uint16_t attr = ((uint16_t)(bg & 0x0F) << 12) | ((uint16_t)(fg & 0x0F) << 8);
        while (*s && col < 40) TEXT_RAM[row * 40 + col++] = attr | (uint8_t)*s++;
        return;
    }
    while (*s && x + 16 <= 640) {
        uint8_t ch = (uint8_t)*s++;
        const uint8_t *gl = font8[ch];
        for (int r = 0; r < 8; r++) {
            uint8_t bits = gl[r];
            int py = y + r * 2;
            uint8_t *row0 = &vram[py * 640 + x];
            uint8_t *row1 = row0 + 640;
            for (int c = 0; c < 8; c++) {
                uint8_t col = (bits & (1 << (7 - c))) ? fg : bg;
                int ox = c * 2;
                row0[ox] = col; row0[ox+1] = col; row1[ox] = col; row1[ox+1] = col;
            }
        }
        x += 16;
    }
}

static void build_post_str(char *out) {
    const char *hex = "0123456789ABCDEF";
    uint32_t hi = 0, lo = 0x811C9DC5UL;
    uint16_t saved_t = TEXT_RAM[1199];
    TEXT_RAM[1199] = 0xA55A;
    uint32_t t_ok = (TEXT_RAM[1199] == 0xA55A) ? 1 : 0;
    TEXT_RAM[1199] = saved_t;
    volatile uint8_t *sram = (volatile uint8_t *)0x170000;
    uint8_t sv_v = vram[307199], sv_s = sram[0];
    vram[307199] = 0x0A; sram[0] = 0x5C;
    uint32_t m_ok = ((vram[307199] == 0x0A) ? 4 : 0) | ((sram[0] == 0x5C) ? 8 : 0) | 3;
    vram[307199] = sv_v; sram[0] = sv_s;
    uint32_t d_ok = ((DMA_CTRL & 2) == 0) ? 1 : 0;
    uint32_t s_ok = (*(volatile uint8_t *)0xF00955) & 0x0F;
    hi = (t_ok << 24) | (m_ok << 20) | (d_ok << 16) | (s_ok << 12) | 0x0763;
    const uint8_t *romp = (const uint8_t *)0x000000;
    for (uint32_t i = 0; i < 65536; i += 4) { lo ^= romp[i]; lo *= 0x01000193UL; }
    uint8_t hw_flags = *(volatile uint8_t *)0xF00955;
    int is_fpga = ((hw_flags & 0xE0) == 0xA0);
    int is_sd   = ((hw_flags & 0x10) != 0);
    const char *pfx = is_fpga ? (is_sd ? "v0.15 FPGA/SD " : "v0.15 FPGA/MEM ")
                              : (is_sd ? "v0.15 EMU/SD "  : "v0.15 EMU/MEM ");
    int p = 0;
    while (pfx[p]) { out[p] = pfx[p]; p++; }
    for (int i = 7; i >= 0; i--) out[p++] = hex[(hi >> (i * 4)) & 15];
    for (int i = 7; i >= 0; i--) out[p++] = hex[(lo >> (i * 4)) & 15];
    out[p] = 0;
}

static void recolor_menu_bar(int x0, int y0, int x1, int y1, uint8_t from_c, uint8_t to_c) {
    for (int y = y0; y <= y1; y++) {
        uint8_t *row = &vram[y * 640];
        for (int x = x0; x <= x1; x++) if (row[x] == from_c) row[x] = to_c;
    }
}

void draw_menu_frame(int bx, int by, int bw, int bh) {
    TEXT_MODE = 0; // Pure 640x480 graphics for exact 24px-spaced ZX +2/+3 menu layout!
    VIDEO_BASE = 0x120000UL; vram = (uint8_t *)0x120000; SCROLL_X = 0; SCROLL_Y = 0;
    fmode = 1; ink = 0; paper = 7; BORDER_COLOR = 7;
    if ((DMA_CTRL & 2) == 0) {
        dma_fill(0x120000u, 307200u, 7);
    } else {
        uint32_t *v32 = (uint32_t *)vram;
        for (int i = 0; i < 76800; i++) v32[i] = 0x07070707UL;
    }
    draw_box(bx - 3, by - 3, bx + bw + 2, by + bh + 2, 0);
    draw_box(bx, by, bx + bw - 1, by + bh - 1, 15);
    draw_box(bx, by, bx + bw - 1, by + 23, 0);
    menu_puts3(bx + 6, by + 4, "ALT-DOS", 15, 0);
    const uint8_t rb[4] = { 10, 14, 12, 13 };
    for (int s = 0; s < 4; s++) {
        int sx = bx + 124 + s * 12;
        for (int dy = 0; dy < 24; dy++) {
            int x0 = sx + (23 - dy);
            for (int w = 0; w < 12; w++) vram[(by + dy) * 640 + x0 + w] = rb[s];
        }
    }
    menu_puts3(bx + bw - 84, by + bh - 20, "4096K", 0, 15);
    char post_buf[40]; build_post_str(post_buf);
    menu_puts3(32, 424, post_buf, 1, 7);
    menu_puts3(64, 448, "(C) 2026 Kondrashkin Research Ltd", 0, 7);
}

static void show_programs_submenu(void) {
    const char *pitems[10] = {
        "CatEye Web   ", "Meshtastic   ", "AI Assistant ", "IRC Chat     ",
        "ArtStudio-68 ", "Kolobok 68   ", "Super Mario  ", "Super Mario+ ",
        "Chunk Demo   ",
        "<- Back      "
    };
    int sel = 0, bx = 208, by = 72, bw = 224, bh = 302;
    draw_menu_frame(bx, by, bw, bh);
    menu_puts3(bx + 6, by + 4, "PROGRAM", 15, 0);
    int prev_sel = -1;
    while (1) {
        if (prev_sel == -1) {
            for (int i = 0; i < 10; i++) {
                uint8_t bg = (i == sel) ? 13 : 15;
                draw_box(bx, by + 28 + i * 24, bx + bw - 1, by + 28 + i * 24 + 23, bg);
                menu_puts3(bx + 8, by + 34 + i * 24, pitems[i], 0, bg);
            }
            prev_sel = sel;
        } else if (prev_sel != sel) {
            recolor_menu_bar(bx, by + 28 + prev_sel * 24, bx + bw - 1, by + 28 + prev_sel * 24 + 23, 13, 15);
            recolor_menu_bar(bx, by + 28 + sel * 24, bx + bw - 1, by + 28 + sel * 24 + 23, 15, 13);
            prev_sel = sel;
        }
        uint8_t k = 0;
        while (!k) {
            k = KEY_IN;
            if (!k) {
                uint16_t j = JOY1_IN | JOY2_IN;
                static uint16_t pj = 0;
                uint16_t edge = j & ~pj; pj = j;
                if (edge & 0x0001) k = 17;
                else if (edge & 0x0002) k = 18;
                else if (edge & 0x0090) k = 13;
                else if (edge & 0x0020) k = 27;
            }
        }
        if (k == 17) { sel = (sel + 9) % 10; boot_click(); }
        else if (k == 18) { sel = (sel + 1) % 10; boot_click(); }
        else if (k == 27 || (k == 13 && sel == 9)) { boot_click(); return; }
        else if (k == 13) {
            boot_click();
            if (sel == 0) { TEXT_MODE = 1; run_browser("http://example.com"); }
            else if (sel == 1) { TEXT_MODE = 1; run_meshtastic(); }
            else if (sel == 2) { TEXT_MODE = 0; run_disk_bin("AI.BIN"); }
            else if (sel == 3) { TEXT_MODE = 0; run_irc(); }
            else if (sel == 4) { TEXT_MODE = 0; run_paint(0); }
            else if (sel == 5) { TEXT_MODE = 0; run_disk_bin("KOLOBOK.BIN"); }
            else if (sel == 6) { TEXT_MODE = 0; run_disk_bin("MARIO.BIN"); }
            else if (sel == 7) { TEXT_MODE = 0; run_disk_bin("MARIOPLS.BIN"); }
            else if (sel == 8) { TEXT_MODE = 0; run_chunk_demo(); }
            draw_menu_frame(bx, by, bw, bh);
            menu_puts3(bx + 6, by + 4, "PROGRAM", 15, 0);
            prev_sel = -1;
        }
    }
}

void show_boot_menu(void) {
    const char *items[7] = {
        "OB-Navigator ", "Programs...  ", "Modern BASIC ",
        "Classic BASIC", "ALT-DOS      ", "Tape Loader  ", "BIOS Setup   "
    };
    int sel = 0, bx = 208, by = 80, bw = 224, bh = 230;
    draw_menu_frame(bx, by, bw, bh);
    int prev_sel = -1;
    while (1) {
        if (prev_sel == -1) {
            for (int i = 0; i < 7; i++) {
                uint8_t bg = (i == sel) ? 13 : 15;
                draw_box(bx, by + 28 + i * 24, bx + bw - 1, by + 28 + i * 24 + 23, bg);
                menu_puts3(bx + 8, by + 34 + i * 24, items[i], 0, bg);
            }
            prev_sel = sel;
        } else if (prev_sel != sel) {
            recolor_menu_bar(bx, by + 28 + prev_sel * 24, bx + bw - 1, by + 28 + prev_sel * 24 + 23, 13, 15);
            recolor_menu_bar(bx, by + 28 + sel * 24, bx + bw - 1, by + 28 + sel * 24 + 23, 15, 13);
            prev_sel = sel;
        }
        uint8_t k = 0;
        while (1) {
            k = KEY_IN;
            if (!k) {
                uint8_t mc = mouse_click();
                if (mc & 1) {
                    int mx = MOUSE_X, my = MOUSE_Y;
                    if (mx >= bx && mx < bx + bw && my >= by + 28 && my < by + 28 + 7 * 24) {
                        sel = (my - (by + 28)) / 24; k = 13; break;
                    }
                }
                uint16_t j = JOY1_IN | JOY2_IN;
                static uint16_t prev_j = 0;
                uint16_t edge = j & ~prev_j; prev_j = j;
                if (edge & 0x0001) { k = 17; break; }
                if (edge & 0x0002) { k = 18; break; }
                if (edge & 0x0090) { k = 13; break; }
            } else break;
        }
        if (k == 17) { sel = (sel + 6) % 7; boot_click(); }
        else if (k == 18) { sel = (sel + 1) % 7; boot_click(); }
        else if (k == 13) {
            boot_click();
            if (sel == 1) { show_programs_submenu(); draw_menu_frame(bx, by, bw, bh); prev_sel = -1; continue; }
            if (sel == 6) { run_bios_setup(); draw_menu_frame(bx, by, bw, bh); prev_sel = -1; continue; }
            if (sel == 0) { run_boronul(); if (prog_cnt == 0) { draw_menu_frame(bx, by, bw, bh); prev_sel = -1; continue; } fmode = BIOS_CFG->def_font; cls(); }
            fmode = BIOS_CFG->def_font; ink = BIOS_CFG->def_ink; paper = BIOS_CFG->def_paper; BORDER_COLOR = BIOS_CFG->def_border; cls();
            if (sel == 2) { run_modern_basic(); draw_menu_frame(bx, by, bw, bh); prev_sel = -1; continue; }
            else if (sel == 3) { ready_pending = 1; }
            else if (sel == 4) { exec_line_seq("DIR"); }
            else if (sel == 5) { exec_line_seq("CAT"); }
            cx = 0; break;
        }
    }
}

void draw_pad_visual(int px, int py, const char *title, uint16_t j) {
    draw_box(px, py, px + 244, py + 148, 0);
    menu_puts3(px + 10, py + 8, title, 14, 0);
    char hex[16] = "0x0000";
    const char *hd = "0123456789ABCDEF";
    hex[2] = hd[(j >> 12) & 15]; hex[3] = hd[(j >> 8) & 15];
    hex[4] = hd[(j >> 4) & 15];  hex[5] = hd[j & 15];
    menu_puts3(px + 136, py + 8, hex, j ? 10 : 7, 0);

    // L / R shoulders
    draw_box(px + 14,  py + 32, px + 70,  py + 48, (j & 0x400) ? 10 : 8);
    menu_puts3(px + 34, py + 32, "L", (j & 0x400) ? 0 : 15, (j & 0x400) ? 10 : 8);
    draw_box(px + 174, py + 32, px + 230, py + 48, (j & 0x800) ? 10 : 8);
    menu_puts3(px + 194, py + 32, "R", (j & 0x800) ? 0 : 15, (j & 0x800) ? 10 : 8);

    // D-Pad
    draw_box(px + 38, py + 58, px + 62, py + 80, (j & 0x008) ? 14 : 8);
    menu_puts3(px + 42, py + 61, "U", (j & 0x008) ? 0 : 15, (j & 0x008) ? 14 : 8);
    draw_box(px + 38, py + 104, px + 62, py + 126, (j & 0x004) ? 14 : 8);
    menu_puts3(px + 42, py + 107, "D", (j & 0x004) ? 0 : 15, (j & 0x004) ? 14 : 8);
    draw_box(px + 14, py + 81, px + 38, py + 103, (j & 0x002) ? 14 : 8);
    menu_puts3(px + 18, py + 84, "L", (j & 0x002) ? 0 : 15, (j & 0x002) ? 14 : 8);
    draw_box(px + 62, py + 81, px + 86, py + 103, (j & 0x001) ? 14 : 8);
    menu_puts3(px + 66, py + 84, "R", (j & 0x001) ? 0 : 15, (j & 0x001) ? 14 : 8);

    // Select / Start
    draw_box(px + 94, py + 72, px + 146, py + 90, (j & 0x200) ? 11 : 8);
    menu_puts3(px + 96, py + 73, "SEL", (j & 0x200) ? 0 : 15, (j & 0x200) ? 11 : 8);
    draw_box(px + 94, py + 96, px + 146, py + 114, (j & 0x100) ? 11 : 8);
    menu_puts3(px + 96, py + 97, "STA", (j & 0x100) ? 0 : 15, (j & 0x100) ? 11 : 8);

    // 6-Button SEGA / 8BitDo layout: X Y Z (top), A B C (bottom)
    draw_box(px + 154, py + 64, px + 178, py + 88, (j & 0x040) ? 9 : 8);
    menu_puts3(px + 158, py + 68, "X", (j & 0x040) ? 15 : 7, (j & 0x040) ? 9 : 8);
    draw_box(px + 182, py + 64, px + 206, py + 88, (j & 0x080) ? 12 : 8);
    menu_puts3(px + 186, py + 68, "Y", (j & 0x080) ? 15 : 7, (j & 0x080) ? 12 : 8);
    draw_box(px + 210, py + 64, px + 234, py + 88, (j & 0x2000) ? 13 : 8);
    menu_puts3(px + 214, py + 68, "Z", (j & 0x2000) ? 15 : 7, (j & 0x2000) ? 13 : 8);

    draw_box(px + 154, py + 98, px + 178, py + 122, (j & 0x010) ? 10 : 8);
    menu_puts3(px + 158, py + 102, "A", (j & 0x010) ? 0 : 15, (j & 0x010) ? 10 : 8);
    draw_box(px + 182, py + 98, px + 206, py + 122, (j & 0x020) ? 12 : 8);
    menu_puts3(px + 186, py + 102, "B", (j & 0x020) ? 15 : 7, (j & 0x020) ? 12 : 8);
    draw_box(px + 210, py + 98, px + 234, py + 122, (j & 0x1000) ? 14 : 8);
    menu_puts3(px + 214, py + 102, "C", (j & 0x1000) ? 0 : 15, (j & 0x1000) ? 14 : 8);
}

void run_gamepad_test(void) {
    int bx = 52, by = 100, bw = 536, bh = 250;
    draw_box(bx - 2, by - 2, bx + bw + 1, by + bh + 1, 15);
    draw_box(bx, by, bx + bw - 1, by + bh - 1, 1);
    menu_puts3(bx + 12, by + 12, "GAMEPAD & JOYSTICK HARDWARE TEST", 14, 1);
    menu_puts3(bx + 12, by + 216, "Press buttons on Pad/Kbd | ESC: Exit", 13, 1);
    uint16_t prev1 = 0xFFFF, prev2 = 0xFFFF;
    while (1) {
        uint16_t j1 = JOY1_IN, j2 = JOY2_IN;
        if (j1 != prev1) { draw_pad_visual(bx + 14, by + 46, "PORT 1", j1); prev1 = j1; }
        if (j2 != prev2) { draw_pad_visual(bx + 276, by + 46, "PORT 2", j2); prev2 = j2; }
        uint8_t k = KEY_IN;
        if (k == 27) break;
    }
    draw_box(bx - 2, by - 2, bx + bw + 1, by + bh + 1, paper);
}

void show_computer_setup(void) {
    int sel = 0;
    const char *jmodes[5] = { "Auto (Pad+Kbd)", "USB Gamepad   ", "Kbd: Arrows   ", "Kbd: QAOP+M   ", "Kbd: WASD+JKL " };
    const char *scales[3] = { "2x (1408x1088)", "1x (704x544)  ", "3x (2112x1632)" };
    int bx = 88, by = 92, bw = 464, bh = 296;
    draw_box(bx - 2, by - 2, bx + bw + 1, by + bh + 1, 15);
    draw_box(bx, by, bx + bw - 1, by + bh - 1, 1);
    menu_puts3(bx + 12, by + 10, "COMPUTER SETUP (MiSTer/SDL2)", 14, 1);
    while (1) {
        uint8_t cv = CFG_VIDEO;
        uint8_t j1m = CFG_JOY1 % 5;
        uint8_t j2m = CFG_JOY2 % 5;
        int sc_i = (cv >> 3) & 3; if (sc_i > 2) sc_i = 0;

        menu_puts3(bx + 8,   by + 40,  sel==0 ? ">JOY1 Source:" : " JOY1 Source:", sel==0?14:15, 1);
        menu_puts3(bx + 224, by + 40,  jmodes[j1m], 11, 1);

        menu_puts3(bx + 8,   by + 64,  sel==1 ? ">JOY2 Source:" : " JOY2 Source:", sel==1?14:15, 1);
        menu_puts3(bx + 224, by + 64,  jmodes[j2m], 11, 1);

        menu_puts3(bx + 8,   by + 92,  sel==2 ? ">Scanlines  :" : " Scanlines  :", sel==2?14:15, 1);
        menu_puts3(bx + 224, by + 92,  (cv & 1) ? "ON (50% Dark) " : "OFF (Sharp)   ", 11, 1);

        menu_puts3(bx + 8,   by + 116, sel==3 ? ">Border 32px:" : " Border 32px:", sel==3?14:15, 1);
        menu_puts3(bx + 224, by + 116, (cv & 2) ? "HIDDEN (640p) " : "VISIBLE (704p)", 11, 1);

        menu_puts3(bx + 8,   by + 140, sel==4 ? ">Screen Mode:" : " Screen Mode:", sel==4?14:15, 1);
        menu_puts3(bx + 224, by + 140, (cv & 4) ? "FULLSCREEN    " : "WINDOWED      ", 11, 1);

        menu_puts3(bx + 8,   by + 164, sel==5 ? ">Win Scale  :" : " Win Scale  :", sel==5?14:15, 1);
        menu_puts3(bx + 224, by + 164, scales[sc_i], 11, 1);

        menu_puts3(bx + 8,   by + 188, sel==6 ? ">Gamepad Test (Visual)    " : " Gamepad Test (Visual)    ", sel==6?10:15, 1);

        uint16_t j1 = JOY1_IN, j2 = JOY2_IN;
        char b1[32] = "J1: . . . . . . . . .. ..";
        if (j1 & 0x008) b1[4] = 'U';
        if (j1 & 0x004) b1[6] = 'D';
        if (j1 & 0x002) b1[8] = 'L';
        if (j1 & 0x001) b1[10] = 'R';
        if (j1 & 0x010) b1[12] = 'A';
        if (j1 & 0x020) b1[14] = 'B';
        if (j1 & 0x1000) b1[16] = 'C';
        if (j1 & 0x040) b1[18] = 'X';
        if (j1 & 0x080) { b1[20] = 'Y'; }
        if (j1 & 0x2000) { b1[21] = 'Z'; }
        if (j1 & 0x100) { b1[23] = 'S'; b1[24] = 'T'; }
        menu_puts3(bx + 8, by + 216, b1, j1 ? 10 : 7, 1);

        char b2[32] = "J2: . . . . . . . . .. ..";
        if (j2 & 0x008) b2[4] = 'U';
        if (j2 & 0x004) b2[6] = 'D';
        if (j2 & 0x002) b2[8] = 'L';
        if (j2 & 0x001) b2[10] = 'R';
        if (j2 & 0x010) b2[12] = 'A';
        if (j2 & 0x020) b2[14] = 'B';
        if (j2 & 0x1000) b2[16] = 'C';
        if (j2 & 0x040) b2[18] = 'X';
        if (j2 & 0x080) { b2[20] = 'Y'; }
        if (j2 & 0x2000) { b2[21] = 'Z'; }
        if (j2 & 0x100) { b2[23] = 'S'; b2[24] = 'T'; }
        menu_puts3(bx + 8, by + 238, b2, j2 ? 10 : 7, 1);

        menu_puts3(bx + 8, by + 268, "Up/Dn:Nav Enter:Set ESC:Exit", 13, 1);

        uint8_t k = KEY_IN;
        if (k == 27) { cls(); return; }
        if (k == 17) sel = (sel + 6) % 7;
        if (k == 18) sel = (sel + 1) % 7;
        if (k == 13 || k == ' ' || k == 20 || k == 19) {
            int dir = (k == 19) ? -1 : 1;
            if (sel == 0) CFG_JOY1 = (j1m + 5 + dir) % 5;
            else if (sel == 1) CFG_JOY2 = (j2m + 5 + dir) % 5;
            else if (sel == 2) CFG_VIDEO = cv ^ 1;
            else if (sel == 3) CFG_VIDEO = cv ^ 2;
            else if (sel == 4) CFG_VIDEO = cv ^ 4;
            else if (sel == 5) {
                int ns = (sc_i + 3 + dir) % 3;
                CFG_VIDEO = (cv & ~0x18) | (ns << 3);
            } else if (sel == 6) {
                run_gamepad_test();
                draw_box(bx - 2, by - 2, bx + bw + 1, by + bh + 1, 15);
                draw_box(bx, by, bx + bw - 1, by + bh - 1, 1);
                menu_puts3(bx + 12, by + 10, "COMPUTER SETUP (MiSTer/SDL2)", 14, 1);
            }
        }
    }
}

void nmi_handler(void) {
    TEXT_MODE = 0;
    /* 訬  AY-3-8910   */
    *(volatile uint16_t *)0xF00700 = 0;
    for (int i = 0; i < 16; i++) { *(volatile uint8_t *)(0xF00710 + i) = 0; *(volatile uint8_t *)(0xF00720 + i) = 0; }
    int bx = 170, by = 145, bw = 300, bh = 166;
    draw_box(bx - 2, by - 2, bx + bw + 1, by + bh + 1, 15);
    draw_box(bx, by, bx + bw - 1, by + bh - 1, 2);
    menu_puts3(bx + 12, by + 10, "NMI MAGIC MENU", 14, 2);
    menu_puts3(bx + 12, by + 40, "1: Main Menu", 15, 2);
    menu_puts3(bx + 12, by + 68, "2: OB-Navigator", 15, 2);
    menu_puts3(bx + 12, by + 96, "3: Computer Setup", 11, 2);
    menu_puts3(bx + 12, by + 128, "ESC: Resume", 13, 2);
    while (1) {
        uint8_t k = KEY_IN;
        if (k == '1' || k == 13) { show_boot_menu(); return; }
        if (k == '2' || k == 'o' || k == 'O') { run_boronul(); show_boot_menu(); return; }
        if (k == '3' || k == 's' || k == 'S') { show_computer_setup(); return; }
        if (k == 27) { cls(); return; }
    }
}

void main(void) {
    VIDEO_BASE = 0x120000;
    const uint32_t std16[16] = {
        0x000000, 0x0000AA, 0xAA0000, 0xAA00AA,
        0x00AA00, 0x00AAAA, 0xAA5500, 0xAAAAAA,
        0x555555, 0x5555FF, 0xFF5555, 0xFF55FF,
        0x55FF55, 0x55FFFF, 0xFFFF55, 0xFFFFFF
    };
    volatile uint32_t *pal = (volatile uint32_t *)0xF00100;
    for (int i = 0; i < 16; i++) pal[i] = std16[i];
    for (int i = 16; i < 256; i++) {
        uint8_t r = ((i >> 5) & 7) * 36;
        uint8_t g = ((i >> 2) & 7) * 36;
        uint8_t b = (i & 3) * 85;
        pal[i] = ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
    }
    init_sprites();
    mouse_init_cursor();
    bios_init();
    char line[256] = {0};
    int len = 0, pos = 0, cur_vis = 0;
    uint32_t blink = 0;
    if (BIOS_CFG->magic == 0x4D533332UL && BIOS_CFG->boot_mode == 1) { fmode = BIOS_CFG->def_font; ink = BIOS_CFG->def_ink; paper = BIOS_CFG->def_paper; BORDER_COLOR = BIOS_CFG->def_border; run_boronul(); }
    else if (BIOS_CFG->magic == 0x4D533332UL && BIOS_CFG->boot_mode == 2) { fmode = BIOS_CFG->def_font; ink = BIOS_CFG->def_ink; paper = BIOS_CFG->def_paper; BORDER_COLOR = BIOS_CFG->def_border; run_modern_basic(); }
    else if (BIOS_CFG->magic == 0x4D533332UL && BIOS_CFG->boot_mode == 3) { fmode = BIOS_CFG->def_font; ink = BIOS_CFG->def_ink; paper = BIOS_CFG->def_paper; BORDER_COLOR = BIOS_CFG->def_border; cls(); }
    else show_boot_menu();
    draw_editor_screen(); draw_input_bar(line, len, pos, 1);
 if (BIOS_CFG->autoexec) {
        exec_line_seq("DLOAD \"AUTOEXEC.BAS\"");
        if (prog_cnt > 0) exec_line_seq("RUN");
    }
    while (1) {
        blink++;
        if (blink >= 120000) {
            blink = 0; cur_vis = !cur_vis;
            
            draw_input_bar(line, len, pos, cur_vis);
            
        }
        uint8_t k = KEY_IN;
        if (k) {
            if (k == 27) {
                show_boot_menu();
                len = 0; pos = 0;
                if (ready_pending) { draw_editor_screen(); draw_input_bar(line, len, pos, 1); }
                continue;
            }
            if (k == 17 && prog_cnt > 0) { if (sel_line > 0) sel_line--; draw_editor_screen(); }
            else if (k == 18 && prog_cnt > 0) { if (sel_line < prog_cnt - 1) sel_line++; draw_editor_screen(); }
            else if (k == 19 && pos > 0) pos--;
            else if (k == 20 && pos < len) pos++;
            else if (k == 13) {
                if (len == 0 && prog_cnt > 0) {
                    int p0 = 0; int_to_str(prog[sel_line].num, line, &p0);
                    for (int i = 0; prog[sel_line].text[i] && p0 < 75; i++) line[p0++] = prog[sel_line].text[i];
                    len = p0; pos = len;
                } else if (len > 0) {
                    line[len] = 0;
                    const char *s = line; while (*s == ' ') s++;
                    int is_p = (*s >= '0' && *s <= '9') || (s[0]==70&&s[1]==79&&s[2]==78&&s[3]==84);
                    int is_r = (up(s[0])=='R' && up(s[1])=='U' && up(s[2])=='N' && (s[3]==0 || s[3]==' '));
                    if (is_r) { cls(); process_input(line); print("\nPress any key..."); while (!KEY_IN) {} }
                    else process_input(line);
                    len = 0; pos = 0;
                    if (is_p || is_r) draw_editor_screen();
                }
            } else if (k == 8 && pos > 0) {
                for (int i = pos - 1; i < len - 1; i++) line[i] = line[i + 1];
                len--; pos--;
            } else if (k == 9 && pos > 0) {
                int ws = pos; while (ws > 0 && line[ws - 1] != ' ') ws--;
                int wl = pos - ws;
                if (wl > 0) {
                    for (int i = 0; cmds[i]; i++) {
                        int m = 1;
                        for (int j = 0; j < wl; j++) {
                            if (!cmds[i][j] || (cmds[i][j] != line[ws + j] && cmds[i][j] != line[ws + j] - 32)) {
                                m = 0;
                                break;
                            }
                        }
                        if (m) {
                            for (int j = wl; cmds[i][j] && len < 238; j++) {
                                for (int t = len; t > pos; t--) line[t] = line[t - 1];
                                line[pos++] = cmds[i][j]; len++;
                            }
                            break;
                        }
                    }
                }
            } else if (k >= 32 && k != 127 && len < 238) {
                for (int i = len; i > pos; i--) line[i] = line[i - 1];
                line[pos++] = k; len++;
            }
            cur_vis = 1; blink = 0;
             draw_input_bar(line, len, pos, 1);
        }
    }
}
