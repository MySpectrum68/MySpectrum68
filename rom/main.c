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
#include "bios.h"
int run_disk_bin(const char *fname) {
    char *nbuf = (char *)0x1A0000;
    int i = 0;
    while (fname[i] && i < 60) { nbuf[i] = fname[i]; i++; }
    nbuf[i] = 0;
    DISK_DEV = 1;
    TAPE_NAME_PTR = 0x1A0000;
    TAPE_BUF_PTR = 0x1A0100;
    TAPE_CMD = 2;
    uint32_t len = TAPE_LEN;
    if (len == 0xFFFFFFFF || len == 0 || len > 0x100000) {
        cls(); print("Disk A: file not found: "); print(fname); print("\nPress any key...");
        while (!KEY_IN) {}
        return 0;
    }
    uint8_t *src = (uint8_t *)0x1A0100;
    uint8_t *dst = (uint8_t *)0x1C0000;
    for (uint32_t b = 0; b < len; b++) dst[b] = src[b];
    ((void (*)(void))0x1C0000)();
    return 1;
}

static void set_app_arg(const char *s) {
    char *dst = (char *)0x1A0080;
    int i = 0;
    if (s) { while (s[i] && i < 120) { dst[i] = s[i]; i++; } }
    dst[i] = 0;
}
void run_paint(const char *open_file) { set_app_arg(open_file); run_disk_bin("PAINT.BIN"); }
void run_browser(const char *start_url) { set_app_arg(start_url); run_disk_bin("BROWSER.BIN"); }
void run_irc(void) { set_app_arg(0); run_disk_bin("IRC.BIN"); }
void run_meshtastic(void) { set_app_arg(0); run_disk_bin("MESH.BIN"); }

static const char *cmds[] = {
    "PRINT ", "DIM ", "SAVE ", "LOAD ", "DSAVE ", "DLOAD ", "DIR", "CAT", "ERA ", "TYPE ", "INKEY$", "RND(", "GOSUB ", "RETURN", "WHILE ", "ENDWHILE", "REPEAT", "UNTIL ", "ELSE ", "ENDIF", "PAUSE ", "STOP", "REM ", "PLOT ", "DRAW ", "LINE ", "CIRCLE ", "BOX ", "SPRITE ", "SPRATTR ", "SPRCLR", "FOR ", "NEXT ", "IF ", "THEN ", "LET ", "GOTO ",
    "BORDER ", "INK ", "PAPER ", "CLS", "LIST", "RUN", "NEW", "FONT 1", "FONT 2", "HELP", 0
};

int sel_line = 0;

void draw_editor_screen(void) {
    cls();
    int max_rows = (420 / char_h());
    int start = 0;
    if (sel_line >= prog_cnt && prog_cnt > 0) sel_line = prog_cnt - 1;
    if (sel_line >= max_rows) start = sel_line - max_rows + 1;

    for (int i = start; i < prog_cnt && (i - start) < max_rows; i++) {
        int is_sel = (i == sel_line);
        uint8_t fg = is_sel ? 7 : ink;
        uint8_t bg = is_sel ? 1 : paper;
        if (is_sel) {
            for (int y = cy; y < cy + char_h(); y++)
                for (int x = 0; x < 640; x++) vram[y * 640 + x] = bg;
        }
        ink = fg; paper = bg;
        print_int(prog[i].num);
        print(is_sel ? ">" : " ");
        print(prog[i].text);
        ink = 0; paper = 7;
        cx = 0; cy += char_h();
    }
    for (int x = 0; x < 640; x++) vram[436 * 640 + x] = 0;
}

void draw_input_bar(const char *line, int len, int pos, int cur_vis) {
    uint32_t *v32 = (uint32_t *)&vram[440 * 640];
    uint32_t fill = (uint32_t)paper * 0x01010101UL;
    for (int i = 0; i < (640 * 40) / 4; i++) v32[i] = fill;

    
    for (int i = 0; i < len; i++) putc_xy(i * char_w(), fmode == 2 ? 452 : 448, line[i], ink, paper);
    char cur_ch = (pos < len) ? line[pos] : 'K';
    if (cur_vis) putc_xy(pos * char_w(), fmode == 2 ? 452 : 448, cur_ch, 7, 0);
    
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
    for (int i = 0; s[i]; i++) {
        uint8_t c = (uint8_t)s[i];
        if (c >= 128) c = 63;
        const uint8_t *g = font8[c];
        for (int r = 0; r < 8; r++) {
            uint8_t row = g[r];
            for (int col = 0; col < 8; col++) {
                uint8_t px = (row & (0x80 >> col)) ? fg : bg;
                int dy = y + r * 2;
                int dx = x + i * 16 + col * 2;
                if (dx >= 0 && dx + 1 < 640 && dy >= 0 && dy + 1 < 480) {
                    vram[dy * 640 + dx] = px;
                    vram[dy * 640 + dx + 1] = px;
                    vram[(dy + 1) * 640 + dx] = px;
                    vram[(dy + 1) * 640 + dx + 1] = px;
                }
            }
        }
    }
}

void draw_menu_frame(int bx, int by, int bw, int bh) {
    fmode = 1; ink = 0; paper = 7; BORDER_COLOR = 7; cls();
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
}

void show_boot_menu(void) {
    const char *items[12] = {
        "OB-Navigator ", "Modern BASIC ", "Classic BASIC", "ALT-DOS      ", "Tape Loader  ",
        "Meshtastic   ", "CatEye       ", "IRC Chat     ", "ArtStudio-68 ", "Kolobok 68   ",
        "Super Mario  ", "BIOS Setup   "
    };
    int sel = 0, bx = 208, by = 44, bw = 224, bh = 350;
    draw_menu_frame(bx, by, bw, bh);
    while (1) {
        for (int i = 0; i < 12; i++) {
            int active = (i == sel); uint8_t bg = active ? 13 : 15;
            draw_box(bx, by + 28 + i * 24, bx + bw - 1, by + 28 + i * 24 + 23, bg);
            menu_puts3(bx + 8, by + 32 + i * 24, items[i], 0, bg);
        }
        uint8_t k = 0;
        while (!(k = KEY_IN)) {
            uint8_t mc = mouse_click();
            if (mc & 1) {
                int mx = MOUSE_X, my = MOUSE_Y;
                if (mx >= bx && mx < bx + bw && my >= by + 28 && my < by + 28 + 12 * 24) {
                    sel = (my - (by + 28)) / 24; while (MOUSE_BTN) {} k = 13; break;
                }
            }
        }
        if (k == 17 && sel > 0) { sel--; boot_click(); }
        else if (k == 18 && sel < 11) { sel++; boot_click(); }
        else if (k == 13) {
            boot_click();
            if (sel == 5) { run_meshtastic(); draw_menu_frame(bx, by, bw, bh); continue; }
            if (sel == 6) { run_browser("http://example.com"); draw_menu_frame(bx, by, bw, bh); continue; }
            if (sel == 7) { run_irc(); draw_menu_frame(bx, by, bw, bh); continue; }
            if (sel == 8) { run_paint(0); draw_menu_frame(bx, by, bw, bh); continue; }
            if (sel == 9) { run_disk_bin("KOLOBOK.BIN"); draw_menu_frame(bx, by, bw, bh); continue; }
            if (sel == 10) { run_disk_bin("MARIO.BIN"); draw_menu_frame(bx, by, bw, bh); continue; }
            if (sel == 11) { run_bios_setup(); draw_menu_frame(bx, by, bw, bh); continue; }
            fmode = BIOS_CFG->def_font; ink = BIOS_CFG->def_ink; paper = BIOS_CFG->def_paper; BORDER_COLOR = BIOS_CFG->def_border; cls();
            if (sel == 0) { run_boronul(); if (prog_cnt == 0) { draw_menu_frame(bx, by, bw, bh); continue; } fmode = BIOS_CFG->def_font; cls(); }
            else if (sel == 1) { run_modern_basic(); draw_menu_frame(bx, by, bw, bh); continue; }
            else if (sel == 3) { exec_line_seq("DIR"); fmode = BIOS_CFG->def_font; cls(); }
            else if (sel == 4) { exec_line_seq("CAT"); fmode = BIOS_CFG->def_font; cls(); }
            menu_puts3(56, 448, "(C) 2026 Kondrashkin Research Ltd", 0, paper); cx = 0; cy = 0; break;
        }
    }
}

void nmi_handler(void) {
    /* Глушим звук AY-3-8910 и бипер */
    *(volatile uint16_t *)0xF00700 = 0;
    for (int i = 0; i < 16; i++) { *(volatile uint8_t *)(0xF00710 + i) = 0; *(volatile uint8_t *)(0xF00720 + i) = 0; }
    int bx = 180, by = 160, bw = 280, bh = 136;
    draw_box(bx - 2, by - 2, bx + bw + 1, by + bh + 1, 15);
    draw_box(bx, by, bx + bw - 1, by + bh - 1, 2);
    menu_puts3(bx + 12, by + 10, "NMI MAGIC MENU", 14, 2);
    menu_puts3(bx + 12, by + 40, "1: Main Menu", 15, 2);
    menu_puts3(bx + 12, by + 68, "2: OB-Navigator", 15, 2);
    menu_puts3(bx + 12, by + 96, "ESC: Resume", 13, 2);
    while (1) {
        uint8_t k = KEY_IN;
        if (k == '1' || k == 13) { show_boot_menu(); return; }
        if (k == '2' || k == 'o' || k == 'O') { run_boronul(); show_boot_menu(); return; }
        if (k == 27 || k == '3') { cls(); return; }
    }
}

void main(void) {
    VIDEO_BASE = 0x110000;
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
    char line[80];
    int len = 0, pos = 0, cur_vis = 0;
    uint32_t blink = 0;
    if (BIOS_CFG->boot_mode == 1) { fmode = BIOS_CFG->def_font; ink = BIOS_CFG->def_ink; paper = BIOS_CFG->def_paper; BORDER_COLOR = BIOS_CFG->def_border; run_boronul(); }
    else if (BIOS_CFG->boot_mode == 2) { fmode = BIOS_CFG->def_font; ink = BIOS_CFG->def_ink; paper = BIOS_CFG->def_paper; BORDER_COLOR = BIOS_CFG->def_border; run_modern_basic(); }
    else if (BIOS_CFG->boot_mode == 3) { fmode = BIOS_CFG->def_font; ink = BIOS_CFG->def_ink; paper = BIOS_CFG->def_paper; BORDER_COLOR = BIOS_CFG->def_border; cls(); }
    else show_boot_menu();
    if (BIOS_CFG->autoexec) {
        exec_line_seq("DLOAD \"AUTOEXEC.BAS\"");
        if (prog_cnt > 0) exec_line_seq("RUN");
    }
    while (1) {
        blink++;
        if (blink >= 120000) {
            blink = 0; cur_vis = !cur_vis;
            
            char cur_ch = (pos < len) ? line[pos] : 'K';
            putc_xy(pos * char_w(), fmode == 2 ? 452 : 448, cur_vis ? cur_ch : (pos < len ? line[pos] : ' '), cur_vis ? 7 : ink, cur_vis ? 0 : paper);
            
        }
        uint8_t k = KEY_IN;
        if (k) {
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
                    int is_p = (*s >= '0' && *s <= '9') || (s[0]==70&&s[1]==79&&s[2]==78&&s[3]==84) || (s[0]==70&&s[1]==79&&s[2]==78&&s[3]==84);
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
                        for (int j = 0; j < wl; j++) if (cmds[i][j] != line[ws + j] && cmds[i][j] != line[ws + j] - 32) m = 0;
                        if (m) {
                            for (int j = wl; cmds[i][j] && len < (fmode == 3 ? 38 : 75); j++) {
                                for (int t = len; t > pos; t--) line[t] = line[t - 1];
                                line[pos++] = cmds[i][j]; len++;
                            }
                            break;
                        }
                    }
                }
            } else if (k >= 32 && k != 127 && len < (fmode == 3 ? 38 : 75)) {
                for (int i = len; i > pos; i--) line[i] = line[i - 1];
                line[pos++] = k; len++;
            }
            cur_vis = 1; blink = 0;
            putc_xy(0, 448, 69, 2, 7); draw_input_bar(line, len, pos, 1);
        }
    }
}
