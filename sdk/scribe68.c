#include "altdos_sdk.h"

#define MAX_WLINES 250
#define MAX_WCOLS  72

/* Стили: 0=Normal, 1=H1, 2=H2, 3=List, 4=Math | Флаги: 1=Bold, 2=Italic, 4=Underline | Выравнивание: 0=Left, 1=Center, 2=Right */
typedef struct {
    uint8_t style;
    uint8_t flags;
    uint8_t align;
    uint8_t len;
    char text[MAX_WCOLS];
} WLine;

static WLine *doc = (WLine *)0x320000;
static char *exp_buf = (char *)0x360000;
static int line_cnt = 1, cur_l = 0, cur_c = 0, top_l = 0, zoom_2x = 0;
static char cur_doc_name[32] = "DOC";
static char status_msg[64] = "Ready | Scribe-68";

static void draw_styled_char(int x, int y, char ch, uint8_t fg, uint8_t bg, int sc, uint8_t flags) {
    uint8_t idx = (uint8_t)ch;
    for (int r = 0; r < 16; r++) {
        uint8_t row = font16[idx][r];
        if (flags & 1) row |= (row >> 1);
        int slant = (flags & 2) ? ((15 - r) >> 3) : 0;
        for (int c = 0; c < 8; c++) {
            uint8_t col = (row & (0x80 >> c)) ? fg : bg;
            if (col == 255) continue;
            if (sc <= 1) dos_pixel(x + c + slant, y + r, col);
            else dos_fill_rect(x + (c + slant) * sc, y + r * sc, sc, sc, col);
        }
    }
    if (flags & 4) dos_fill_rect(x, y + 16 * sc, 8 * sc, 1, fg);
}

static void ui_puts16(int x, int y, const char *s, uint8_t fg, uint8_t bg) {
    while (*s) { draw_styled_char(x, y, *s++, fg, bg, 1, 0); x += 8; }
}

static void draw_styled_str(int x, int y, const char *s, uint8_t fg, uint8_t bg, int sc, uint8_t flags) {
    int step = 8 * (sc <= 1 ? 1 : sc);
    while (*s) { draw_styled_char(x, y, *s++, fg, bg, sc, flags); x += step; }
}

static int prompt_box(const char *title, char *buf, int max_len) {
    int len = 0; while (buf[len]) len++;
    while (1) {
        dos_fill_rect(140, 190, 360, 74, COL_WHITE);
        dos_rect(140, 190, 360, 74, COL_BLUE);
        dos_fill_rect(142, 192, 356, 18, COL_BLUE);
        dos_puts(148, 197, title, COL_BRIGHT_YELLOW, COL_BLUE, 1);
        dos_fill_rect(152, 222, 336, 18, COL_BLACK);
        dos_puts(156, 227, buf, COL_BRIGHT_WHITE, COL_BLACK, 1);
        dos_puts(156 + len * 8, 227, "_", COL_BRIGHT_GREEN, COL_BLACK, 1);
        dos_puts(152, 248, "[ENTER] OK   [ESC] Cancel", COL_BLACK, COL_WHITE, 1);
        dos_vsync();
        uint8_t k = DOS_KEY;
        if (!k) continue;
        if (k == KEY_ENTER) return 1;
        if (k == KEY_ESC) return 0;
        if (k == KEY_BACKSPACE && len > 0) buf[--len] = 0;
        else if (k >= 32 && k != 127 && len < max_len - 1) { buf[len++] = (char)k; buf[len] = 0; }
    }
}

static void save_draft(void) {
    dos_file_save(ALTDOS_APP_CACHE("SCRIBE68", "DRAFT.S68"), doc, (uint32_t)line_cnt * sizeof(WLine));
}

static int starts_with(const char *s, const char *pfx) {
    int i = 0; while (pfx[i]) { if (s[i] != pfx[i]) return 0; i++; } return 1;
}

static int has_substr(const char *s, const char *sub) {
    for (int i = 0; s[i]; i++) {
        int j = 0;
        while (sub[j] && s[i + j] == sub[j]) j++;
        if (!sub[j]) return 1;
    }
    return 0;
}

static void open_doc_file(const char *fn) {
    uint32_t sz = dos_file_load(fn, exp_buf, 110000);
    if (sz == 0xFFFFFFFF || sz == 0 || sz > 110000) { dos_strcpy(status_msg, "File not found!", 64); return; }
    exp_buf[sz] = 0;
    line_cnt = 0;
    int in_doc = (!has_substr(exp_buf, "\\begin{document}"));
    const char *p = exp_buf;
    while (*p && line_cnt < MAX_WLINES) {
        char line[256]; int li = 0;
        while (*p && *p != '\n' && *p != '\r' && li < 250) line[li++] = *p++;
        while (*p == '\n' || *p == '\r') p++;
        line[li] = 0;
        if (!in_doc) { if (starts_with(line, "\\begin{document}")) in_doc = 1; continue; }
        if (starts_with(line, "\\end{document}")) break;
        if (li == 0 || starts_with(line, "\\begin{") || starts_with(line, "\\end{") || starts_with(line, "\\[") || starts_with(line, "\\]")) continue;
        WLine *w = &doc[line_cnt++];
        memset(w, 0, sizeof(WLine));
        const char *txt = line;
        if (starts_with(line, "\\section{")) { w->style = 1; txt = line + 9; if (li > 10 && line[li-1]=='}') line[li-1]=0; }
        else if (starts_with(line, "\\subsection{")) { w->style = 2; txt = line + 12; if (li > 13 && line[li-1]=='}') line[li-1]=0; }
        else if (starts_with(line, "  \\item ")) { w->style = 3; txt = line + 8; }
        else if (starts_with(line, "\\item ")) { w->style = 3; txt = line + 6; }
        dos_strcpy(w->text, txt, MAX_WCOLS);
        int l2 = 0; while (w->text[l2]) l2++; w->len = (uint8_t)l2;
    }
    if (line_cnt == 0) { memset(&doc[0], 0, sizeof(WLine)); line_cnt = 1; }
    cur_l = 0; cur_c = 0; top_l = 0;
    dos_strcpy(status_msg, "Opened: ", 64);
    int sl = 8; for (int i = 0; fn[i] && sl < 62; i++) status_msg[sl++] = fn[i]; status_msg[sl] = 0;
}

static void load_draft(void) {
    if (DOS_CMD_ARG[0]) { open_doc_file(DOS_CMD_ARG); return; }
    uint32_t sz = dos_file_load(ALTDOS_APP_CACHE("SCRIBE68", "DRAFT.S68"), doc, MAX_WLINES * sizeof(WLine));
    if (sz != 0xFFFFFFFF && sz >= sizeof(WLine) && sz <= MAX_WLINES * sizeof(WLine)) {
        line_cnt = (int)(sz / sizeof(WLine));
        if (line_cnt < 1) line_cnt = 1;
    } else {
        memset(doc, 0, sizeof(WLine) * 4);
        doc[0].style = 1; doc[0].align = 1;
        dos_strcpy(doc[0].text, "Scribe-68 Document", MAX_WCOLS); doc[0].len = 18;
        doc[1].style = 0;
        dos_strcpy(doc[1].text, "WYSIWYG Word Processor with LaTeX, RTF & PDF export.", MAX_WCOLS); doc[1].len = 52;
        line_cnt = 2;
    }
}

static int exp_p = 0;
static void ep_c(char c) { if (exp_p < 120000) exp_buf[exp_p++] = c; }
static void ep_s(const char *s) { while (*s) ep_c(*s++); }
static void ep_i(int v) {
    char t[16]; int i = 0;
    if (v < 0) { ep_c('-'); v = -v; }
    if (v == 0) { ep_c('0'); return; }
    while (v > 0) { t[i++] = '0' + (v % 10); v /= 10; }
    while (i > 0) ep_c(t[--i]);
}

static void ep_cp866_utf8(const char *s, int esc_tex) {
    for (int i = 0; s[i]; i++) {
        uint8_t c = (uint8_t)s[i];
        if (esc_tex && (c=='%'||c=='&'||c=='#'||c=='_'||c=='$'||c=='{'||c=='}')) { ep_c('\\'); ep_c((char)c); }
        else if (c < 128) ep_c((char)c);
        else if (c >= 0x80 && c <= 0xAF) { uint16_t u = 0x0410 + (c - 0x80); ep_c((char)(0xC0 | (u >> 6))); ep_c((char)(0x80 | (u & 0x3F))); }
        else if (c >= 0xE0 && c <= 0xEF) { uint16_t u = 0x0440 + (c - 0xE0); ep_c((char)(0xC0 | (u >> 6))); ep_c((char)(0x80 | (u & 0x3F))); }
        else if (c == 0xF0) { ep_c((char)0xD0); ep_c((char)0x81); }
        else if (c == 0xF1) { ep_c((char)0xD1); ep_c((char)0x91); }
        else ep_c(' ');
    }
}

static void export_tex(const char *fn) {
    exp_p = 0;
    ep_s("\\documentclass[a4paper,12pt]{article}\n\\usepackage[utf8]{inputenc}\n\\usepackage[T2A]{fontenc}\n\\usepackage[russian]{babel}\n\\usepackage{amsmath,amssymb}\n\\begin{document}\n\n");
    int in_list = 0;
    for (int i = 0; i < line_cnt; i++) {
        WLine *w = &doc[i];
        if (w->style == 3 && !in_list) { ep_s("\\begin{itemize}\n"); in_list = 1; }
        if (w->style != 3 && in_list) { ep_s("\\end{itemize}\n\n"); in_list = 0; }
        if (w->align == 1 && w->style != 1) ep_s("\\begin{center}\n");
        if (w->align == 2 && w->style != 1) ep_s("\\begin{flushright}\n");
        if (w->style == 1) { ep_s("\\section{"); ep_cp866_utf8(w->text, 1); ep_s("}\n"); }
        else if (w->style == 2) { ep_s("\\subsection{"); ep_cp866_utf8(w->text, 1); ep_s("}\n"); }
        else if (w->style == 3) { ep_s("  \\item "); ep_cp866_utf8(w->text, 1); ep_s("\n"); }
        else if (w->style == 4) { ep_s("\\[\n  "); ep_cp866_utf8(w->text, 0); ep_s("\n\\]\n"); }
        else {
            if (w->flags & 1) ep_s("\\textbf{");
            if (w->flags & 2) ep_s("\\textit{");
            if (w->flags & 4) ep_s("\\underline{");
            ep_cp866_utf8(w->text, 1);
            if (w->flags & 4) ep_s("}");
            if (w->flags & 2) ep_s("}");
            if (w->flags & 1) ep_s("}");
            ep_s("\n\n");
        }
        if (w->align == 1 && w->style != 1) ep_s("\\end{center}\n");
        if (w->align == 2 && w->style != 1) ep_s("\\end{flushright}\n");
    }
    if (in_list) ep_s("\\end{itemize}\n");
    ep_s("\n\\end{document}\n");
    dos_file_save(fn, exp_buf, (uint32_t)exp_p);
}

static void export_rtf(const char *fn) {
    exp_p = 0;
    ep_s("{\\rtf1\\ansi\\ansicpg866\\deff0{\\fonttbl{\\f0\\fswiss Arial;}}\\fs24\n");
    for (int i = 0; i < line_cnt; i++) {
        WLine *w = &doc[i];
        ep_s("\\pard");
        if (w->align == 1) ep_s("\\qc"); else if (w->align == 2) ep_s("\\qr");
        if (w->style == 1) ep_s("\\fs44\\b ");
        else if (w->style == 2) ep_s("\\fs32\\b ");
        else if (w->style == 3) ep_s("\\li360 \\bullet  ");
        else {
            if (w->flags & 1) ep_s("\\b");
            if (w->flags & 2) ep_s("\\i");
            if (w->flags & 4) ep_s("\\ul");
            ep_s(" ");
        }
        for (int j = 0; w->text[j]; j++) {
            char c = w->text[j];
            if (c == '\\' || c == '{' || c == '}') ep_c('\\');
            ep_c(c);
        }
        ep_s("\\b0\\i0\\ulnone\\fs24\\par\n");
    }
    ep_s("}\n");
    dos_file_save(fn, exp_buf, (uint32_t)exp_p);
}

static void export_pdf(const char *fn) {
    exp_p = 0; int xref[6];
    ep_s("%PDF-1.4\n");
    xref[1] = exp_p; ep_s("1 0 obj<< /Type /Catalog /Pages 2 0 R >>endobj\n");
    xref[2] = exp_p; ep_s("2 0 obj<< /Type /Pages /Kids [3 0 R] /Count 1 >>endobj\n");
    xref[3] = exp_p; ep_s("3 0 obj<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] /Contents 4 0 R /Resources << /Font << /F1 5 0 R >> >> >>endobj\n");
    xref[4] = exp_p; ep_s("4 0 obj<< /Length 4096 >>stream\nBT /F1 12 Tf 50 780 Td 18 TL\n");
    for (int i = 0; i < line_cnt && i < 40; i++) {
        ep_c('(');
        for (int j = 0; doc[i].text[j]; j++) {
            uint8_t c = (uint8_t)doc[i].text[j];
            if (c == '(' || c == ')' || c == '\\') ep_c('\\');
            ep_c((c >= 32 && c < 127) ? (char)c : '?');
        }
        ep_s(") ' \n");
    }
    ep_s("ET\nendstream\nendobj\n");
    xref[5] = exp_p; ep_s("5 0 obj<< /Type /Font /Subtype /Type1 /BaseFont /Courier >>endobj\n");
    int xstart = exp_p;
    ep_s("xref\n0 6\n0000000000 65535 f \n");
    for (int o = 1; o <= 5; o++) {
        int v = xref[o], d = 1000000000;
        for (int k = 0; k < 10; k++) { ep_c('0' + (v / d) % 10); d /= 10; }
        ep_s(" 00000 n \n");
    }
    ep_s("trailer<< /Size 6 /Root 1 0 R >>\nstartxref\n"); ep_i(xstart); ep_s("\n%%EOF\n");
    dos_file_save(fn, exp_buf, (uint32_t)exp_p);
}

static void insert_str_at_cursor(const char *ins) {
    WLine *w = &doc[cur_l];
    for (int i = 0; ins[i] && w->len < MAX_WCOLS - 1; i++) {
        for (int j = w->len; j > cur_c; j--) w->text[j] = w->text[j - 1];
        w->text[cur_c++] = ins[i]; w->len++; w->text[w->len] = 0;
    }
}

static void math_palette(void) {
    const char *items[8] = {
        "1: \\frac{a}{b}", "2: \\sqrt{x}", "3: \\int_{a}^{b}", "4: \\sum_{i=1}^{n}",
        "5: \\alpha + \\beta", "6: \\pi \\cdot r^2", "7: \\infty", "8: \\le \\ge \\neq"
    };
    const char *vals[8] = { "\\frac{a}{b}", "\\sqrt{x}", "\\int_{a}^{b}", "\\sum_{i=1}^{n}", "\\alpha + \\beta", "\\pi \\cdot r^2", "\\infty", "\\le \\ge \\neq" };
    dos_fill_rect(180, 130, 280, 175, COL_WHITE);
    dos_rect(180, 130, 280, 175, COL_BLUE);
    dos_fill_rect(182, 132, 276, 18, COL_BLUE);
    dos_puts(188, 137, "Math & LaTeX Symbols (1-8)", COL_BRIGHT_YELLOW, COL_BLUE, 1);
    for (int i = 0; i < 8; i++) dos_puts(194, 158 + i * 16, items[i], COL_BLACK, COL_WHITE, 1);
    while (1) {
        dos_vsync();
        if (DOS_MOUSE_BTN & 1) {
            int mx = DOS_MOUSE_X, my = DOS_MOUSE_Y;
            while (DOS_MOUSE_BTN & 1) { dos_mouse_update(); }
            if (mx >= 180 && mx < 460 && my >= 158 && my < 286) { insert_str_at_cursor(vals[(my - 158) / 16]); return; }
            return;
        }
        uint8_t k = DOS_KEY;
        if (k == KEY_ESC) return;
        if (k >= '1' && k <= '8') { insert_str_at_cursor(vals[k - '1']); return; }
    }
}

static void find_text(void) {
    char q[32] = {0};
    if (!prompt_box("Find Text in Document", q, 32) || !q[0]) return;
    for (int step = 1; step <= line_cnt; step++) {
        int idx = (cur_l + step) % line_cnt;
        for (int c = 0; doc[idx].text[c]; c++) {
            int m = 1;
            for (int j = 0; q[j]; j++) if (doc[idx].text[c + j] != q[j]) { m = 0; break; }
            if (m) { cur_l = idx; cur_c = c; if (cur_l < top_l || cur_l > top_l + 20) top_l = cur_l; dos_strcpy(status_msg, "Found match!", 64); return; }
        }
    }
    dos_strcpy(status_msg, "Not found.", 64);
}

static void render_word(void) {
    dos_cls(COL_BRIGHT_WHITE);
    dos_fill_rect(0, 0, 640, 22, COL_BLUE);
    ui_puts16(8, 3, "SCRIBE-68 | [H1] [H2] [Align] [List] [Math] [Sym] [Find] [Zoom]", COL_BRIGHT_YELLOW, COL_BLUE);
    dos_fill_rect(0, 22, 640, 20, COL_WHITE);
    ui_puts16(8, 24, "[B]old [I]tal [U]ndr | Style:", COL_BLACK, COL_WHITE);
    const char *st_n[5] = {"Normal", "H1-Sec", "H2-Sub", "Bullet", "Formula"};
    ui_puts16(240, 24, st_n[doc[cur_l].style], COL_RED, COL_WHITE);
    int words = 0;
    for (int i = 0; i < line_cnt; i++) {
        int inw = 0;
        for (int j = 0; j < doc[i].len; j++) { if (doc[i].text[j] != ' ') { if (!inw) { words++; inw = 1; } } else inw = 0; }
    }
    ui_puts16(340, 24, "L:", COL_BLACK, COL_WHITE);
    char nb[12]; int ni = 0, v = line_cnt; if (!v) nb[ni++]='0'; else { char t[8]; int ti=0; while(v){t[ti++]='0'+(v%10);v/=10;} while(ti)nb[ni++]=t[--ti]; } nb[ni]=0;
    ui_puts16(356, 24, nb, COL_BLUE, COL_WHITE);
    ui_puts16(400, 24, "W:", COL_BLACK, COL_WHITE);
    ni = 0; v = words; if (!v) nb[ni++]='0'; else { char t[8]; int ti=0; while(v){t[ti++]='0'+(v%10);v/=10;} while(ti)nb[ni++]=t[--ti]; } nb[ni]=0;
    ui_puts16(416, 24, nb, COL_BLUE, COL_WHITE);

    int y = 48;
    for (int i = top_l; i < line_cnt && y < 444; i++) {
        WLine *w = &doc[i];
        int sc = ((w->style == 1) ? 2 : 1) + zoom_2x;
        int lh = sc * 16 + 4;
        uint8_t bg = (w->style == 4) ? COL_WHITE : COL_BRIGHT_WHITE;
        uint8_t fg = (w->style == 4) ? COL_BLUE : COL_BLACK;
        if (w->style == 4) dos_fill_rect(24, y - 2, 592, lh, COL_WHITE);
        int tw = w->len * 8 * sc;
        int x = 32;
        if (w->align == 1) x = (640 - tw) / 2;
        else if (w->align == 2) x = 608 - tw;
        if (x < 24) x = 24;
        if (w->style == 3) { dos_puts(24, y, "*", COL_RED, bg, 1); x += 12; }
        draw_styled_str(x, y, w->text, fg, bg, sc, w->flags | (w->style == 2 ? 1 : 0));
        if (w->style == 1) dos_fill_rect(32, y + 16 * sc + 1, 576, 2, COL_BLUE);
        if (i == cur_l) {
            int cx = x + cur_c * 8 * sc;
            dos_fill_rect(cx, y, 2, 16 * sc, COL_RED);
        }
        y += lh;
    }

    dos_fill_rect(0, 458, 640, 22, COL_BLUE);
    ui_puts16(8, 461, "[.TEX] [.RTF] [.PDF] [Open] [New] [Exit] | ", COL_BRIGHT_WHITE, COL_BLUE);
    ui_puts16(352, 461, status_msg, COL_BRIGHT_CYAN, COL_BLUE);
}

void dos_main(void) {
    dos_mouse_init();
    load_draft();
    render_word();
    while (1) {
        dos_vsync();
        WLine *w = &doc[cur_l];
        if (DOS_MOUSE_BTN & 1) {
            int mx = DOS_MOUSE_X, my = DOS_MOUSE_Y;
            while (DOS_MOUSE_BTN & 1) { dos_mouse_update(); }
            if (my < 20) {
                if (mx >= 112 && mx < 160) w->style = (w->style == 1) ? 0 : 1;
                else if (mx >= 160 && mx < 208) w->style = (w->style == 2) ? 0 : 2;
                else if (mx >= 208 && mx < 272) w->align = (w->align + 1) % 3;
                else if (mx >= 272 && mx < 336) w->style = (w->style == 3) ? 0 : 3;
                else if (mx >= 336 && mx < 400) w->style = (w->style == 4) ? 0 : 4;
                else if (mx >= 392 && mx < 448) math_palette();
                else if (mx >= 448 && mx < 504) find_text();
                else if (mx >= 504 && mx < 568) zoom_2x ^= 1;
                render_word(); continue;
            } else if (my >= 20 && my < 38) {
                if (mx < 64) w->flags ^= 1;
                else if (mx >= 64 && mx < 120) w->flags ^= 2;
                else if (mx >= 120 && mx < 176) w->flags ^= 4;
                render_word(); continue;
            } else if (my >= 460) {
                char fn[32];
                if (mx < 64) { dos_strcpy(fn, "DOC.TEX", 32); if (prompt_box("Export LaTeX (.TEX)", fn, 32)) { export_tex(fn); dos_strcpy(status_msg, "Exported .TEX!", 64); } }
                else if (mx >= 64 && mx < 120) { dos_strcpy(fn, "DOC.RTF", 32); if (prompt_box("Export Word (.RTF)", fn, 32)) { export_rtf(fn); dos_strcpy(status_msg, "Exported .RTF!", 64); } }
                else if (mx >= 120 && mx < 176) { dos_strcpy(fn, "DOC.PDF", 32); if (prompt_box("Export PDF (.PDF)", fn, 32)) { export_pdf(fn); dos_strcpy(status_msg, "Exported .PDF!", 64); } }
                else if (mx >= 176 && mx < 232) { dos_strcpy(fn, "DOC.TEX", 32); if (prompt_box("Open File (.TEX/.TXT)", fn, 32)) open_doc_file(fn); }
                else if (mx >= 232 && mx < 280) { memset(doc, 0, sizeof(WLine)); line_cnt = 1; cur_l = 0; cur_c = 0; top_l = 0; dos_strcpy(status_msg, "New document", 64); }
                else if (mx >= 280 && mx < 340) { save_draft(); return; }
                render_word(); continue;
            }
        }
        uint8_t k = DOS_KEY;
        if (!k) continue;
        if (k == KEY_ESC) { save_draft(); return; }
        else if (k == 2)  { w->flags ^= 1; }
        else if (k == 9)  { w->flags ^= 2; }
        else if (k == 21) { if (cur_l > 0) { top_l -= 15; if (top_l < 0) top_l = 0; cur_l = top_l; cur_c = 0; } }
        else if (k == 22) { top_l += 15; if (top_l >= line_cnt) top_l = line_cnt - 1; cur_l = top_l; cur_c = 0; }
        else if (k == 6)  { find_text(); }
        else if (k == 13 && line_cnt < MAX_WLINES) {
            for (int j = line_cnt; j > cur_l + 1; j--) doc[j] = doc[j - 1];
            line_cnt++;
            WLine *nw = &doc[cur_l + 1];
            memset(nw, 0, sizeof(WLine));
            nw->style = (w->style == 3) ? 3 : 0; nw->align = w->align;
            for (int j = cur_c; j < w->len; j++) nw->text[nw->len++] = w->text[j];
            w->text[cur_c] = 0; w->len = (uint8_t)cur_c;
            cur_l++; cur_c = 0; save_draft();
        } else if (k == KEY_UP && cur_l > 0) { cur_l--; if (cur_c > doc[cur_l].len) cur_c = doc[cur_l].len; if (cur_l < top_l) top_l = cur_l; }
        else if (k == KEY_DOWN && cur_l + 1 < line_cnt) { cur_l++; if (cur_c > doc[cur_l].len) cur_c = doc[cur_l].len; if (cur_l - top_l > 22) top_l++; }
        else if (k == KEY_LEFT && cur_c > 0) cur_c--;
        else if (k == KEY_RIGHT && cur_c < w->len) cur_c++;
        else if (k == KEY_BACKSPACE) {
            if (cur_c > 0) {
                for (int j = cur_c - 1; j < w->len; j++) w->text[j] = w->text[j + 1];
                w->len--; cur_c--;
            } else if (cur_l > 0) {
                WLine *pw = &doc[cur_l - 1];
                int oc = pw->len;
                for (int j = 0; j < w->len && pw->len < MAX_WCOLS - 1; j++) pw->text[pw->len++] = w->text[j];
                pw->text[pw->len] = 0;
                for (int j = cur_l; j < line_cnt - 1; j++) doc[j] = doc[j + 1];
                line_cnt--; cur_l--; cur_c = oc;
            }
        } else if (k >= 32 && k != 127) {
            if (w->len >= MAX_WCOLS - 2 && line_cnt < MAX_WLINES) {
                for (int j = line_cnt; j > cur_l + 1; j--) doc[j] = doc[j - 1];
                line_cnt++;
                WLine *nw = &doc[cur_l + 1];
                memset(nw, 0, sizeof(WLine));
                nw->style = w->style; nw->align = w->align; nw->flags = w->flags;
                nw->text[0] = (char)k; nw->len = 1;
                cur_l++; cur_c = 1;
            } else if (w->len < MAX_WCOLS - 1) {
                for (int j = w->len; j > cur_c; j--) w->text[j] = w->text[j - 1];
                w->text[cur_c++] = (char)k; w->len++; w->text[w->len] = 0;
            }
        }
        render_word();
    }
}
