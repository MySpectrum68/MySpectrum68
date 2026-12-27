#ifndef BASIC_CORE_H
#define BASIC_CORE_H
#include "data.h"
#include "sprites.h"
void run_modern_basic(void);
void show_boot_menu(void);
void run_boronul(void);
void view_image_file(const char *fname, uint8_t dev);
void run_meshtastic(void);
void run_irc(void);
void run_kolobok(void);
void run_paint(const char *open_file);

#define MAX_LINES 512
typedef struct { uint16_t num; char text[128]; } ProgLine;
typedef struct { int var; int32_t limit; int32_t step; int line_idx; const char *resume_ptr; } ForFrame;
typedef struct { int line_idx; const char *resume_ptr; } GosubFrame;
typedef struct { int line_idx; const char *resume_ptr; int is_repeat; } LoopFrame;

ProgLine prog[MAX_LINES];
int prog_cnt = 0;
int32_t vars[MAX_VARS];
char var_names[MAX_VARS][16];
int var_cnt = 26;

ForFrame fstack[16]; int fsp = 0;
GosubFrame gstack[32]; int gsp = 0;
LoopFrame lstack[16]; int lsp = 0;
int run_pc = -1;
int ql_fill = 0;
int32_t sel_stack[16]; int sel_sp = 0; int sel_matched[16];
const char *next_stmt_ptr = 0;
const char *p;
int data_line = 0;
const char *data_ptr = 0;

void reset_vars(void) {
    memset(vars, 0, sizeof(vars));
    memset(var_names, 0, sizeof(var_names));
    var_cnt = 26;
    data_line = 0;
    data_ptr = 0;
    reset_data();
}

void skip_sp(void) { while (*p == ' ') p++; }

char up(char c) { return (c >= 'a' && c <= 'z') ? (c - 32) : c; }

int is_id_char(char c) {
    c = up(c);
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

int is_kw_ahead(const char *s, const char *kw) {
    while (*s == ' ') s++;
    while (*kw && up(*s) == *kw) { kw++; s++; }
    if (*kw != 0) return 0;
    return !is_id_char(*s);
}

int match_kw(const char *kw) {
    skip_sp();
    const char *s = p;
    while (*kw && up(*s) == *kw) { kw++; s++; }
    if (*kw == 0 && !is_id_char(*s)) {
        p = s; skip_sp(); return 1;
    }
    return 0;
}

int parse_ident(char *name, int *is_str) {
    skip_sp();
    if (up(*p) < 'A' || up(*p) > 'Z') return 0;
    int i = 0;
    while (is_id_char(*p)) {
        if (i < 15) name[i++] = up(*p);
        p++;
    }
    name[i] = 0;
    if (*p == '$') { *is_str = 1; p++; } else { *is_str = 0; }
    skip_sp();
    return 1;
}

int resolve_var(const char *name) {
    if (name[1] == 0) return name[0] - 'A';
    for (int i = 26; i < var_cnt; i++) if (seq(var_names[i], name)) return i;
    if (var_cnt < MAX_VARS - 1) { scpy(var_names[var_cnt], name, 16); vars[var_cnt] = 0; return var_cnt++; }
    print("Out of vars\n"); var_names[MAX_VARS - 1][0] = 0; return MAX_VARS - 1;
}

int resolve_svar(const char *name) {
    if (name[1] == 0) return name[0] - 'A';
    for (int i = 26; i < svar_cnt; i++) if (seq(svar_names[i], name)) return i;
    if (svar_cnt < MAX_SVARS - 1) { scpy(svar_names[svar_cnt], name, 16); svars[svar_cnt][0] = 0; return svar_cnt++; }
    print("Out of string vars\n");
    svar_names[MAX_SVARS - 1][0] = 0; return MAX_SVARS - 1;
}

int resolve_arr(const char *name, int create) {
    if (name[1] == 0) return name[0] - 'A';
    for (int i = 26; i < arr_cnt; i++) if (seq(arr_names[i], name)) return i;
    if (create && arr_cnt < MAX_ARRS) { scpy(arr_names[arr_cnt], name, 16); return arr_cnt++; }
    return -1;
}

int32_t fp_atn(int32_t x) {
    int neg = 0, inv = 0;
    if (x < 0) { x = -x; neg = 1; }
    if (x > FP_ONE) { x = fp_div(FP_ONE, x); inv = 1; }
    int32_t x2 = fp_mul(x, x);
    int32_t res = fp_mul(x, FP_ONE - fp_mul(x2, 21845) + fp_mul(fp_mul(x2, x2), 13107));
    if (inv) res = 102944 - res;
    return neg ? -res : res;
}
int32_t fp_asn(int32_t x) {
    if (x >= FP_ONE) return 102944;
    if (x <= -FP_ONE) return -102944;
    int32_t d = fp_sqr(FP_ONE - fp_mul(x, x));
    return d ? fp_atn(fp_div(x, d)) : (x > 0 ? 102944 : -102944);
}
int32_t fp_acs(int32_t x) { return 102944 - fp_asn(x); }
int32_t fp_exp(int32_t x) {
    if (x > 655360) x = 655360;
    if (x < -655360) return 0;
    int32_t term = FP_ONE, sum = FP_ONE;
    for (int i = 1; i <= 12; i++) { term = fp_div(fp_mul(term, x), i << 16); sum += term; }
    return sum > 0 ? sum : 0;
}
int32_t fp_ln(int32_t x) {
    if (x <= 0) return -655360;
    int32_t k = 0;
    while (x > 131072) { x >>= 1; k++; }
    while (x < 65536)  { x <<= 1; k--; }
    int32_t y = fp_div(x - FP_ONE, x + FP_ONE), y2 = fp_mul(y, y);
    return 2 * fp_mul(y, FP_ONE + fp_div(y2, 3 << 16) + fp_div(fp_mul(y2, y2), 5 << 16)) + k * 45426;
}
typedef struct { char name[16]; int d1; int slen; char *ptr; int active; } StrArr;
StrArr sarrays[16];
int resolve_sarr(const char *name, int create) {
    for (int i = 0; i < 16; i++) if (sarrays[i].active && seq(sarrays[i].name, name)) return i;
    if (create) for (int i = 0; i < 16; i++) if (!sarrays[i].active) { scpy(sarrays[i].name, name, 16); return i; }
    return -1;
}

int32_t eval_expr(void);
void eval_str(char *out, int max_n);

typedef struct { char name[16]; char param[16]; char expr[96]; int active; } DefFn;
typedef struct { char name[16]; int line_idx; int param_cnt; char params[4][16]; int active; } ProcDef;
/* LOCAL accepts up to 8 names in addition to the (at most 4) PROC
 * parameters, so both arrays must hold all 8 slots. */
typedef struct { int ret_line; const char *ret_ptr; int param_cnt; int p_vars[8]; int32_t old_vals[8]; } ProcFrame;
DefFn def_fns[16];
ProcDef procs[32];
ProcFrame pstack[16];
int psp = 0, cont_pc = -1;
uint8_t zx_bright = 0, zx_over = 0, zx_flash = 0;

uint8_t read_attr_rc(int32_t row, int32_t col) {
    int cw = (fmode == 3) ? 16 : 8, ch = (fmode == 2) ? 8 : 16;
    int px = col * cw, py = row * ch;
    if (px < 0 || px >= 640 || py < 0 || py >= 480) return 56;
    volatile uint8_t *fb = vram;
    uint8_t c_bg = fb[py * 640 + px], c_fg = c_bg;
    for (int dy = 0; dy < ch; dy++) {
        for (int dx = 0; dx < cw; dx++) {
            uint8_t c = fb[(py + dy) * 640 + (px + dx)];
            if (c != c_bg) { c_fg = c; break; }
        }
        if (c_fg != c_bg) break;
    }
    return (((c_fg & 8) || (c_bg & 8)) ? 64 : 0) | ((c_bg & 7) << 3) | (c_fg & 7);
}

char read_screen_rc(int32_t row, int32_t col) {
    int cw = (fmode == 3) ? 16 : 8, ch = (fmode == 2) ? 8 : 16;
    int px = col * cw, py = row * ch;
    if (px < 0 || px >= 640 || py < 0 || py >= 480) return 0;
    volatile uint8_t *fb = vram;
    uint8_t bg = fb[py * 640 + px], pat[16];
    for (int y = 0; y < 16; y++) {
        uint8_t b = 0;
        int sy = py + ((fmode == 2) ? (y >> 1) : y);
        for (int x = 0; x < 8; x++) {
            int sx = px + ((fmode == 3) ? (x << 1) : x);
            if (fb[sy * 640 + sx] != bg) b |= (1 << (7 - x));
        }
        pat[y] = b;
    }
    for (int c = 32; c < 128; c++) {
        int ok = 1;
        for (int y = 0; y < 16; y++) if (font16[c][y] != pat[y]) { ok = 0; break; }
        if (ok) return (char)c;
    }
    return 0;
}

void scan_procs(void) {
    memset(procs, 0, sizeof(procs));
    int slot = 0;
    for (int i = 0; i < prog_cnt && slot < 32; i++) {
        const char *t = prog[i].text;
        while (*t == ' ') t++;
        if (is_kw_ahead(t, "DEF")) {
            t += 3; while (*t == ' ') t++;
            if (is_kw_ahead(t, "PROC")) {
                t += 4; while (*t == ' ') t++;
                int k = 0;
                while (is_id_char(*t)) { if (k < 15) procs[slot].name[k++] = up(*t); t++; }
                procs[slot].name[k] = 0; procs[slot].line_idx = i + 1; procs[slot].param_cnt = 0;
                while (*t == ' ') t++;
                if (*t == '(') {
                    t++;
                    while (*t && *t != ')' && procs[slot].param_cnt < 4) {
                        while (*t == ' ' || *t == ',') t++;
                        if (*t == ')' || !*t) break;
                        int pk = 0, pc = procs[slot].param_cnt;
                        while (is_id_char(*t)) { if (pk < 15) procs[slot].params[pc][pk++] = up(*t); t++; }
                        procs[slot].params[pc][pk] = 0; procs[slot].param_cnt++;
                    }
                }
                procs[slot].active = 1; slot++;
            }
        }
    }
}

void skip_to_enddef(void) {
    while (run_pc >= 0 && run_pc < prog_cnt) {
        const char *t = prog[run_pc++].text;
        while (*t == ' ') t++;
        if (is_kw_ahead(t, "ENDPROC")) { next_stmt_ptr = 0; return; }
        if (is_kw_ahead(t, "END")) {
            t += 3; while (*t == ' ') t++;
            if (is_kw_ahead(t, "DEF") || is_kw_ahead(t, "PROC")) { next_stmt_ptr = 0; return; }
        }
    }
}

void eval_str(char *out, int max_n) {
    out[0] = 0;
    while (1) {
        skip_sp();
        char part[256]; part[0] = 0;
        if (*p == 34) {
            p++; int i = 0;
            while (*p && *p != 34 && i < 255) part[i++] = *p++;
            part[i] = 0; if (*p == 34) p++;
        } else if (match_kw("TIME$")) {
uint8_t hh = *(volatile uint8_t *)0xF00944;
uint8_t mm = *(volatile uint8_t *)0xF00945;
uint8_t ss = *(volatile uint8_t *)0xF00946;
out[0] = 48 + (hh / 10); out[1] = 48 + (hh % 10); out[2] = 58;
out[3] = 48 + (mm / 10); out[4] = 48 + (mm % 10); out[5] = 58;
out[6] = 48 + (ss / 10); out[7] = 48 + (ss % 10); out[8] = 0;
return;
}
if (match_kw("DATE$")) {
uint16_t yy = *(volatile uint16_t *)0xF00940;
uint8_t mo = *(volatile uint8_t *)0xF00942;
uint8_t dd = *(volatile uint8_t *)0xF00943;
out[0] = 48 + ((yy / 1000) % 10); out[1] = 48 + ((yy / 100) % 10);
out[2] = 48 + ((yy / 10) % 10); out[3] = 48 + (yy % 10); out[4] = 45;
out[5] = 48 + (mo / 10); out[6] = 48 + (mo % 10); out[7] = 45;
out[8] = 48 + (dd / 10); out[9] = 48 + (dd % 10); out[10] = 0;
return;
}
if (match_kw("INKEY$")) {
            uint8_t k = KEY_IN;
            if (k > 0) { part[0] = (char)k; part[1] = 0; }
        } else if (match_kw("CHR$")) {
            if (*p == '(') p++;
            int32_t v = eval_expr() >> 16; skip_sp(); if (*p == ')') p++;
            part[0] = (char)(v & 0xFF); part[1] = 0;
        } else if (match_kw("STR$")) {
            if (*p == '(') p++;
            int32_t v = eval_expr(); skip_sp(); if (*p == ')') p++;
            int_to_buf(v, part);
        } else if (match_kw("SCREEN$")) {
            if (*p == '(') p++;
            int32_t r = eval_expr() >> 16; skip_sp(); if (*p == ',') p++;
            int32_t c = eval_expr() >> 16; skip_sp(); if (*p == ')') p++;
            char ch = read_screen_rc(r, c);
            if (ch) { part[0] = ch; part[1] = 0; }
        } else if (match_kw("VAL$")) {
            if (*p == '(') p++;
            char sub_e[256]; eval_str(sub_e, 256); skip_sp(); if (*p == ')') p++;
            const char *saved_p = p; p = sub_e; eval_str(part, 256); p = saved_p;
        } else if (up(*p) >= 'A' && up(*p) <= 'Z') {
            char name[16]; int is_s = 0;
            parse_ident(name, &is_s);
            if (is_s) {
                int idx = resolve_svar(name);
                if (*p == '(') {
                    p++; int32_t s1 = eval_expr() >> 16; skip_sp();
                    int32_t s2 = s1;
                    if (match_kw("TO")) s2 = eval_expr() >> 16;
                    skip_sp(); if (*p == ')') p++;
                    int L = slen(svars[idx]);
                    if (s1 < 1) s1 = 1;
                    if (s2 > L) s2 = L;
                    int j = 0;
                    for (int k = s1 - 1; k < s2 && j < 255; k++) part[j++] = svars[idx][k];
                    part[j] = 0;
                } else scpy(part, svars[idx], 256);
            }
        }
        scat(out, part, max_n);
        skip_sp();
        if (*p == '+') p++; else break;
    }
}
int is_str_expr(void) {
    const char *s = p; while (*s == ' ') s++;
    if (*s == 34) return 1;
    if (is_kw_ahead(s, "INKEY$") || is_kw_ahead(s, "CHR$") || is_kw_ahead(s, "STR$") || is_kw_ahead(s, "SCREEN$") || is_kw_ahead(s, "VAL$")) return 1;
    if (up(*s) >= 'A' && up(*s) <= 'Z') {
        while (is_id_char(*s)) s++;
        if (*s == '$') return 1;
    }
    return 0;
}

int32_t eval_factor(void) {
    skip_sp();
    if (*p == '-') { p++; return -eval_factor(); }
    if (*p == '+') { p++; return eval_factor(); }
    if (*p == '(') { p++; int32_t v = eval_expr(); skip_sp(); if (*p == ')') p++; return v; }
    if (match_kw("TIMER")) {
int32_t hh = *(volatile uint8_t *)0xF00944;
int32_t mm = *(volatile uint8_t *)0xF00945;
int32_t ss = *(volatile uint8_t *)0xF00946;
int32_t sub = (int32_t)((*(volatile uint32_t *)0xF00028 % 50) * 1310);
return ((hh * 3600 + mm * 60 + ss) << 16) + sub;
}
if (match_kw("PI"))    return 205887;
    if (match_kw("BIN")) { skip_sp(); int32_t bv = 0; while (*p == '0' || *p == '1') { bv = (bv << 1) | (*p - '0'); p++; } return bv << 16; }
        if (match_kw("SPCOL")) { if (*p==40) p++; int32_t n1 = eval_expr() >> 16; skip_sp(); if (*p==44) p++; int32_t n2 = eval_expr() >> 16; skip_sp(); if (*p==41) p++; if (n1 < 0 || n1 > 63 || n2 < 0 || n2 > 63) return 0; uint32_t a1 = 0xF00500 + (uint32_t)n1 * 8, a2 = 0xF00500 + (uint32_t)n2 * 8; if (!(*(volatile uint8_t *)(a1 + 5) & 1) || !(*(volatile uint8_t *)(a2 + 5) & 1)) return 0; int16_t x1 = *(volatile int16_t *)a1, y1 = *(volatile int16_t *)(a1 + 2), x2 = *(volatile int16_t *)a2, y2 = *(volatile int16_t *)(a2 + 2); return (x1 < x2 + 16 && x1 + 16 > x2 && y1 < y2 + 16 && y1 + 16 > y2) ? FP_ONE : 0; }
    if (match_kw("POINT")) {
        if (*p == '(') p++; int32_t px = eval_expr() >> 16; skip_sp(); if (*p == ',') p++;
        int32_t py = eval_expr() >> 16; skip_sp(); if (*p == ')') p++;
        if (px < 0 || px >= 640 || py < 0 || py >= 480) return 0;
        return (vram[py * 640 + px] != paper) ? FP_ONE : 0;
    }
    if (match_kw("JOY")) {
        if (*p == '(') p++; int32_t port = eval_expr() >> 16; skip_sp(); if (*p == ')') p++;
        return ((int32_t)((port == 2) ? (*(volatile uint16_t *)0xF00932) : (*(volatile uint16_t *)0xF00930))) << 16;
    }
    if (match_kw("ATTR")) {
        if (*p == '(') p++; int32_t r = eval_expr() >> 16; skip_sp(); if (*p == ',') p++;
        int32_t c = eval_expr() >> 16; skip_sp(); if (*p == ')') p++;
        return ((int32_t)read_attr_rc(r, c)) << 16;
    }
    if (match_kw("INSTR")) {
        if (*p == '(') p++; char hay[256], ndl[256];
        eval_str(hay, 256); skip_sp(); if (*p == ',') p++;
        eval_str(ndl, 256); skip_sp(); if (*p == ')') p++;
        int hl = slen(hay), nl = slen(ndl);
        if (nl == 0) return FP_ONE;
        for (int i = 0; i <= hl - nl; i++) {
            int ok = 1;
            for (int j = 0; j < nl; j++) if (hay[i + j] != ndl[j]) { ok = 0; break; }
            if (ok) return ((int32_t)(i + 1)) << 16;
        }
        return 0;
    }
    if (match_kw("FN")) {
        char fname[16]; int is_s = 0;
        if (parse_ident(fname, &is_s)) {
            int32_t arg = 0;
            if (*p == '(') { p++; arg = eval_expr(); skip_sp(); if (*p == ')') p++; }
            for (int i = 0; i < 16; i++) {
                if (def_fns[i].active && seq(def_fns[i].name, fname)) {
                    int pv = resolve_var(def_fns[i].param);
                    int32_t old_v = vars[pv]; vars[pv] = arg;
                    const char *saved_p = p; p = def_fns[i].expr;
                    int32_t res = eval_expr();
                    p = saved_p; vars[pv] = old_v; return res;
                }
            }
        }
        return 0;
    }
    if (match_kw("MOUSEX")) return ((int32_t)MOUSE_X) << 16;
    if (match_kw("MOUSEY")) return ((int32_t)MOUSE_Y) << 16;
    if (match_kw("MOUSEB")) return ((int32_t)MOUSE_BTN) << 16;
    if (match_kw("PEEK"))  { if (*p==40)p++; uint32_t a=(uint32_t)(eval_expr()>>16); skip_sp(); if(*p==41)p++; return ((int32_t)(*(volatile uint8_t *)a))<<16; }
    if (match_kw("DPEEK")) { if (*p==40)p++; uint32_t a=((uint32_t)(eval_expr()>>16)) & ~1UL; skip_sp(); if(*p==41)p++; return ((int32_t)(*(volatile uint16_t *)a))<<16; }
    if (match_kw("LPEEK")) { if (*p==40)p++; uint32_t a=((uint32_t)(eval_expr()>>16)) & ~3UL; skip_sp(); if(*p==41)p++; return ((int32_t)(*(volatile uint32_t *)a))<<16; }
    if (match_kw("RND"))   { int32_t n = 0; if (*p=='('){p++;n=eval_expr();skip_sp();if(*p==')')p++;} return fn_rnd(n); }
    if (match_kw("INT"))   { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); return (v & ~0xFFFF); }
    if (match_kw("ABS"))   { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); return v<0?-v:v; }
    if (match_kw("SGN"))   { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); return v>0?FP_ONE:(v<0?-FP_ONE:0); }
    if (match_kw("SQR"))   { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); return fp_sqr(v); }
    if (match_kw("SIN"))   { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); return fp_sin(v); }
    if (match_kw("COS"))   { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); return fp_cos(v); }
    if (match_kw("TAN"))   { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); return fp_div(fp_sin(v), fp_cos(v)); }
    if (match_kw("ATN")) { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); return fp_atn(v); }
    if (match_kw("ASN")) { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); return fp_asn(v); }
    if (match_kw("ACS")) { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); return fp_acs(v); }
    if (match_kw("EXP")) { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); return fp_exp(v); }
    if (match_kw("LN"))  { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); return fp_ln(v); }
    if (match_kw("LEN"))   { if (*p=='(')p++; char s[256]; eval_str(s,256); skip_sp(); if(*p==')')p++; return slen(s)<<16; }
    if (match_kw("CODE"))  { if (*p=='(')p++; char s[256]; eval_str(s,256); skip_sp(); if(*p==')')p++; return ((uint8_t)s[0])<<16; }
    if (match_kw("VAL"))   { if (*p=='(')p++; char s[256]; eval_str(s,256); skip_sp(); if(*p==')')p++; return buf_to_fp(s); }
    if (up(*p) >= 'A' && up(*p) <= 'Z') {
        char name[16]; int is_s = 0;
        parse_ident(name, &is_s);
        if (*p == '(') {
            int aidx = resolve_arr(name, 0);
            p++; int32_t i1 = eval_expr() >> 16; skip_sp(); int32_t i2 = 0;
            if (*p == 44) { p++; i2 = eval_expr() >> 16; skip_sp(); }
            if (*p == ')') p++;
            if (aidx >= 0 && arrays[aidx].active) {
                if (i1 < 0) i1 = 0; if (i2 < 0) i2 = 0;
                if (arrays[aidx].dims == 1 && i1 >= 0 && i1 < arrays[aidx].d1) return arrays[aidx].ptr[i1];
                if (arrays[aidx].dims == 2 && i1 >= 0 && i1 < arrays[aidx].d1 && i2 >= 0 && i2 < arrays[aidx].d2) return arrays[aidx].ptr[i1 * arrays[aidx].d2 + i2];
            }
            return 0;
        }
        return vars[resolve_var(name)];
    }
    int32_t ip = 0;
    while (*p >= '0' && *p <= '9') { ip = ip * 10 + (*p - '0'); p++; }
    int32_t fp = 0;
    if (*p == '.') {
        p++;
        uint32_t num = 0, den = 1;
        while (*p >= '0' && *p <= '9') {
            if (den < 100000) { num = num * 10 + (*p - '0'); den *= 10; }
            p++;
        }
        fp = (int32_t)((num * 65536UL) / den);
    }
    return (ip << 16) + fp;
}

int32_t eval_pow(void) {
    int32_t v = eval_factor();
    while (1) {
        skip_sp();
        if (*p == '^') {
            p++; int32_t e = eval_factor() >> 16; int32_t res = FP_ONE;
            if (e >= 0) { for (int32_t i = 0; i < e && i < 30; i++) res = fp_mul(res, v); }
            else { for (int32_t i = 0; i < -e && i < 30; i++) res = v ? fp_div(res, v) : 0; }
            v = res;
        } else break;
    }
    return v;
}
int32_t eval_term(void) {
    int32_t v = eval_pow();
    while (1) {
        skip_sp();
        if (*p == '*') { p++; v = fp_mul(v, eval_pow()); }
        else if (*p == '/') { p++; int32_t d = eval_pow(); v = d ? fp_div(v, d) : 0; }
        else if (match_kw("MOD")) { int32_t d = eval_factor() >> 16; v = d ? (((v >> 16) % d) << 16) : 0; }
        else break;
    }
    return v;
}

int32_t eval_expr(void) {
    int32_t v = eval_term();
    while (1) {
        skip_sp();
        if (*p == '+') { p++; v += eval_term(); }
        else if (*p == '-') { p++; v -= eval_term(); }
        else break;
    }
    return v;
}

int eval_cmp(void) {
    skip_sp();
    if (match_kw("NOT")) return !eval_cmp();
    if (is_str_expr()) {
        char a[256], b[256]; eval_str(a, 256); skip_sp();
        int op = 0;
        if (*p == '=') { op = 1; p++; } else if (*p == '<' && *(p+1) == '>') { op = 2; p += 2; }
        eval_str(b, 256);
        int eq = 1; for (int i = 0; a[i] || b[i]; i++) if (a[i] != b[i]) { eq = 0; break; }
        return (op == 2) ? !eq : eq;
    }
    int32_t a = eval_expr(); skip_sp();
    if (*p == '=') { p++; return a == eval_expr(); }
    if (*p == '<' && *(p+1) == '>') { p += 2; return a != eval_expr(); }
    if (*p == '<' && *(p+1) == '=') { p += 2; return a <= eval_expr(); }
    if (*p == '>' && *(p+1) == '=') { p += 2; return a >= eval_expr(); }
    if (*p == '<') { p++; return a < eval_expr(); }
    if (*p == '>') { p++; return a > eval_expr(); }
    return a != 0;
}

int eval_and(void) {
    int r = eval_cmp();
    while (match_kw("AND")) { int r2 = eval_cmp(); r = (r && r2); }
    return r;
}

int eval_cond(void) {
    int r = eval_and();
    while (match_kw("OR")) { int r2 = eval_and(); r = (r || r2); }
    return r;
}

void store_line(uint16_t num, const char *txt);
void exec_line_seq(const char *str);

#endif
