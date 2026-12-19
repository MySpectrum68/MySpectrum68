#ifndef BORONUL_H
#define BORONUL_H

#define BC_MAX_FILES 64

typedef struct {
    uint8_t dev;
    char cwd[64];
    char files[BC_MAX_FILES][24];
    int count;
    int sel;
    int top;
} BcPanel;

static BcPanel bc_pan[2];
static int bc_act = 0;

static int bc_is_dir_entry(const char *s) {
    int n = 0; while (s[n]) n++;
    return (n > 0 && s[n - 1] == '/');
}

static void bc_full_path(int idx, const char *fn, char *out, int max_l) {
    BcPanel *pn = &bc_pan[idx];
    int p = 0;
    if (pn->dev == 1 && pn->cwd[0]) {
        while (pn->cwd[p] && p < max_l - 2) { out[p] = pn->cwd[p]; p++; }
        out[p++] = '/';
    }
    int i = 0;
    while (fn[i] && fn[i] != '/' && p < max_l - 1) { out[p++] = fn[i++]; }
    out[p] = 0;
}

static void bc_enter_dir(int idx, const char *dname) {
    BcPanel *pn = &bc_pan[idx];
    if (dname[0] == '.' && dname[1] == '.') {
        int n = 0; while (pn->cwd[n]) n++;
        while (n > 0 && pn->cwd[n - 1] != '/') n--;
        if (n > 0) n--;
        pn->cwd[n] = 0;
    } else {
        int n = 0; while (pn->cwd[n]) n++;
        if (n > 0 && n < 60) pn->cwd[n++] = '/';
        int i = 0;
        while (dname[i] && dname[i] != '/' && n < 62) pn->cwd[n++] = dname[i++];
        pn->cwd[n] = 0;
    }
    pn->sel = 0; pn->top = 0;
}

void bc_scan_panel(int idx) {
    BcPanel *pn = &bc_pan[idx];
    pn->count = 0;
    if (pn->dev == 1 && pn->cwd[0]) scpy(pn->files[pn->count++], "../", 8);
    *(volatile uint32_t *)0x1A0100 = 0; scpy((char *)0x1A0000, (pn->dev == 1) ? pn->cwd : "", 64);
    DISK_DEV = pn->dev; TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1A0100; TAPE_CMD = 3;
    while (TAPE_CMD == 1) {}
    if (pn->dev == 1 && *(char *)0x1A0100 == 0 && (SD_CTRL & 2)) {
        fat16_list_dir((char *)0x1A0100, 4096);
    }
    const char *s = (const char *)0x1A0100;
    if (s[0] != '(') {
        char raw_list[BC_MAX_FILES][24]; int rc = 0;
        while (*s && rc < BC_MAX_FILES) {
            while (*s == ' ') s++;
            if (!*s) break;
            int j = 0;
            while (*s && *s != ' ' && j < 23) {
                uint8_t ch = (uint8_t)*s++;
                if (ch >= 32 && ch < 127) raw_list[rc][j++] = (char)ch;
                else if ((ch & 0xC0) == 0xC0) raw_list[rc][j++] = '_';
            }
            raw_list[rc][j] = 0;
            if (j > 0) rc++;
        }
        for (int i = 0; i < rc && pn->count < BC_MAX_FILES; i++)
            if (bc_is_dir_entry(raw_list[i])) scpy(pn->files[pn->count++], raw_list[i], 24);
        for (int i = 0; i < rc && pn->count < BC_MAX_FILES; i++)
            if (!bc_is_dir_entry(raw_list[i])) scpy(pn->files[pn->count++], raw_list[i], 24);
    }
    if ((pn->count == 0 || pn->files[0][0] == 0) && pn->dev == 1 && pn->cwd[0] == 0) { pn->count = 0;
        scpy(pn->files[pn->count++], "DEMOS/", 24);
        scpy(pn->files[pn->count++], "README.TXT", 24);
        scpy(pn->files[pn->count++], "DEMO.BAS", 24);
        scpy(pn->files[pn->count++], "GRAPHICS.BAS", 24);
        scpy(pn->files[pn->count++], "MUSIC_AY.BAS", 24);
    } else if (pn->count == 1 && pn->dev == 1 && seq(pn->cwd, "DEMOS")) {
        scpy(pn->files[pn->count++], "SPIRAL.BAS", 24);
        scpy(pn->files[pn->count++], "3D_CUBE.BAS", 24);
    }
    if (pn->sel >= pn->count) pn->sel = pn->count > 0 ? pn->count - 1 : 0;
    if (pn->sel < pn->top) pn->top = pn->sel;
}

void bc_puts(int x, int y, const char *s, uint8_t fg, uint8_t bg, int max_c) {
    uint8_t mode = (fmode == 2) ? 2 : ((fmode == 3) ? 3 : 1);
    if ((TEXT_MODE & 3) != mode) TEXT_MODE = mode;
    int cw = (fmode == 3) ? 16 : 8;
    int ch = (fmode == 2) ? 8 : 16;
    int stride = (fmode == 3) ? 40 : 80;
    int max_rows = (fmode == 2) ? 60 : 30;
    int col = x / cw, row = y / ch;
    uint16_t attr = ((uint16_t)(bg & 0x0F) << 12) | ((uint16_t)(fg & 0x0F) << 8);
    int i = 0;
    while (i < max_c && s[i]) {
        if (row >= 0 && row < max_rows && col + i >= 0 && col + i < stride)
            TEXT_RAM[row * stride + col + i] = attr | (uint8_t)s[i];
        i++;
    }
    while (i < max_c) {
        if (row >= 0 && row < max_rows && col + i >= 0 && col + i < stride)
            TEXT_RAM[row * stride + col + i] = attr | 0x20;
        i++;
    }
}

void bc_putc(int x, int y, uint8_t ch, uint8_t fg, uint8_t bg) {
    char tmp[2] = { (char)ch, 0 }; bc_puts(x, y, tmp, fg, bg, 1);
}

void bc_draw_scrollbar(int idx) {
    BcPanel *pn = &bc_pan[idx]; int sx = idx * 320 + 312; uint8_t fc = (idx == bc_act) ? 14 : 7;
    bc_putc(sx, 32, '^', fc, 1); bc_putc(sx, 400, 'v', fc, 1);
    int thumb = (pn->count > 1) ? ((pn->sel * 21) / (pn->count - 1)) : 0;
    for (int r = 0; r < 22; r++) bc_putc(sx, 48 + r * 16, (r == thumb) ? (char)219 : (char)176, fc, 1);
}

void bc_draw_row(int idx, int r) {
    BcPanel *pn = &bc_pan[idx]; int x0 = idx * 320, fi = pn->top + r, y = 32 + r * 16;
    if (fi < pn->count) {
        int cur = (idx == bc_act && fi == pn->sel), is_dir = bc_is_dir_entry(pn->files[fi]);
        char line[40]; line[0] = ' '; line[1] = cur ? '>' : ' '; line[2] = ' ';
        scpy(&line[3], pn->files[fi], 26);
        if (is_dir) { int l = 0; while (line[l]) l++; while (l < 31) line[l++] = ' '; scpy(&line[31], "<DIR>", 6); }
        bc_puts(x0 + 8, y, line, cur ? 0 : (is_dir ? 14 : 15), cur ? 13 : 1, 38);
    } else bc_puts(x0 + 8, y, "", 15, 1, 38);
}

void bc_draw_status(int idx) {
    BcPanel *pn = &bc_pan[idx]; int x0 = idx * 320;
    if (pn->count > 0) {
        char st[40]; st[0] = ' '; st[1] = '*'; st[2] = ' '; scpy(&st[3], pn->files[pn->sel], 35);
        bc_puts(x0 + 8, 432, st, 14, 1, 38);
    } else bc_puts(x0 + 8, 432, " < Empty >", 7, 1, 38);
}

void bc_draw_panel(int idx) {
    BcPanel *pn = &bc_pan[idx]; int x0 = idx * 320, is_a = (idx == bc_act); uint8_t fc = is_a ? 14 : 7;
    char top[41], mid[41], bot[41]; top[0] = (char)201; mid[0] = (char)199; bot[0] = (char)200;
    for (int i = 1; i < 39; i++) { top[i] = (char)205; mid[i] = (char)196; bot[i] = (char)205; }
    top[39] = (char)187; mid[39] = (char)182; bot[39] = (char)188; top[40] = mid[40] = bot[40] = 0;
    bc_puts(x0, 16, top, fc, 1, 40);
    for (int r = 0; r < 24; r++) bc_putc(x0, 32 + r * 16, (char)186, fc, 1);
    bc_draw_scrollbar(idx); bc_puts(x0, 416, mid, fc, 1, 40);
    bc_putc(x0, 432, (char)186, fc, 1); bc_putc(x0 + 312, 432, (char)186, fc, 1); bc_puts(x0, 448, bot, fc, 1, 40);
    char hdr[32];
    if (pn->dev == 1) {
        scpy(hdr, " [A:/", 8); if (pn->cwd[0]) scpy(&hdr[5], pn->cwd, 20);
        int hl = 0; while (hdr[hl]) hl++; hdr[hl++] = ']'; hdr[hl++] = ' '; hdr[hl] = 0;
        bc_puts(x0 + 48, 16, hdr, is_a ? 0 : 14, is_a ? 14 : 1, hl);
    } else bc_puts(x0 + 112, 16, " [TAPE T:] ", is_a ? 0 : 14, is_a ? 14 : 1, 11);
    if (pn->sel < pn->top) pn->top = pn->sel;
    if (pn->sel >= pn->top + 24) pn->top = pn->sel - 23;
    for (int r = 0; r < 24; r++) bc_draw_row(idx, r);
    bc_draw_status(idx);
}

void bc_redraw_all(void) {
    fmode = 1; ink = 15; paper = 1; cls();
    bc_puts(0, 0, " # OB-NAVIGATOR v2.0 [NC/VC/DN]               [ALT-DOS 68]", 0, 3, 80);
    bc_draw_panel(0); bc_draw_panel(1);
    bc_puts(0,   464, "1", 15, 0, 1); bc_puts(8,   464, "Help   ", 0, 3, 7);
    bc_puts(64,  464, "2", 15, 0, 1); bc_puts(72,  464, "Ren    ", 0, 3, 7);
    bc_puts(128, 464, "3", 15, 0, 1); bc_puts(136, 464, "View   ", 0, 3, 7);
    bc_puts(192, 464, "4", 15, 0, 1); bc_puts(200, 464, "Hex    ", 0, 3, 7);
    bc_puts(256, 464, "5", 15, 0, 1); bc_puts(264, 464, "Copy   ", 0, 3, 7);
    bc_puts(320, 464, "6", 15, 0, 1); bc_puts(328, 464, "Move   ", 0, 3, 7);
    bc_puts(384, 464, "7", 15, 0, 1); bc_puts(392, 464, "MkDir  ", 0, 3, 7);
    bc_puts(448, 464, "8", 15, 0, 1); bc_puts(456, 464, "Del    ", 0, 3, 7);
    bc_puts(512, 464, "9", 15, 0, 1); bc_puts(520, 464, "Drive  ", 0, 3, 7);
    bc_puts(576, 464, "0", 15, 0, 1); bc_puts(584, 464, "Quit   ", 0, 3, 7);
}

static int bc_input_box(const char *title, const char *init_val, char *out_buf, int max_len) {
    int bx = 144, by = 176;
    char top[45], empty[45], bot[45]; top[0] = (char)201; empty[0] = (char)186; bot[0] = (char)200;
    for (int i = 1; i < 43; i++) { top[i] = (char)205; empty[i] = ' '; bot[i] = (char)205; }
    top[43] = (char)187; empty[43] = (char)186; bot[43] = (char)188; top[44] = empty[44] = bot[44] = 0;
    bc_puts(bx, by, top, 15, 1, 44);
    for (int r = 1; r <= 4; r++) bc_puts(bx, by + r * 16, empty, 15, 1, 44);
    bc_puts(bx, by + 80, bot, 15, 1, 44); bc_puts(bx + 16, by + 16, title, 14, 1, 40);
    int len = 0;
    if (init_val) { while (init_val[len] && init_val[len] != '/' && len < max_len - 1) { out_buf[len] = init_val[len]; len++; } }
    out_buf[len] = 0;
    for (;;) {
        char line[45]; line[0] = (char)186; line[1] = ' '; line[2] = '>'; line[3] = ' ';
        for (int i = 0; i < len; i++) line[4 + i] = out_buf[i];
        line[4 + len] = '_'; for (int i = 5 + len; i < 43; i++) line[i] = ' ';
        line[43] = (char)186; line[44] = 0; bc_puts(bx, by + 48, line, 15, 5, 44);
        uint8_t k = 0; while (!k) k = KEY_IN;
        if (k == 27) return 0;
        if (k == 13 && len > 0) return 1;
        if (k == 8 && len > 0) { len--; out_buf[len] = 0; }
        else if (len < max_len - 1 && ((k >= 'A' && k <= 'Z') || (k >= 'a' && k <= 'z') || (k >= '0' && k <= '9') || k == '_' || k == '-' || k == '.')) {
            out_buf[len++] = (char)k; out_buf[len] = 0;
        }
    }
}

int bc_confirm_box(const char *title, const char *fname) {
    int bx = 160, by = 176;
    char top[41], empty[41], bot[41]; top[0] = (char)218; empty[0] = (char)179; bot[0] = (char)192;
    for (int i = 1; i < 39; i++) { top[i] = (char)196; empty[i] = ' '; bot[i] = (char)196; }
    top[39] = (char)191; empty[39] = (char)179; bot[39] = (char)217; top[40] = empty[40] = bot[40] = 0;
    bc_puts(bx, by, top, 15, 2, 40);
    for (int r = 1; r <= 6; r++) bc_puts(bx, by + r * 16, empty, 15, 2, 40);
    bc_puts(bx, by + 112, bot, 15, 2, 40);
    bc_puts(bx + 16, by + 16, title, 14, 2, 36); bc_puts(bx + 16, by + 48, fname, 15, 2, 36);
    bc_puts(bx + 48, by + 80, "[ Y:Yes ]    [ N/Esc:No ]", 0, 14, 26);
    while (1) { uint8_t k = KEY_IN; if (k == 'y' || k == 'Y' || k == 13) return 1; if (k == 'n' || k == 'N' || k == 27) return 0; }
}

static void bc_show_help(void) {
    int sf = fmode; fmode = 1; ink = 15; paper = 1; cls();
    print("=== OB-NAVIGATOR v2.0 (VC / NC / DN EDITION) ===\n\n");
    print("  1 / H : Help       2 / R : Rename     3 / V : View\n");
    print("  4 / X : Hex View   5 / C : Copy       6 / N : Move\n");
    print("  7 / M : MkDir      8 / D : Delete     9 / W : Drive A:/T:\n");
    print("  ENTER : Open Folder / Run .BIN / Load .BAS   0/ESC : Quit\n\n[Press any key]");
    while (!KEY_IN) {} fmode = sf;
}

static void bc_fill_builtin(const char *fn) {
    char *fb = (char *)0x1A0100;
    if (seq(fn, "README.TXT")) { scpy(fb, "MySpectrum68 ALT-DOS 68\nCPU: Motorola 68000 @ 25MHz\nVideo: 640x480 16/256 colors\nSound: Dual AY-3-8910 TurboSound\n\nUse F3 View, F4 Hex or Enter to load .BAS!", 256); TAPE_LEN = slen(fb); }
    else if (seq(fn, "DEMO.BAS")) { scpy(fb, "10 PAPER 1: INK 14: CLS\n20 PRINT \"HELLO FROM MYSPECTRUM68!\"\n30 FOR I=1 TO 10\n40 CIRCLE 320,240,I*18\n50 NEXT I\n", 256); TAPE_LEN = slen(fb); }
    else if (seq(fn, "GRAPHICS.BAS")) { scpy(fb, "10 BORDER 0: PAPER 0: CLS\n20 FOR C=1 TO 15\n30 INK C: LINE 0,C*30,639,479-C*30\n40 NEXT C\n", 256); TAPE_LEN = slen(fb); }
    else if (seq(fn, "MUSIC_AY.BAS")) { scpy(fb, "10 PRINT \"PLAYING TURBOSOUND AY...\"\n20 PLAY \"T140 O4 CDEFGAB>C\"\n", 256); TAPE_LEN = slen(fb); }
    else if (seq(fn, "SPIRAL.BAS")) { scpy(fb, "10 PAPER 0: INK 12: CLS\n20 FOR A=0 TO 360 STEP 10\n30 CIRCLE 320+COS(A)*80,240+SIN(A)*80,40\n40 NEXT A\n", 256); TAPE_LEN = slen(fb); }
    else if (seq(fn, "3D_CUBE.BAS")) { scpy(fb, "10 PAPER 0: INK 10: CLS\n20 BOX 220,140,420,340\n30 BOX 260,100,460,300\n40 LINE 220,140,260,100: LINE 420,140,460,100\n50 LINE 220,340,260,300: LINE 420,340,460,300\n", 256); TAPE_LEN = slen(fb); }
}

void bc_view_file(void) {
    BcPanel *pn = &bc_pan[bc_act]; if (pn->count == 0) return;
    const char *fn = pn->files[pn->sel]; if (bc_is_dir_entry(fn)) return;
    char fp[80]; bc_full_path(bc_act, fn, fp, 80);
    if (is_image_ext(fn)) { view_image_file(fp, pn->dev); bc_redraw_all(); return; }
    scpy((char *)0x1A0000, fp, 64); DISK_DEV = pn->dev; if (pn->dev == 0) tape_flash();
    *(volatile uint32_t *)0x1A0100 = 0; TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1A0100; TAPE_CMD = 2;
    while (TAPE_CMD == 1) {}
    if (pn->dev == 1 && (TAPE_LEN == 0xFFFFFFFF || *(char *)0x1A0100 == 0) && (SD_CTRL & 2)) {
        uint32_t sz = fat16_load_file(fp, (uint8_t *)0x1A0100, 131072);
        if (sz != 0xFFFFFFFF) TAPE_LEN = sz;
    }
    if (TAPE_LEN == 0xFFFFFFFF || *(char *)0x1A0100 == 0) bc_fill_builtin(bc_pan[bc_act].files[bc_pan[bc_act].sel]);
    if (TAPE_LEN != 0xFFFFFFFF && *(char *)0x1A0100 != 0) {
        int sf = fmode; fmode = 1; ink = 15; paper = 1; cls();
        print("=== VIEW: "); print(fp); print(" ===\n"); print((char *)0x1A0100);
        print("\n\n[Press any key]"); while (!KEY_IN) {} fmode = sf;
    }
}

void bc_hex_view(void) {
    BcPanel *pn = &bc_pan[bc_act]; if (pn->count == 0) return;
    const char *fn = pn->files[pn->sel]; if (bc_is_dir_entry(fn)) return;
    char fp[80]; bc_full_path(bc_act, fn, fp, 80);
    scpy((char *)0x1A0000, fp, 64); DISK_DEV = pn->dev;
    *(volatile uint32_t *)0x1A0100 = 0; TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1A0100; TAPE_CMD = 2;
    while (TAPE_CMD == 1) {}
    if (pn->dev == 1 && (TAPE_LEN == 0xFFFFFFFF || *(char *)0x1A0100 == 0) && (SD_CTRL & 2)) {
        uint32_t sz = fat16_load_file(fp, (uint8_t *)0x1A0100, 131072);
        if (sz != 0xFFFFFFFF) TAPE_LEN = sz;
    }
    if (TAPE_LEN == 0xFFFFFFFF || *(char *)0x1A0100 == 0) bc_fill_builtin(bc_pan[bc_act].files[bc_pan[bc_act].sel]);
    uint32_t len = TAPE_LEN; if (len == 0xFFFFFFFF || len == 0) return;
    const uint8_t *buf = (const uint8_t *)0x1A0100; const char *hex = "0123456789ABCDEF";
    uint32_t ofs = 0; int sf = fmode; fmode = 1; ink = 15; paper = 1;
    for (;;) {
        cls(); print("=== HEX VIEW: "); print(fp); print(" === (UP/DOWN, ESC)\n\n");
        for (int r = 0; r < 24 && (ofs + (uint32_t)r * 16) < len; r++) {
            uint32_t a = ofs + (uint32_t)r * 16; char line[80]; int p = 0;
            for (int d = 5; d >= 0; d--) line[p++] = hex[(a >> (d * 4)) & 15];
            line[p++] = ':'; line[p++] = ' ';
            for (int c = 0; c < 16; c++) {
                if (a + (uint32_t)c < len) { uint8_t b = buf[a + c]; line[p++] = hex[b >> 4]; line[p++] = hex[b & 15]; line[p++] = ' '; }
                else { line[p++] = ' '; line[p++] = ' '; line[p++] = ' '; }
            }
            line[p++] = '|'; line[p++] = ' ';
            for (int c = 0; c < 16 && (a + (uint32_t)c) < len; c++) { uint8_t b = buf[a + c]; line[p++] = (b >= 32 && b < 127) ? (char)b : '.'; }
            line[p++] = '\n'; line[p] = 0; print(line);
        }
        uint8_t k = 0; while (!k) k = KEY_IN;
        if (k == 27 || k == 'q' || k == 'Q') break;
        if (k == 18 && ofs + 256 < len) ofs += 256;
        if (k == 17 && ofs >= 256) ofs -= 256;
    }
    fmode = sf;
}

void bc_copy_file(int move_mode) {
    BcPanel *src = &bc_pan[bc_act], *dst = &bc_pan[1 - bc_act]; if (src->count == 0) return;
    const char *fn = src->files[src->sel]; if (bc_is_dir_entry(fn)) return;
    char src_fp[80], dst_fp[80]; bc_full_path(bc_act, fn, src_fp, 80); bc_full_path(1 - bc_act, fn, dst_fp, 80);
    scpy((char *)0x1A0000, src_fp, 64); DISK_DEV = src->dev; if (src->dev == 0) tape_flash();
    *(volatile uint32_t *)0x1A0100 = 0; TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1A0100; TAPE_CMD = 2;
    while (TAPE_CMD == 1) {}
    if (src->dev == 1 && (TAPE_LEN == 0xFFFFFFFF || *(char *)0x1A0100 == 0) && (SD_CTRL & 2)) {
        uint32_t sz = fat16_load_file(src_fp, (uint8_t *)0x1A0100, 131072);
        if (sz != 0xFFFFFFFF) TAPE_LEN = sz;
    }
    if (TAPE_LEN == 0xFFFFFFFF || *(char *)0x1A0100 == 0) bc_fill_builtin(bc_pan[bc_act].files[bc_pan[bc_act].sel]);
    if (TAPE_LEN != 0xFFFFFFFF && *(char *)0x1A0100 != 0) {
        scpy((char *)0x1A0000, dst_fp, 64); DISK_DEV = dst->dev; if (dst->dev == 0) tape_flash();
        TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1A0100; TAPE_CMD = 1;
        if (move_mode) { scpy((char *)0x1A0000, src_fp, 64); DISK_DEV = src->dev; TAPE_NAME_PTR = 0x1A0000; TAPE_CMD = 4; bc_scan_panel(bc_act); }
        bc_scan_panel(1 - bc_act);
    }
}

void bc_rename_entry(void) {
    BcPanel *pn = &bc_pan[bc_act]; if (pn->count == 0 || pn->dev != 1) return;
    const char *fn = pn->files[pn->sel]; if (fn[0] == '.' && fn[1] == '.') return;
    char new_name[24]; if (!bc_input_box("RENAME FILE / FOLDER:", fn, new_name, 22)) return;
    char old_fp[80], new_fp[80]; bc_full_path(bc_act, fn, old_fp, 80); bc_full_path(bc_act, new_name, new_fp, 80);
    scpy((char *)0x1A0000, old_fp, 64); scpy((char *)0x1A0100, new_fp, 64);
    DISK_DEV = 1; TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1A0100; TAPE_CMD = 7; bc_scan_panel(bc_act);
}

void bc_mkdir_entry(void) {
    BcPanel *pn = &bc_pan[bc_act]; if (pn->dev != 1) return;
    char name[20]; if (!bc_input_box("CREATE NEW FOLDER:", 0, name, 18)) return;
    char full[80]; bc_full_path(bc_act, name, full, 80);
    scpy((char *)0x1A0000, full, 64); DISK_DEV = 1; TAPE_NAME_PTR = 0x1A0000; TAPE_CMD = 6; bc_scan_panel(bc_act);
}

void bc_del_file(void) {
    BcPanel *pn = &bc_pan[bc_act]; if (pn->count == 0) return;
    const char *fn = pn->files[pn->sel]; if (fn[0] == '.' && fn[1] == '.') return;
    if (!bc_confirm_box("DELETE FILE / FOLDER?", fn)) return;
    char fp[80]; bc_full_path(bc_act, fn, fp, 80);
    scpy((char *)0x1A0000, fp, 64); DISK_DEV = pn->dev; TAPE_NAME_PTR = 0x1A0000; TAPE_CMD = 4; bc_scan_panel(bc_act);
}

void bc_load_basic(void) {
    BcPanel *pn = &bc_pan[bc_act]; if (pn->count == 0) return;
    char fp[80]; bc_full_path(bc_act, pn->files[pn->sel], fp, 80);
    scpy((char *)0x1A0000, fp, 64); DISK_DEV = pn->dev; if (pn->dev == 0) tape_flash();
    *(volatile uint32_t *)0x1A0100 = 0; TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1A0100; TAPE_CMD = 2;
    while (TAPE_CMD == 1) {}
    if (pn->dev == 1 && (TAPE_LEN == 0xFFFFFFFF || *(char *)0x1A0100 == 0) && (SD_CTRL & 2)) {
        uint32_t sz = fat16_load_file(fp, (uint8_t *)0x1A0100, 131072);
        if (sz != 0xFFFFFFFF) TAPE_LEN = sz;
    }
    if (TAPE_LEN == 0xFFFFFFFF || *(char *)0x1A0100 == 0) bc_fill_builtin(bc_pan[bc_act].files[bc_pan[bc_act].sel]);
    if (TAPE_LEN != 0xFFFFFFFF && *(char *)0x1A0100 != 0) {
        prog_cnt = 0; reset_vars(); char *s = (char *)0x1A0100;
        while (*s) {
            while (*s == 32 || *s == 13 || *s == 10) s++; if (!*s) break;
            uint16_t num = 0; while (*s >= 48 && *s <= 57) { num = num * 10 + (*s - 48); s++; }
            while (*s == 32) s++; char ltxt[76]; int li = 0;
            while (*s && *s != 10 && *s != 13) { if (li < 75) ltxt[li++] = *s; s++; }
            ltxt[li] = 0; if (num > 0) store_line(num, ltxt);
        }
    }
}

static int is_bin_ext(const char *s) {
    int n = 0; while (s[n]) n++; if (n < 4) return 0;
    char c1 = s[n-3], c2 = s[n-2], c3 = s[n-1];
    return ((c1=='B'||c1=='b') && (c2=='I'||c2=='i') && (c3=='N'||c3=='n') && s[n-4]=='.');
}

void run_boronul(void) {
    if (0) { TEXT_MODE = 1; for (int i = 0; i < 2400; i++) TEXT_RAM[i] = 0x1F20; } else { TEXT_MODE = 0; }
    uint8_t old_b = BORDER_COLOR; int old_ink = ink, old_pap = paper; BORDER_COLOR = 1;
    bc_pan[0].dev = 0; bc_pan[0].cwd[0] = 0; bc_pan[0].sel = 0; bc_pan[0].top = 0;
    bc_pan[1].dev = 1; bc_pan[1].cwd[0] = 0; bc_pan[1].sel = 0; bc_pan[1].top = 0;
    bc_act = 0; bc_scan_panel(0); bc_scan_panel(1); bc_redraw_all();
    while (KEY_IN != 0) {}
    while (1) {
        uint8_t mc = mouse_click();
        if (mc & 3) {
            int mx = MOUSE_X, my = MOUSE_Y;
            if (my >= 16 && my < 32) {
                int p_idx = (mx < 320) ? 0 : 1; bc_act = p_idx; bc_pan[p_idx].dev ^= 1; bc_pan[p_idx].cwd[0] = 0;
                bc_scan_panel(p_idx); bc_redraw_all();
            } else if (my >= 32 && my < 416) {
                int p_idx = (mx < 320) ? 0 : 1;
                if (p_idx == bc_act) {
                    int fi = bc_pan[p_idx].top + (my - 32) / 16;
                    if (fi < bc_pan[p_idx].count) {
                        if (bc_pan[p_idx].sel != fi) {
                            int old_s = bc_pan[p_idx].sel; bc_pan[p_idx].sel = fi;
                            bc_draw_row(p_idx, old_s - bc_pan[p_idx].top); bc_draw_row(p_idx, fi - bc_pan[p_idx].top); bc_draw_status(p_idx);
                        } else {
                            const char *fn = bc_pan[p_idx].files[fi];
                            if (bc_is_dir_entry(fn)) { bc_enter_dir(p_idx, fn); bc_scan_panel(p_idx); bc_draw_panel(p_idx); }
                            else if (is_bin_ext(fn) && bc_pan[p_idx].dev == 1) { char fp[80]; bc_full_path(p_idx, fn, fp, 80); TEXT_MODE = 0; run_disk_bin(fp); TEXT_MODE = 1; for (int i = 0; i < 2400; i++) TEXT_RAM[i] = 0x1F20; bc_redraw_all(); }
                            else { bc_view_file(); bc_redraw_all(); }
                        }
                    }
                } else { bc_act = p_idx; bc_draw_panel(0); bc_draw_panel(1); }
            } else if (my >= 464 && (mc & 1)) {
                int btn = mx / 64;
                if (btn == 0) { bc_show_help(); bc_redraw_all(); }
                else if (btn == 1) { bc_rename_entry(); bc_redraw_all(); }
                else if (btn == 2) { bc_view_file(); bc_redraw_all(); }
                else if (btn == 3) { bc_hex_view(); bc_redraw_all(); }
                else if (btn == 4) { bc_copy_file(0); bc_redraw_all(); }
                else if (btn == 5) { bc_copy_file(1); bc_redraw_all(); }
                else if (btn == 6) { bc_mkdir_entry(); bc_redraw_all(); }
                else if (btn == 7) { bc_del_file(); bc_redraw_all(); }
                else if (btn == 8) { bc_pan[bc_act].dev ^= 1; bc_pan[bc_act].cwd[0] = 0; bc_scan_panel(bc_act); bc_redraw_all(); }
                else return;
            }
        }
        uint8_t k = KEY_IN; if (!k) continue;
        BcPanel *pn = &bc_pan[bc_act];
        if (k == 27 || k == '0' || k == 'q' || k == 'Q') break;
        else if (k == 9) { int old_a = bc_act; bc_act = 1 - bc_act; bc_draw_panel(old_a); bc_draw_panel(bc_act); }
        else if (k == 17 && pn->sel > 0) {
            int old_s = pn->sel; pn->sel--;
            if (pn->sel < pn->top) { pn->top = pn->sel; bc_draw_panel(bc_act); }
            else { bc_draw_row(bc_act, old_s - pn->top); bc_draw_row(bc_act, pn->sel - pn->top); bc_draw_status(bc_act); bc_draw_scrollbar(bc_act); }
        }
        else if (k == 18 && pn->sel + 1 < pn->count) {
            int old_s = pn->sel; pn->sel++;
            if (pn->sel >= pn->top + 24) { pn->top = pn->sel - 23; bc_draw_panel(bc_act); }
            else { bc_draw_row(bc_act, old_s - pn->top); bc_draw_row(bc_act, pn->sel - pn->top); bc_draw_status(bc_act); bc_draw_scrollbar(bc_act); }
        }
        else if (k == '1' || k == 'h' || k == 'H') { bc_show_help(); bc_redraw_all(); }
        else if (k == '2' || k == 'r' || k == 'R') { bc_rename_entry(); bc_redraw_all(); }
        else if (k == '3' || k == 'v' || k == 'V') { bc_view_file(); bc_redraw_all(); }
        else if (k == '4' || k == 'x' || k == 'X') { bc_hex_view(); bc_redraw_all(); }
        else if (k == '5' || k == 'c' || k == 'C') { bc_copy_file(0); bc_redraw_all(); }
        else if (k == '6' || k == 'n' || k == 'N') { bc_copy_file(1); bc_redraw_all(); }
        else if (k == '7' || k == 'm' || k == 'M') { bc_mkdir_entry(); bc_redraw_all(); }
        else if (k == '8' || k == 'd' || k == 'D') { bc_del_file(); bc_redraw_all(); }
        else if (k == '9' || k == 'w' || k == 'W') { pn->dev ^= 1; pn->cwd[0] = 0; bc_scan_panel(bc_act); bc_redraw_all(); }
        else if (k == 13) {
            const char *fn = pn->files[pn->sel];
            if (bc_is_dir_entry(fn)) { bc_enter_dir(bc_act, fn); bc_scan_panel(bc_act); bc_draw_panel(bc_act); }
            else if (is_bin_ext(fn) && pn->dev == 1) { char fp[80]; bc_full_path(bc_act, fn, fp, 80); TEXT_MODE = 0; run_disk_bin(fp); TEXT_MODE = 1; for (int i = 0; i < 2400; i++) TEXT_RAM[i] = 0x1F20; bc_redraw_all(); }
            else { bc_load_basic(); break; }
        }
    }
    BORDER_COLOR = old_b; ink = old_ink; paper = old_pap; cls();
}
#endif
