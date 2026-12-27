#ifndef MODERN_H
#define MODERN_H


static int mod_line = 0;
static int mod_col = 0;
static int mod_top = 0;
static char mod_fname[24] = "UNTITLED.BAS";

void mod_ensure_lines(void) {
    if (prog_cnt == 0) {
        prog[0].num = 1;
        prog[0].text[0] = 0;
        prog_cnt = 1;
    }
    for (int i = 0; i < prog_cnt; i++) { const char *s = prog[i].text; while (*s == ' ') s++; if (*s >= '0' && *s <= '9') { uint16_t n = 0; while (*s >= '0' && *s <= '9') { n = n * 10 + (*s - '0'); s++; } prog[i].num = n; } else prog[i].num = i + 1; }
}

void mod_draw_status(void) {
    char st[80];
    for (int i = 0; i < 80; i++) st[i] = ' ';
    st[79] = 0;
    scpy(st + 1, "F2:DSave F3:DLoad F6:TSave F7:TLoad F5:Run Esc:Menu", 53);
    char num[16];
    scpy(st + 56, "Ln:", 4); int_to_buf(mod_line + 1, num); scpy(st + 59, num, 6);
    scpy(st + 66, "Col:", 5); int_to_buf(mod_col + 1, num); scpy(st + 70, num, 6);
    bc_puts(0, 464, st, 0, 13, 80);
}

void mod_draw_row_fast(int r, int clear_bg) {
    (void)clear_bg;
    int li = mod_top + r;
    int y = 16 + r * 16;
    bc_putc(0, y, (char)186, 15, 1); bc_putc(8, y, ' ', 15, 1);
    bc_putc(624, y, ' ', 15, 1); bc_putc(632, y, (char)186, 15, 1);
    if (li < prog_cnt) {
        const char *t = prog[li].text;
        int len = slen(t);
        if (len > 76) len = 76;
        bc_puts(16, y, t, 15, 1, 76);
        (void)len;
    } else {
        bc_puts(16, y, "", 15, 1, 76);
    }
    if (li == mod_line) {
        int c = mod_col < 76 ? mod_col : 75;
        uint8_t ch = (li < prog_cnt && prog[li].text[c]) ? (uint8_t)prog[li].text[c] : ' ';
        bc_putc(16 + c * 8, y, ch, 0, 14);
    }
}
void mod_draw_row(int r) { mod_draw_row_fast(r, 1); }

void mod_draw_from(int start_line) {
    int r0 = start_line - mod_top;
    if (r0 < 0) r0 = 0;
    for (int r = r0; r < 27; r++) mod_draw_row(r);
    mod_draw_status();
}

void mod_draw_all(void) {
    fmode = 1; TEXT_MODE = 1; for (int i = 0; i < 2400; i++) TEXT_RAM[i] = 0x1F20; mod_ensure_lines();
    if (mod_line >= prog_cnt) mod_line = prog_cnt - 1;
    if (mod_line < 0) mod_line = 0;
    int L = slen(prog[mod_line].text);
    if (mod_col > L) mod_col = L;
    if (mod_line < mod_top) mod_top = mod_line;
    if (mod_line >= mod_top + 27) mod_top = mod_line - 26;

    char top[81], bot[81];
    top[0] = (char)201; bot[0] = (char)200;
    for (int i = 1; i < 79; i++) { top[i] = (char)205; bot[i] = (char)205; }
    top[79] = (char)187; bot[79] = (char)188;
    top[80] = bot[80] = 0;

    bc_puts(0, 0, top, 15, 1, 80);
    bc_puts(240, 0, mod_fname, 0, 15, slen(mod_fname));
    TEXT_MODE = 1;
    for (int r = 0; r < 27; r++) {
        bc_putc(8, 16 + r * 16, ' ', 15, 1);
        bc_putc(624, 16 + r * 16, ' ', 15, 1);
        mod_draw_row_fast(r, 0);
    }
    bc_puts(0, 448, bot, 15, 1, 80);
    mod_draw_status();
}

void mod_file_dialog(const char *title, int mode) {
    char name[24]; scpy(name, mod_fname, 24);
    int len = slen(name);
    int bx = 160, by = 184;
    char top[41], empty[41], bot[41];
    top[0] = (char)201; empty[0] = (char)186; bot[0] = (char)200;
    for (int i = 1; i < 39; i++) { top[i] = (char)205; empty[i] = ' '; bot[i] = (char)205; }
    top[39] = (char)187; empty[39] = (char)186; bot[39] = (char)188;
    top[40] = empty[40] = bot[40] = 0;

    while (1) {
        bc_puts(bx, by, top, 15, 2, 40);
        for (int r = 1; r <= 4; r++) {
            bc_puts(bx, by + r * 16, empty, 15, 2, 40);
            bc_putc(bx + 320, by + r * 16, (char)178, 8, 1);
        }
        bc_puts(bx, by + 80, bot, 15, 2, 40);
        bc_putc(bx + 320, by + 80, (char)178, 8, 1);
        for (int c = 1; c <= 40; c++) bc_putc(bx + c * 8, by + 96, (char)178, 8, 1);

        bc_puts(bx + 16, by + 16, title, 14, 2, 36);
        char field[32];
        for (int i = 0; i < 30; i++) field[i] = ' ';
        field[30] = 0;
        scpy(field + 1, name, 28);
        bc_puts(bx + 24, by + 48, field, 0, 15, 30);
        if (len < 28) bc_putc(bx + 32 + len * 8, by + 48, '_', 0, 13);

        uint8_t k = 0;
        while (!(k = KEY_IN)) {}
        if (k == 27) { mod_draw_all(); return; }
        if (k == 13 && len > 0) { scpy(mod_fname, name, 24); break; }
        if (k == 8 && len > 0) name[--len] = 0;
        else if (k >= 32 && k < 127 && len < 22) { name[len++] = (char)k; name[len] = 0; }
    }

    mod_ensure_lines();
    char cmd[64];
    if (mode == 0) scpy(cmd, "DSAVE \"", 10);
    else if (mode == 1) scpy(cmd, "DLOAD \"", 10);
    else if (mode == 2) scpy(cmd, "SAVE \"", 10);
    else scpy(cmd, "LOAD \"", 10);
    scat(cmd, mod_fname, 64);
    scat(cmd, "\"", 64);
    exec_line_seq(cmd);
    if (mode == 1 || mode == 3) { mod_line = 0; mod_col = 0; mod_top = 0; }
    mod_draw_all();
}

void run_modern_basic(void) {
    fmode = 1; TEXT_MODE = 1; for (int i = 0; i < 2400; i++) TEXT_RAM[i] = 0x1F20;
    uint8_t old_b = BORDER_COLOR;
    BORDER_COLOR = 1;
    mod_draw_all();
    while (1) {
        uint8_t k = KEY_IN;
        if (!k) continue;
        char *txt = prog[mod_line].text;
        int L = slen(txt);

        if (k == 27) break;
        else if (k == 21) mod_file_dialog("SAVE TO DISK A:", 0);
        else if (k == 22) mod_file_dialog("LOAD FROM DISK A:", 1);
        else if (k == 23) mod_file_dialog("SAVE TO TAPE T:", 2);
        else if (k == 24) mod_file_dialog("LOAD FROM TAPE T:", 3);
        else if (k == 9) {
            fmode = 3; ink = 0; paper = 7; BORDER_COLOR = 7; cls();
            exec_line_seq("RUN");
            print("\n[Press any key to return]");
            while (!KEY_IN) {}
            BORDER_COLOR = 1; mod_draw_all();
        }
        else if (k == 17 && mod_line > 0) {
            int prev = mod_line--; mod_draw_row(prev - mod_top);
            if (mod_line < mod_top) { mod_top = mod_line; mod_draw_all(); }
            else { mod_draw_row(mod_line - mod_top); mod_draw_status(); }
        }
        else if (k == 18 && mod_line + 1 < prog_cnt) {
            int prev = mod_line++; mod_draw_row(prev - mod_top);
            if (mod_line >= mod_top + 27) { mod_top = mod_line - 26; mod_draw_all(); }
            else { mod_draw_row(mod_line - mod_top); mod_draw_status(); }
        }
        else if (k == 19 && mod_col > 0) { mod_col--; mod_draw_row(mod_line - mod_top); mod_draw_status(); }
        else if (k == 20 && mod_col < L) { mod_col++; mod_draw_row(mod_line - mod_top); mod_draw_status(); }
        else if (k == 13 && prog_cnt < MAX_LINES) {
            for (int i = prog_cnt; i > mod_line + 1; i--) prog[i] = prog[i - 1];
            prog_cnt++;
            scpy(prog[mod_line + 1].text, &txt[mod_col], 75);
            txt[mod_col] = 0;
            mod_line++; mod_col = 0;
            if (mod_line >= mod_top + 27) { mod_top = mod_line - 26; mod_draw_all(); } else mod_draw_from(mod_line - 1);
        }
        else if (k == 127 && mod_col < L) { for (int i = mod_col; i < L; i++) txt[i] = txt[i + 1]; mod_draw_row(mod_line - mod_top); mod_draw_status(); } else if (k == 8) {
            if (mod_col > 0) {
                for (int i = mod_col - 1; i < L; i++) txt[i] = txt[i + 1];
                mod_col--; mod_draw_row(mod_line - mod_top); mod_draw_status();
            } else if (mod_line > 0) {
                int prev_len = slen(prog[mod_line - 1].text);
                scat(prog[mod_line - 1].text, txt, 75);
                for (int i = mod_line; i < prog_cnt - 1; i++) prog[i] = prog[i + 1];
                prog_cnt--; mod_line--; mod_col = prev_len;
                mod_draw_all();
            }
        }
        else if (k >= 32 && k != 127 && L < 74) {
            for (int i = L; i >= mod_col; i--) txt[i + 1] = txt[i];
            txt[mod_col++] = (char)k;
            mod_draw_row(mod_line - mod_top); mod_draw_status();
        }
    }
    BORDER_COLOR = old_b;
}
#endif
