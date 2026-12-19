#ifndef BASIC_H
#define BASIC_H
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

#define TAPE_NAME_PTR (*(volatile uint32_t *)0xF00910)
#define TAPE_BUF_PTR  (*(volatile uint32_t *)0xF00914)
#define TAPE_LEN      (*(volatile uint32_t *)0xF00918)
#define DISK_DEV      (*(volatile uint8_t  *)0xF0091D)
#define NET_HOST_PTR (*(volatile uint32_t *)0xF00920)
#define NET_PORT     (*(volatile uint16_t *)0xF00924)
#define NET_BUF_PTR  (*(volatile uint32_t *)0xF00926)
#define NET_LEN      (*(volatile uint32_t *)0xF0092A)
#define NET_STATUS   (*(volatile uint8_t  *)0xF0092E)
#define NET_CMD      (*(volatile uint8_t  *)0xF0092F)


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
const char *next_stmt_ptr = 0;
const char *p;
int data_line = 0;
const char *data_ptr = 0;
#include "compiler.h"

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
typedef struct { int ret_line; const char *ret_ptr; int param_cnt; int p_vars[4]; int32_t old_vals[4]; } ProcFrame;
DefFn def_fns[16];
ProcDef procs[32];
ProcFrame pstack[16];
int psp = 0, cont_pc = -1;
uint8_t zx_bright = 0, zx_over = 0, zx_flash = 0;

uint8_t read_attr_rc(int32_t row, int32_t col) {
    int cw = (fmode == 3) ? 16 : 8, ch = (fmode == 2) ? 8 : 16;
    int px = col * cw, py = row * ch;
    if (px < 0 || px >= 640 || py < 0 || py >= 480) return 56;
    volatile uint8_t *fb = (volatile uint8_t *)0x120000;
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
    volatile uint8_t *fb = (volatile uint8_t *)0x120000;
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
        } else if (match_kw("INKEY$")) {
            uint8_t k = KEY_IN;
            if (k > 0) { part[0] = (char)k; part[1] = 0; }
        } else if (match_kw("CHR$")) {
            if (*p == '(') p++;
            int32_t v = eval_expr(); skip_sp(); if (*p == ')') p++;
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
                    if (match_kw("TO")) s2 = eval_expr();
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

void parse_filename(char *out, int max_n) {
    skip_sp();
    if (is_str_expr()) { eval_str(out, max_n); return; }
    int i = 0;
    while (*p && *p != ' ' && *p != ':' && i < max_n - 1) out[i++] = *p++;
    out[i] = 0;
}

#define TAPE_STRIPE (*(volatile uint8_t *)0xF00005)
void tape_flash(void) {
    TAPE_STRIPE = 1;
    for (volatile uint32_t d = 0; d < 90000; d++) {}
    TAPE_STRIPE = 2;
    for (volatile uint32_t d = 0; d < 160000; d++) {}
    TAPE_STRIPE = 0;
}

int32_t eval_factor(void) {
    skip_sp();
    if (*p == '-') { p++; return -eval_factor(); }
    if (*p == '+') { p++; return eval_factor(); }
    if (*p == '(') { p++; int32_t v = eval_expr(); skip_sp(); if (*p == ')') p++; return v; }
    if (match_kw("PI"))    return 205887;
    if (match_kw("BIN")) { skip_sp(); int32_t bv = 0; while (*p == '0' || *p == '1') { bv = (bv << 1) | (*p - '0'); p++; } return bv << 16; }
    if (match_kw("POINT")) {
        if (*p == '(') p++; int32_t px = eval_expr() >> 16; skip_sp(); if (*p == ',') p++;
        int32_t py = eval_expr() >> 16; skip_sp(); if (*p == ')') p++;
        if (px < 0 || px >= 640 || py < 0 || py >= 480) return 0;
        return (((volatile uint8_t *)0x120000)[py * 640 + px] != paper) ? FP_ONE : 0;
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
    if (match_kw("DPEEK")) { if (*p==40)p++; uint32_t a=(uint32_t)(eval_expr()>>16); skip_sp(); if(*p==41)p++; return ((int32_t)(*(volatile uint16_t *)a))<<16; }
    if (match_kw("LPEEK")) { if (*p==40)p++; uint32_t a=(uint32_t)(eval_expr()>>16); skip_sp(); if(*p==41)p++; return ((int32_t)(*(volatile uint32_t *)a))<<16; }
    if (match_kw("RND"))   { int32_t n = 0; if (*p=='('){p++;n=eval_expr();skip_sp();if(*p==')')p++;} return fn_rnd(n); }
    if (match_kw("INT"))   { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); if(*p==')')p++; return (v & ~0xFFFF); }
    if (match_kw("ABS"))   { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); if(*p==')')p++; return v<0?-v:v; }
    if (match_kw("SGN"))   { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); if(*p==')')p++; return v>0?FP_ONE:(v<0?-FP_ONE:0); }
    if (match_kw("SQR"))   { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); if(*p==')')p++; return fp_sqr(v); }
    if (match_kw("SIN"))   { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); if(*p==')')p++; return fp_sin(v); }
    if (match_kw("COS"))   { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); if(*p==')')p++; return fp_cos(v); }
    if (match_kw("TAN"))   { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); if(*p==')')p++; return fp_div(fp_sin(v), fp_cos(v)); }
    if (match_kw("ATN")) { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); if(*p==')')p++; return fp_atn(v); }
    if (match_kw("ASN")) { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); if(*p==')')p++; return fp_asn(v); }
    if (match_kw("ACS")) { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); if(*p==')')p++; return fp_acs(v); }
    if (match_kw("EXP")) { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); if(*p==')')p++; return fp_exp(v); }
    if (match_kw("LN"))  { int32_t v = (*p=='(') ? (p++, eval_expr()) : eval_factor(); skip_sp(); if(*p==')')p++; return fp_ln(v); }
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
                if (arrays[aidx].dims == 1 && i1 < arrays[aidx].d1) return arrays[aidx].ptr[i1];
                if (arrays[aidx].dims == 2 && i1 < arrays[aidx].d1 && i2 < arrays[aidx].d2) return arrays[aidx].ptr[i1 * arrays[aidx].d2 + i2];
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

void do_save(uint8_t dev) {
    char name[64]; parse_filename(name, 64);
    if (!name[0]) return;
    char *nbuf = (char *)0x1A0000; char *tbuf = (char *)0x1A0100;
    scpy(nbuf, name, 64);
    int pos = 0;
    for (int i = 0; i < prog_cnt; i++) {
        char num_s[16]; int_to_buf(prog[i].num, num_s);
        for (int j = 0; num_s[j]; j++) tbuf[pos++] = num_s[j];
        tbuf[pos++] = 32;
        for (int j = 0; prog[i].text[j]; j++) tbuf[pos++] = prog[i].text[j];
        tbuf[pos++] = 10;
    }
    tbuf[pos] = 0; DISK_DEV = dev;
    if (dev == 0) tape_flash();
    TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1A0100; TAPE_LEN = pos; tape_exec(1);
}

void do_load(uint8_t dev) {
    char name[64]; parse_filename(name, 64);
    if (!name[0]) return;
    char *nbuf = (char *)0x1A0000; char *tbuf = (char *)0x1A0100;
    scpy(nbuf, name, 64); DISK_DEV = dev;
    if (dev == 1 && (SD_CTRL & 2)) {
        TAPE_LEN = fat16_load_file(name, (uint8_t *)tbuf, 65000);
        if (TAPE_LEN != 0xFFFFFFFF) tbuf[TAPE_LEN] = 0;
    } else {
        if (dev == 0) tape_flash();
        TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1A0100; tape_exec(2);
    }
    if (TAPE_LEN != 0xFFFFFFFF) {
        prog_cnt = 0; reset_vars();
        char *s = tbuf;
        while (*s) {
            while (*s == 32 || *s == 13 || *s == 10) s++;
            if (!*s) break;
            uint16_t num = 0;
            while (*s >= 48 && *s <= 57) { num = num * 10 + (*s - 48); s++; }
            while (*s == 32) s++;
            char ltxt[128]; int li = 0;
            while (*s && *s != 10 && *s != 13) { if (li < 127) ltxt[li++] = *s; s++; }
            ltxt[li] = 0;
            if (num > 0) store_line(num, ltxt);
        }
    } else print(dev ? "Disk file not found\n" : "Tape loading error\n");
}

const uint16_t ay_notes[12] = { 424, 400, 378, 357, 337, 318, 300, 283, 267, 252, 238, 225 };
const uint16_t beep_notes[12] = { 84, 80, 75, 71, 67, 63, 60, 56, 53, 50, 48, 45 };

uint16_t calc_div(const uint16_t *tbl, int32_t note) {
    int32_t oct = 0;
    while (note < 0) { note += 12; oct--; }
    while (note >= 12) { note -= 12; oct++; }
    uint32_t d = tbl[note];
    if (oct > 0) d >>= oct;
    else if (oct < 0) d <<= (-oct);
    return d ? (uint16_t)d : 1;
}

void zx128_play(const char *s0, const char *s1, const char *s2) {
    const char *ptr[3] = { s0, s1, s2 };
    int oct[3] = { 4, 4, 4 }, vol[3] = { 12, 12, 12 }, env_on[3] = { 0, 0, 0 }, def_len[3] = { 4, 4, 4 }, rem_frames[3] = { 0, 0, 0 }, tempo = 120;
    *(volatile uint8_t *)0xF00717 = 0x38;
    while (1) {
        if (KEY_IN == 27) break;
        int any_active = 0;
        for (int ch = 0; ch < 3; ch++) {
            if (rem_frames[ch] > 0) { rem_frames[ch]--; any_active = 1; continue; }
            const char *c = ptr[ch];
            if (!c) { *(volatile uint8_t *)(0xF00718 + ch) = 0; continue; }
            while (*c) {
                while (*c == ' ') c++;
                if (!*c) break;
                char u = up(*c);
                if (u == 'T') { c++; int t = 0; while (*c >= '0' && *c <= '9') { t = t * 10 + (*c - '0'); c++; } if (t >= 30 && t <= 300) tempo = t; }
                else if (u == 'O') { c++; if (*c >= '1' && *c <= '7') { oct[ch] = *c - '0'; c++; } }
                else if (u == '>') { c++; if (oct[ch] < 7) oct[ch]++; }
                else if (u == '<') { c++; if (oct[ch] > 1) oct[ch]--; }
                else if (u == 'V') { c++; int v = 0; while (*c >= '0' && *c <= '9') { v = v * 10 + (*c - '0'); c++; } vol[ch] = (v > 15) ? 15 : v; env_on[ch] = 0; }
                else if (u == 'U') { c++; env_on[ch] = 1; }
                else if (u == 'W') { c++; int w = 0; while (*c >= '0' && *c <= '9') { w = w * 10 + (*c - '0'); c++; } *(volatile uint8_t *)0xF0071D = (uint8_t)(w & 15); }
                else {
                    int dur = 0; while (*c >= '0' && *c <= '9') { dur = dur * 10 + (*c - '0'); c++; }
                    while (*c == ' ') c++; if (!*c) break;
                    u = up(*c); c++;
                    int semi = (u=='C')?0:(u=='D')?2:(u=='E')?4:(u=='F')?5:(u=='G')?7:(u=='A')?9:(u=='B'||u=='H')?11:(u=='&'||u=='R'||u=='P')?-2:-1;
                    if (semi == -1) continue;
                    if (semi >= 0) { if (*c=='#'||*c=='+') { semi++; c++; } else if (*c=='$'||*c=='-') { semi--; c++; } }
                    if (dur == 0 && *c >= '1' && *c <= '9') { const int map128[10] = {4,16,12,8,6,4,3,2,1,1}; dur = map128[*c - '0']; c++; }
                    if (dur == 0) dur = def_len[ch];
                    int frames = (240 * 60) / (tempo * dur);
                    if (*c == '.') { frames += (frames >> 1); c++; }
                    if (frames < 1) frames = 1;
                    if (semi >= 0) {
                        uint16_t div = calc_div(ay_notes, (oct[ch] - 4) * 12 + semi);
                        *(volatile uint8_t *)(0xF00710 + ch * 2) = (uint8_t)(div & 0xFF);
                        *(volatile uint8_t *)(0xF00711 + ch * 2) = (uint8_t)((div >> 8) & 0x0F);
                        *(volatile uint8_t *)(0xF00718 + ch) = env_on[ch] ? 0x10 : (uint8_t)vol[ch];
                    } else *(volatile uint8_t *)(0xF00718 + ch) = 0;
                    rem_frames[ch] = frames - 1; any_active = 1; break;
                }
            }
            ptr[ch] = (*c) ? c : 0;
        }
        if (!any_active) break;
        uint32_t ft = *(volatile uint32_t *)0xF00008;
        while (*(volatile uint32_t *)0xF00008 == ft) { if (KEY_IN == 27) break; }
    }
    for (int ch = 0; ch < 3; ch++) *(volatile uint8_t *)(0xF00718 + ch) = 0;
}

void snd_stop_all(void) {
    *(volatile uint16_t *)0xF00700 = 0;
    *(volatile uint16_t *)0xF00702 = 0;
    for (int c = 0; c < 2; c++) {
        *(volatile uint8_t *)(0xF00717 + c * 16) = 0x3F;
        for (int v = 0; v < 3; v++) *(volatile uint8_t *)(0xF00718 + c * 16 + v) = 0;
    }
    for (int ch = 0; ch < 8; ch++) *(volatile uint8_t *)(0xF0080B + ch * 16) = 0;
}


int advance_data(void) {
    while (data_line < prog_cnt) {
        if (!data_ptr) {
            const char *s = prog[data_line].text;
            while (*s == ' ') s++;
            if (is_kw_ahead(s, "DATA")) {
                data_ptr = s + 4;
            } else {
                data_line++;
                continue;
            }
        }
        while (*data_ptr == ' ' || *data_ptr == ',') data_ptr++;
        if (*data_ptr == 0 || *data_ptr == ':') {
            data_line++;
            data_ptr = 0;
            continue;
        }
        return 1;
    }
    return 0;
}

void read_line_kbd(char *buf, int max_n) {
    int len = 0;
    while (1) {
        uint8_t k = 0;
        while (!(k = KEY_IN)) {}
        if (k == 27) { buf[0] = 0; run_pc = prog_cnt; next_stmt_ptr = 0; return; }
        if (k == 13) { print("\n"); break; }
        if (k == 8 && len > 0) {
            len--;
            int cw = (fmode == 3) ? 16 : 8;
            if (cx >= cw) cx -= cw;
            print(" ");
            if (cx >= cw) cx -= cw;
        } else if (k >= 32 && len < max_n - 1) {
            buf[len++] = (char)k;
            char tmp[2] = { (char)k, 0 };
            print(tmp);
        }
    }
    buf[len] = 0;
}


int find_target_line(void) {
    skip_sp();
    if (*p >= '0' && *p <= '9') {
        int32_t target = eval_expr() >> 16;
        for (int i = 0; i < prog_cnt; i++) if (prog[i].num >= target) return i;
        return prog_cnt;
    }
    char lbl[16]; int is_s = 0;
    if (parse_ident(lbl, &is_s) && !is_s) {
        int L = slen(lbl);
        for (int i = 0; i < prog_cnt; i++) {
            const char *s = prog[i].text;
            while (*s == ' ') s++;
            int ok = 1;
            for (int k = 0; k < L; k++) if (up(s[k]) != lbl[k]) { ok = 0; break; }
            if (ok && s[L] == ':') return i;
        }
    }
    return prog_cnt;
}

void skip_to_else_or_endif(int stop_at_else) {
    int depth = 1;
    while (run_pc >= 0 && run_pc < prog_cnt) {
        const char *s = prog[run_pc++].text;
        while (*s == ' ') s++;
        if (is_kw_ahead(s, "IF")) {
            const char *t = s + 2; int in_q = 0;
            while (*t) {
                if (*t == 34) in_q = !in_q;
                if (!in_q && is_kw_ahead(t, "THEN")) break;
                t++;
            }
            if (!in_q && is_kw_ahead(t, "THEN")) { t += 4; while (*t == ' ') t++; if (*t == 0) depth++; }
        } else if (is_kw_ahead(s, "ENDIF")) {
            depth--; if (depth == 0) { next_stmt_ptr = 0; return; }
        } else if (stop_at_else && depth == 1 && is_kw_ahead(s, "ELSE")) {
            next_stmt_ptr = 0; return;
        }
    }
}

void skip_to_endwhile(void) {
    int depth = 1;
    while (run_pc >= 0 && run_pc < prog_cnt) {
        const char *s = prog[run_pc++].text;
        if (is_kw_ahead(s, "WHILE")) depth++;
        else if (is_kw_ahead(s, "ENDWHILE")) { depth--; if (depth == 0) { next_stmt_ptr = 0; return; } }
    }
}

/* ⮪ 뢮  ⥪⮢ 䠩  ᪥ A: (FOPEN / FPRINT / FCLOSE) */
#define f_out_name ((char *)0x1AF000)
#define f_out_len (*(volatile uint32_t *)0x1AF040)
#define f_out_open (*(volatile int *)0x1AF044)
#define FILE_OUT_BUF ((char *)0x1B0000)

static void f_putc(char c) {
    if (f_out_open && f_out_len < 65000) FILE_OUT_BUF[f_out_len++] = c;
}
void f_puts(const char *s) {
    while (*s) f_putc(*s++);
}
void f_put_fp(int32_t v) {
    if (v < 0) { f_putc('-'); v = -v; }
    int32_t ip = v >> 16;
    uint32_t frac = (uint32_t)(v & 0xFFFF);
    char tmp[16]; int i = 0;
    if (ip == 0) f_putc('0');
    else { while (ip > 0) { tmp[i++] = '0' + (ip % 10); ip /= 10; } while (i > 0) f_putc(tmp[--i]); }
    if (frac > 0) {
        uint32_t dec = (frac * 10000UL + 32768UL) >> 16;
        if (dec >= 10000) dec = 9999;
        if (dec > 0) {
            f_putc('.');
            f_putc('0' + (dec / 1000) % 10);
            f_putc('0' + (dec / 100) % 10);
            f_putc('0' + (dec / 10) % 10);
            f_putc('0' + dec % 10);
        }
    }
}

void exec_stmt(const char *str) {
    p = str; skip_sp();
    if (!*p || match_kw("REM")) { next_stmt_ptr = 0; return; }

    if (match_kw("CLS")) cls();
    else if (match_kw("DATA")) {
        while (*p) p++;
    }
    else if (match_kw("RESTORE")) {
        skip_sp();
        data_ptr = 0;
        if (*p >= '0' && *p <= '9') {
            int32_t target = eval_expr() >> 16;
            data_line = prog_cnt;
            for (int i = 0; i < prog_cnt; i++) if (prog[i].num >= target) { data_line = i; break; }
        } else {
            data_line = 0;
        }
    }
    else if (match_kw("READ")) {
        while (1) {
            char name[16]; int is_s = 0;
            if (!parse_ident(name, &is_s)) break;
            if (!advance_data()) { print("Out of DATA\n"); run_pc = prog_cnt; next_stmt_ptr = 0; return; }
            const char *saved_p = p;
            p = data_ptr;
            if (is_s) {
                int idx = resolve_svar(name);
                eval_str(svars[idx], 256);
            } else {
                int v = resolve_var(name);
                vars[v] = eval_expr();
            }
            data_ptr = p;
            p = saved_p;
            skip_sp();
            if (*p == ',') p++; else break;
        }
    }
    else if (match_kw("INPUT")) {
        while (1) {
            skip_sp();
            if (is_str_expr() && *p == 34) {
                char prompt[128]; eval_str(prompt, 128);
                print(prompt);
                skip_sp();
                if (*p == ';' || *p == ',') p++;
            }
            char name[16]; int is_s = 0;
            if (!parse_ident(name, &is_s)) break;
            char inbuf[256];
            read_line_kbd(inbuf, 256);
            if (is_s) {
                int idx = resolve_svar(name);
                scpy(svars[idx], inbuf, 256);
            } else {
                int v = resolve_var(name);
                vars[v] = buf_to_int(inbuf);
            }
            skip_sp();
            if (*p == ',') p++; else break;
        }
    }

    else if (match_kw("STOP")) { cont_pc = run_pc; run_pc = prog_cnt; next_stmt_ptr = 0; }
    else if (match_kw("PAUSE")) {
        int32_t frames = eval_expr() >> 16;
        if (frames <= 0) { while (!KEY_IN) {} }
        else { for (int32_t f = 0; f < frames; f++) { for (volatile uint32_t d = 0; d < 8500; d++) {} } }
    }
    else if (match_kw("FONT")) {
        int32_t m = eval_expr() >> 16;
        if (m >= 1 && m <= 3) { fmode = m; cls(); }
    }
    else if (match_kw("BORDER")) BORDER_COLOR = (eval_expr() >> 16) & 15;
    else if (match_kw("INK"))    ink = (eval_expr() >> 16) & 255;
    else if (match_kw("PAPER"))  paper = (eval_expr() >> 16) & 255;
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
        int32_t y1 = (eval_expr() + 32768) >> 16; skip_sp(); if (*p == 44) p++;
        int32_t x2 = (eval_expr() + 32768) >> 16; skip_sp(); if (*p == 44) p++;
        int32_t y2 = (eval_expr() + 32768) >> 16; draw_line(x1, y1, x2, y2, ink);
    }
    else if (match_kw("CIRCLE")) {
        int32_t x = (eval_expr() + 32768) >> 16; skip_sp(); if (*p == 44) p++;
        int32_t y = (eval_expr() + 32768) >> 16; skip_sp(); if (*p == 44) p++;
        int32_t r = (eval_expr() + 32768) >> 16; draw_circle(x, y, r, ink);
    }
    else if (match_kw("SPRITE")) {
        int32_t n = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        int32_t x = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        int32_t y = eval_expr() >> 16; skip_sp();
        int32_t pat = -1;
        if (*p == 44) { p++; pat = eval_expr(); }
        spr_set(n, x, y, pat);
    }
    else if (match_kw("SPRATTR")) {
        int32_t n = eval_expr(); skip_sp(); if (*p == 44) p++;
        int32_t fl = eval_expr();
        spr_attr(n, fl & 0xFF);
    }
    else if (match_kw("SPRCLR")) spr_clear_all();
    else if (match_kw("BEEP")) {
        int32_t dur = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        int32_t pitch = eval_expr() >> 16;
        if (dur > 0) {
            *(volatile uint16_t *)0xF00700 = calc_div(beep_notes, pitch);
            *(volatile uint16_t *)0xF00702 = (uint16_t)dur;
            for (int32_t f = 0; f < dur; f++) { for (volatile uint32_t d = 0; d < 8500; d++) {} }
            *(volatile uint16_t *)0xF00700 = 0;
        }
    }
    else if (match_kw("SOUND")) {
        int32_t chip = (eval_expr() >> 16) & 1; skip_sp(); if (*p == 44) p++;
        int32_t reg = (eval_expr() >> 16) & 15; skip_sp(); if (*p == 44) p++;
        int32_t val = (eval_expr() >> 16) & 255;
        *(volatile uint8_t *)(0xF00710 + chip * 16 + reg) = (uint8_t)val;
    }
    else if (match_kw("PLAY")) {
        if (is_str_expr()) {
            char m0[256], m1[256], m2[256]; m0[0] = 0; m1[0] = 0; m2[0] = 0;
            eval_str(m0, 256); skip_sp(); if (*p == ',') { p++; eval_str(m1, 256); skip_sp(); } if (*p == ',') { p++; eval_str(m2, 256); skip_sp(); }
            zx128_play(m0[0] ? m0 : 0, m1[0] ? m1 : 0, m2[0] ? m2 : 0);
            return;
        }
        int32_t chip = eval_expr() & 1; skip_sp(); if (*p == 44) p++;
        int32_t ch = eval_expr(); skip_sp(); if (*p == 44) p++;
        int32_t note = eval_expr(); skip_sp();
        int32_t vol = 15;
        if (*p == 44) { p++; vol = eval_expr() & 15; }
        if (ch >= 0 && ch <= 2) {
            uint32_t base = 0xF00710 + chip * 16;
            uint16_t div = calc_div(ay_notes, note);
            *(volatile uint8_t *)(base + ch * 2) = div & 0xFF;
            *(volatile uint8_t *)(base + ch * 2 + 1) = (div >> 8) & 15;
            uint8_t mix = *(volatile uint8_t *)(base + 7);
            if (mix == 0) mix = 0x3F;
            if (vol > 0) mix &= ~(1 << ch); else mix |= (1 << ch);
            *(volatile uint8_t *)(base + 7) = mix;
            *(volatile uint8_t *)(base + 8 + ch) = (uint8_t)vol;
        }
    }
    else if (match_kw("SAMPLE")) {
        int32_t ch = eval_expr(); skip_sp(); if (*p == 44) p++;
        uint32_t addr = (uint32_t)(eval_expr() >> 16); skip_sp(); if (*p == 44) p++;
        uint32_t len = eval_expr(); skip_sp(); if (*p == 44) p++;
        uint32_t rate = eval_expr(); skip_sp(); if (*p == 44) p++;
        int32_t vol = eval_expr(); skip_sp();
        int32_t loop = 0;
        if (*p == 44) { p++; loop = eval_expr(); }
        if (ch >= 0 && ch < 8) {
            uint32_t b = 0xF00800 + ch * 16;
            *(volatile uint8_t *)(b + 11) = 0;
            *(volatile uint32_t *)b = addr;
            *(volatile uint32_t *)(b + 4) = len;
            *(volatile uint16_t *)(b + 8) = (uint16_t)((rate * 256) / 44100);
            *(volatile uint8_t *)(b + 10) = (uint8_t)(vol & 0x7F);
            *(volatile uint8_t *)(b + 11) = loop ? 3 : 1;
        }
    }
    else if (match_kw("SMPSTOP")) {
        int32_t ch = eval_expr();
        if (ch < 0) snd_stop_all();
        else if (ch < 8) *(volatile uint8_t *)(0xF0080B + ch * 16) = 0;
    }
    else if (match_kw("BLOAD")) {
        char name[64]; parse_filename(name, 64); skip_sp(); if (*p == 44) p++;
        uint32_t addr = (uint32_t)(eval_expr() >> 16);
        if (name[0] && addr >= 0x100000 && addr < 0x500000 && !(addr >= 0x1F8000 && addr < 0x200000)) {
            scpy((char *)0x1A0000, name, 64); DISK_DEV = 1;
            TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = addr; tape_exec(2);
        }
    }

    else if (match_kw("BOX")) {
        int32_t x1 = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        int32_t y1 = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        int32_t x2 = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        int32_t y2 = eval_expr() >> 16; draw_box(x1, y1, x2, y2, ink);
    }
    else if (match_kw("POKE")) {
        uint32_t a = eval_expr(); skip_sp(); if (*p == 44) p++;
        uint8_t v = eval_expr() & 0xFF; *(volatile uint8_t *)a = v;
    }
    else if (match_kw("DPOKE")) {
        uint32_t a = eval_expr(); skip_sp(); if (*p == 44) p++;
        uint16_t v = eval_expr() & 0xFFFF; *(volatile uint16_t *)a = v;
    }
    else if (match_kw("LPOKE")) {
        uint32_t a = ((uint32_t)eval_expr() >> 16) & ~1UL; skip_sp(); if (*p == 44) p++;
        uint32_t v = (uint32_t)eval_expr() >> 16; if (a >= 0x100000) *(volatile uint32_t *)a = v;
    }
    else if (match_kw("CALL")) {
        uint32_t a = ((uint32_t)eval_expr() >> 16) & ~1UL;
        if (a) ((void (*)(void))a)();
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
        } else {
            win_x = 0; win_y = 0; win_w = 640; win_h = 480; cx = 0; cy = 0;
        }
    }
    else if (match_kw("DIM")) {
        char name[16]; int is_s = 0;
        if (parse_ident(name, &is_s) && !is_s) {
            int idx = resolve_arr(name, 1);
            if (*p == '(') p++;
            int32_t d1 = (eval_expr() >> 16) + 1; skip_sp(); int32_t d2 = 1; int dims = 1;
            if (*p == 44) { p++; d2 = (eval_expr() >> 16) + 1; dims = 2; skip_sp(); }
            if (*p == ')') p++;
            int32_t total = d1 * d2;
            if (idx >= 0 && total > 0 && (uint32_t)(array_heap + total) < 0x1A0000) {
                arrays[idx].active = 1; arrays[idx].dims = dims; arrays[idx].d1 = d1; arrays[idx].d2 = d2;
                arrays[idx].ptr = array_heap; memset(array_heap, 0, total * 4); array_heap += total;
            }
        }
    }
    else if (match_kw("FOPEN")) {
        f_out_name[0] = 0; f_out_len = 0; skip_sp();
        if (*p == 34) eval_str(f_out_name, 64);
        else { int i = 0; while (*p && *p != ' ' && *p != ':' && i < 60) f_out_name[i++] = *p++; f_out_name[i] = 0; }
        if (!f_out_name[0]) scpy(f_out_name, "OUT.TXT", 16);
        f_out_open = 1;
    }
    else if (match_kw("FPRINT")) {
        int nl = 1;
        while (*p) {
            skip_sp(); if (!*p) break;
            if (is_str_expr()) { char sbuf[256]; eval_str(sbuf, 256); f_puts(sbuf); }
            else f_put_fp(eval_expr());
            skip_sp();
            if (*p == ';') { p++; nl = 0; }
            else if (*p == ',') { p++; f_puts("  "); nl = 0; }
            else { nl = 1; break; }
        }
        if (nl) f_putc('\n');
    }
    else if (match_kw("FCLOSE")) {
        if (f_out_open) {
            FILE_OUT_BUF[f_out_len] = 0;
            scpy((char *)0x1A0000, f_out_name, 64);
            DISK_DEV = 1; TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1B0000; TAPE_LEN = f_out_len; tape_exec(1);
            f_out_open = 0;
        }
    }
    else if (match_kw("COMPILE")) { char fn[64]; fn[0]=0; skip_sp(); if (*p==34) eval_str(fn,64); else { int i=0; while(*p&&*p!=' '&&*p!=':'&&i<60) fn[i++]=*p++; fn[i]=0; } compile_basic_to_bin(fn[0]?fn:"OUT.BIN"); }
    else if (match_kw("SAVE"))  do_save(0);
    else if (match_kw("LOAD"))  do_load(0);
    else if (match_kw("DSAVE")) do_save(1);
    else if (match_kw("DLOAD")) do_load(1);
    else if (match_kw("ERA") || match_kw("DEL")) {
        char name[64]; parse_filename(name, 64);
        if (name[0]) { scpy((char *)0x1A0000, name, 64); DISK_DEV = 1; TAPE_NAME_PTR = 0x1A0000; tape_exec(4); }
    }
    else if (match_kw("TYPE")) {
        char name[64]; parse_filename(name, 64);
        if (name[0]) {
            scpy((char *)0x1A0000, name, 64); DISK_DEV = 1; TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1A0100; tape_exec(2);
            if (TAPE_LEN != 0xFFFFFFFF) { ((char *)0x1A0100)[TAPE_LEN < 65000 ? TAPE_LEN : 65000] = 0; cls(); print((char *)0x1A0100); print("\nPress any key..."); while (!KEY_IN) {} }
            else print("Disk file not found\n");
        }
    }
    else if (match_kw("DIR")) {
        fat16_list_dir((char *)0x1A0100, 65000);
        cls(); print("=== ALT-DOS 68 [DISK A:] ===\n"); print((char *)0x1A0100);
        print("\nPress any key..."); while (!KEY_IN) {}
    }
    else if (match_kw("MENU")) show_boot_menu();
    else if (match_kw("MODERN")) { run_modern_basic(); fmode = 3; ink = 0; paper = 7; cls(); }
    else if (match_kw("OBNAV") || match_kw("NAV") || match_kw("OB") || match_kw("BORONUL") || match_kw("BRN")) run_boronul();
    else if (match_kw("MESH")) run_meshtastic();
    else if (match_kw("IRC")) run_irc();
    else if (match_kw("KOLOBOK") || match_kw("GAME")) { run_disk_bin("KOLOBOK.BIN"); cls(); }
    else if (match_kw("MARIO") || match_kw("SMB")) { run_disk_bin("MARIO.BIN"); cls(); }
    else if (match_kw("PAINT") || match_kw("ART")) {
        char fn[64]; fn[0] = 0;
        skip_sp();
        if (*p == 34) eval_str(fn, 64);
        else { int i = 0; while (*p && *p != ' ' && *p != ':' && i < 63) fn[i++] = *p++; fn[i] = 0; }
        run_paint(fn[0] ? fn : 0);
        cls();
    }

    else if (match_kw("CAT")) {
        DISK_DEV = 0; TAPE_BUF_PTR = 0x1A0100; tape_exec(3);
        cls(); print("=== VIRTUAL TAPE [T:] ===\n"); print((char *)0x1A0100);
        print("\nPress any key..."); while (!KEY_IN) {}
    }
    else if (match_kw("PING")) {
        char host[128]; host[0] = 0;
        skip_sp();
        if (*p == 34) {
            eval_str(host, 128);
        } else {
            int i = 0;
            while (*p && *p != ' ' && *p != ':' && i < 127) host[i++] = *p++;
            host[i] = 0;
        }
        if (!host[0]) { print("Usage: PING \"host\"\n"); return; }
        char *hbuf = (char *)0x1A0000;
        scpy(hbuf, host, 128);
        print("Pinging "); print(host); print("...\n");
        for (int i = 0; i < 4; i++) {
            if (KEY_IN == 27) { cont_pc = run_pc; print("BREAK\n"); break; }
            NET_HOST_PTR = 0x1A0000;
            net_exec(1);
            if (NET_STATUS == 1) {
                print("Reply from "); print(host);
                print(": time="); print_int(NET_LEN); print("ms\n");
            } else {
                print("Request timed out.\n");
            }
            for (volatile uint32_t d = 0; d < 40000; d++) {}
        }
    }
    else if (match_kw("NSLOOKUP")) {
        char host[128]; host[0] = 0;
        skip_sp();
        if (*p == 34) {
            eval_str(host, 128);
        } else {
            int i = 0;
            while (*p && *p != ' ' && *p != ':' && i < 127) host[i++] = *p++;
            host[i] = 0;
        }
        if (!host[0]) { print("Usage: NSLOOKUP host\n"); return; }
        scpy((char *)0x1A0000, host, 128);
        NET_HOST_PTR = 0x1A0000;
        NET_BUF_PTR  = 0x1A0100;
        net_exec(6);
        if (NET_STATUS == 1) {
            print("Name:    "); print(host); print("\n");
            print("Address: "); print((char *)0x1A0100);
        } else {
            print("*** Can't find "); print(host); print(": Non-existent domain\n");
        }
    }
    else if (match_kw("ARP")) {
        NET_BUF_PTR = 0x1A0100;
        net_exec(7);
        if (NET_STATUS == 1) {
            print("=== ARP / NEIGHBOR TABLE ===\n");
            print((char *)0x1A0100);
        } else {
            print("ARP read error\n");
        }
    }
    else if (match_kw("VIEW")) {
        char fn[64]; fn[0] = 0;
        skip_sp();
        if (*p == 34) eval_str(fn, 64);
        else { int i = 0; while (*p && *p != ' ' && *p != ':' && i < 63) fn[i++] = *p++; fn[i] = 0; }
        if (!fn[0]) { print("Usage: VIEW filename\n"); return; }
        view_image_file(fn, 1);
        cls();
    }
    else if (match_kw("MOUSE")) { int32_t v = eval_expr() >> 16; mouse_show(v != 0); }
    else if (match_kw("HELP")) print("ALT-DOS 68: DSAVE, DLOAD, DIR, ERA, TYPE | TAPE: SAVE, LOAD, CAT | BASIC: LONG VARS, DIM, RND, INKEY$\n");
    else if (match_kw("LIST")) {
        for (int i = 0; i < prog_cnt; i++) { print_int(prog[i].num); print(" "); print(prog[i].text); print("\n"); }
    }
    else if (match_kw("RUN")) { win_x = 0; win_y = 0; win_w = 640; win_h = 480;
        reset_vars(); scan_procs(); spr_clear_all(); snd_stop_all(); fsp = 0; gsp = 0; lsp = 0; psp = 0; run_pc = 0;
        while (run_pc >= 0 && run_pc < prog_cnt) {
            int cur = run_pc++; exec_line_seq(prog[cur].text);
            if (KEY_IN == 27) { cont_pc = run_pc; print("BREAK\n"); break; }
        }
        run_pc = -1;
    }
    else if (match_kw("NEW")) { prog_cnt = 0; reset_vars(); memset(def_fns, 0, sizeof(def_fns)); fsp = 0; gsp = 0; lsp = 0; psp = 0; cont_pc = -1; cls(); }
    else if (match_kw("CLEAR")) { skip_sp(); if (*p && *p != ':') (void)eval_expr(); reset_vars(); spr_clear_all(); snd_stop_all(); fsp = 0; gsp = 0; lsp = 0; psp = 0; }
    else if (match_kw("CONTINUE") || match_kw("CONT")) { if (cont_pc >= 0 && cont_pc < prog_cnt) { run_pc = cont_pc; next_stmt_ptr = 0; return; } else print("No program to continue\n"); }
    else if (match_kw("BRIGHT")) { zx_bright = (eval_expr() != 0) ? 1 : 0; if (zx_bright) { ink |= 8; paper |= 8; } else { ink &= 7; paper &= 7; } }
    else if (match_kw("INVERSE")) { if (eval_expr() != 0) { uint8_t t = ink; ink = paper; paper = t; } }
    else if (match_kw("OVER"))  { zx_over  = (eval_expr() != 0) ? 1 : 0; }
    else if (match_kw("FLASH")) { zx_flash = (eval_expr() != 0) ? 1 : 0; }
    else if (match_kw("RANDOMIZE") || match_kw("RAND")) { skip_sp(); int32_t sd = (*p && *p != ':') ? (eval_expr() >> 16) : 0; if (!sd) sd = (int32_t)(*(volatile uint32_t *)0xF00008); fn_rnd(-(sd < 0 ? -sd : (sd ? sd : 1))); }
    else if (match_kw("PLAY")) {
        char m0[256], m1[256], m2[256]; m0[0] = 0; m1[0] = 0; m2[0] = 0;
        eval_str(m0, 256); skip_sp(); if (*p == ',') { p++; eval_str(m1, 256); skip_sp(); } if (*p == ',') { p++; eval_str(m2, 256); skip_sp(); }
        zx128_play(m0[0] ? m0 : 0, m1[0] ? m1 : 0, m2[0] ? m2 : 0);
    }
    else if (match_kw("ENDPROC")) {
        if (psp > 0) { psp--; for (int k = 0; k < pstack[psp].param_cnt; k++) vars[pstack[psp].p_vars[k]] = pstack[psp].old_vals[k]; run_pc = pstack[psp].ret_line; next_stmt_ptr = pstack[psp].ret_ptr; return; }
    }
    else if (match_kw("DEF")) {
        if (match_kw("PROC")) { skip_to_enddef(); return; }
        if (match_kw("FN")) {
            char fname[16], pname[16]; int is_s = 0;
            if (parse_ident(fname, &is_s)) {
                pname[0] = 0; if (*p == '(') { p++; parse_ident(pname, &is_s); skip_sp(); if (*p == ')') p++; }
                skip_sp(); if (*p == '=') p++; skip_sp(); int slot = -1;
                for (int i = 0; i < 16; i++) if (def_fns[i].active && seq(def_fns[i].name, fname)) { slot = i; break; }
                if (slot < 0) for (int i = 0; i < 16; i++) if (!def_fns[i].active) { slot = i; break; }
                if (slot >= 0) { def_fns[slot].active = 1; scpy(def_fns[slot].name, fname, 16); scpy(def_fns[slot].param, pname, 16); scpy(def_fns[slot].expr, p, 96); }
            }
        }
        while (*p) p++;
    }
    else if (match_kw("ON")) {
        int32_t idx = eval_expr() >> 16; int is_sub = 0;
        if (match_kw("GOTO") || (match_kw("GO") && match_kw("TO"))) is_sub = 0;
        else if (match_kw("GOSUB") || (match_kw("GO") && match_kw("SUB"))) is_sub = 1;
        else { while (*p) p++; return; }
        int cur = 1;
        while (*p && *p != ':') {
            skip_sp();
            if (cur == idx) { if (is_sub && gsp < 32) { gstack[gsp].line_idx = run_pc; gstack[gsp].resume_ptr = next_stmt_ptr; gsp++; } run_pc = find_target_line(); next_stmt_ptr = 0; return; }
            (void)eval_expr(); skip_sp(); if (*p == ',') { p++; cur++; } else break;
        }
    }
    else if (match_kw("MERGE") || match_kw("DMERGE")) {
        uint8_t dev = (*(p - 6) == 'D' || *(p - 6) == 'd') ? 1 : 0; char name[64]; parse_filename(name, 64);
        if (name[0]) {
            char *nbuf = (char *)0x1A0000, *tbuf = (char *)0x1A0100; scpy(nbuf, name, 64); DISK_DEV = dev; if (dev == 0) tape_flash();
            TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1A0100; tape_exec(2);
            if (TAPE_LEN != 0xFFFFFFFF) {
                tbuf[TAPE_LEN < 65000 ? TAPE_LEN : 65000] = 0; char *s2 = tbuf;
                while (*s2) {
                    while (*s2 == 32 || *s2 == 13 || *s2 == 10) s2++; if (!*s2) break;
                    uint16_t num = 0; while (*s2 >= 48 && *s2 <= 57) { num = num * 10 + (*s2 - 48); s2++; } while (*s2 == 32) s2++;
                    char ltxt[128]; int li = 0; while (*s2 && *s2 != 10 && *s2 != 13) { if (li < 127) ltxt[li++] = *s2; s2++; } ltxt[li] = 0;
                    if (num > 0) store_line(num, ltxt);
                }
            } else print(dev ? "Disk file not found\n" : "Tape merge error\n");
        }
    }
    else if (match_kw("VERIFY") || match_kw("DVERIFY")) {
        uint8_t dev = (*(p - 7) == 'D' || *(p - 7) == 'd') ? 1 : 0; char name[64]; parse_filename(name, 64);
        if (name[0]) { scpy((char *)0x1A0000, name, 64); DISK_DEV = dev; if (dev == 0) tape_flash(); TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1A0100; tape_exec(2); print((TAPE_LEN != 0xFFFFFFFF) ? "OK\n" : "Verify error\n"); }
    }
    else if (match_kw("SWAP")) {
        char n1[16], n2[16]; int s1 = 0, s2 = 0;
        if (parse_ident(n1, &s1) && *p == ',') {
            p++;
            if (parse_ident(n2, &s2) && s1 == s2) {
                if (s1) { int i1 = resolve_svar(n1), i2 = resolve_svar(n2); char tmp[256]; scpy(tmp, svars[i1], 256); scpy(svars[i1], svars[i2], 256); scpy(svars[i2], tmp, 256); }
                else { int i1 = resolve_var(n1), i2 = resolve_var(n2); int32_t tmp = vars[i1]; vars[i1] = vars[i2]; vars[i2] = tmp; }
            }
        }
    }
    else if (match_kw("WAIT")) {
        uint32_t addr = (uint32_t)eval_expr() >> 16; skip_sp(); if (*p == ',') p++;
        uint8_t mask = (uint8_t)(eval_expr() >> 16); skip_sp(); uint8_t xval = (*p == ',') ? (p++, (uint8_t)(eval_expr() >> 16)) : 0;
        while ((((*(volatile uint8_t *)addr) ^ xval) & mask) == 0) { if (KEY_IN == 27) break; }
    }
    else if (match_kw("GOTO") || (match_kw("GO") && match_kw("TO"))) {
        run_pc = find_target_line(); next_stmt_ptr = 0; return;
    }
    else if (match_kw("GOSUB") || (match_kw("GO") && match_kw("SUB"))) {
        if (gsp < 32) { gstack[gsp].line_idx = run_pc; gstack[gsp].resume_ptr = next_stmt_ptr; gsp++; }
        run_pc = find_target_line(); next_stmt_ptr = 0; return;
    }
    else if (match_kw("RETURN")) {
        if (gsp > 0) { gsp--; run_pc = gstack[gsp].line_idx; next_stmt_ptr = gstack[gsp].resume_ptr; }
    }
    else if (match_kw("IF")) {
        int cond = eval_cond(); match_kw("THEN");
        if (*p == 0) { if (!cond) skip_to_else_or_endif(1); }
        else {
            const char *rest = p; int in_q = 0; const char *ep = 0;
            for (const char *t = rest; *t; t++) {
                if (*t == 34) in_q = !in_q;
                if (!in_q && is_kw_ahead(t, "ELSE")) { ep = t; break; }
            }
            if (cond) {
                if (ep) {
                    static char if_then_buf[128];
                    int l = ep - rest; if (l > 127) l = 127;
                    memcpy(if_then_buf, rest, l); if_then_buf[l] = 0;
                    exec_line_seq(if_then_buf);
                } else exec_line_seq(rest);
            } else if (ep) { while (*ep == ' ') ep++; ep += 4; exec_line_seq(ep); }
            next_stmt_ptr = 0;
        }
    }
    else if (match_kw("ELSE")) skip_to_else_or_endif(0);
    else if (match_kw("ENDIF")) {}
    else if (match_kw("WHILE")) {
        if (eval_cond()) {
            if (lsp < 16) { lstack[lsp].line_idx = run_pc; lstack[lsp].resume_ptr = next_stmt_ptr; lstack[lsp].is_repeat = 0; lsp++; }
        } else skip_to_endwhile();
    }
    else if (match_kw("ENDWHILE")) {
        if (lsp > 0 && !lstack[lsp - 1].is_repeat) { run_pc = lstack[lsp - 1].line_idx - 1; lsp--; next_stmt_ptr = 0; }
    }
    else if (match_kw("REPEAT")) {
        if (lsp < 16) { lstack[lsp].line_idx = run_pc; lstack[lsp].resume_ptr = next_stmt_ptr; lstack[lsp].is_repeat = 1; lsp++; }
    }
    else if (match_kw("UNTIL")) {
        int cond = eval_cond();
        if (lsp > 0 && lstack[lsp - 1].is_repeat) {
            if (!cond) { run_pc = lstack[lsp - 1].line_idx; next_stmt_ptr = lstack[lsp - 1].resume_ptr; } else lsp--;
        }
    }
    else if (match_kw("FOR")) {
        char name[16]; int is_s = 0;
        if (parse_ident(name, &is_s) && !is_s) {
            int v = resolve_var(name);
            if (*p == '=') p++;
            vars[v] = eval_expr(); match_kw("TO");
            int32_t lim = eval_expr(), stp = match_kw("STEP") ? eval_expr() : FP_ONE;
            if (fsp < 16) { fstack[fsp].var = v; fstack[fsp].limit = lim; fstack[fsp].step = stp; fstack[fsp].line_idx = run_pc; fstack[fsp].resume_ptr = next_stmt_ptr; fsp++; }
        }
    }
    else if (match_kw("NEXT")) {
        char name[16]; int is_s = 0;
        parse_ident(name, &is_s);
        if (fsp > 0) {
            ForFrame *f = &fstack[fsp - 1]; vars[f->var] += f->step;
            int done = (f->step >= 0) ? (vars[f->var] > f->limit) : (vars[f->var] < f->limit);
            if (!done) { run_pc = f->line_idx; next_stmt_ptr = f->resume_ptr; } else { fsp--; next_stmt_ptr = 0; }
        }
    }
    else if (match_kw("PRINT")) {
        int nl = 1;
        if (match_kw("AT")) {
            int32_t row = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
            int32_t col = eval_expr() >> 16; skip_sp(); if (*p == ';') p++;
            int cw = (fmode == 3) ? 16 : 8, ch = (fmode == 2) ? 8 : 16;
            cx = col * cw; cy = row * ch;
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
    else {
        match_kw("PROC");
        match_kw("LET");
        char name[16]; int is_s = 0;
        if (parse_ident(name, &is_s)) {
            if (is_s) {
                int idx = resolve_svar(name);
                if (*p == '=') { p++; eval_str(svars[idx], 256); return; }
            } else {
                if (*p == '(') {
                    int aidx = resolve_arr(name, 0);
                    p++; int32_t i1 = eval_expr() >> 16; skip_sp(); int32_t i2 = 0;
                    if (*p == 44) { p++; i2 = eval_expr() >> 16; skip_sp(); }
                    if (*p == ')') p++; skip_sp();
                    if (*p == '=') {
                        p++; int32_t val = eval_expr();
                        if (aidx >= 0 && arrays[aidx].active && i1 >= 0 && i2 >= 0) {
                            if (arrays[aidx].dims == 1 && i1 < arrays[aidx].d1) arrays[aidx].ptr[i1] = val;
                            else if (arrays[aidx].dims == 2 && i1 < arrays[aidx].d1 && i2 < arrays[aidx].d2) arrays[aidx].ptr[i1 * arrays[aidx].d2 + i2] = val;
                        }
                        return;
                    }
                }
                int v = resolve_var(name);
                if (*p == '=') { p++; vars[v] = eval_expr(); return; }
            }
        }
        if (!is_s && name[0]) {
            for (int i = 0; i < 32; i++) {
                if (procs[i].active && seq(procs[i].name, name)) {
                    int32_t args[4] = {0, 0, 0, 0}; skip_sp(); int has_par = (*p == '('); if (has_par) p++;
                    for (int a = 0; a < procs[i].param_cnt; a++) { skip_sp(); if (*p && *p != ')' && *p != ':') args[a] = eval_expr(); skip_sp(); if (*p == ',') p++; }
                    skip_sp(); if (has_par && *p == ')') p++;
                    if (psp < 16) {
                        pstack[psp].ret_line = run_pc; pstack[psp].ret_ptr = next_stmt_ptr; pstack[psp].param_cnt = procs[i].param_cnt;
                        for (int a = 0; a < procs[i].param_cnt; a++) { int pv = resolve_var(procs[i].params[a]); pstack[psp].p_vars[a] = pv; pstack[psp].old_vals[a] = vars[pv]; vars[pv] = args[a]; }
                        psp++; run_pc = procs[i].line_idx; next_stmt_ptr = 0;
                    }
                    return;
                }
            }
        }
        print("Nonsense in BASIC\n");
    }
}

void exec_line_seq(const char *str) {
    if (!str) return;
    const char *ptr = str;
    while (*ptr == ' ') ptr++;
    if (!*ptr) return;
    const char *scan = ptr;
    while (is_id_char(*scan)) scan++;
    if (scan > ptr && *scan == ':') {
        ptr = scan + 1;
        while (*ptr == ' ') ptr++;
        if (!*ptr) return;
    }
    while (ptr && *ptr) {
        const char *chk = ptr; while (*chk == ' ') chk++;
        int is_if_line = is_kw_ahead(chk, "IF");
        char sub[128]; int si = 0, in_q = 0;
        while (*ptr) {
            if (*ptr == 34) in_q = !in_q;
            if (*ptr == 58 && !in_q && !is_if_line) { ptr++; break; }
            if (si < 126) sub[si++] = *ptr;
            ptr++;
        }
        sub[si] = 0; next_stmt_ptr = (*ptr) ? ptr : 0;
        exec_stmt(sub); ptr = next_stmt_ptr;
    }
}

void store_line(uint16_t num, const char *txt) {
    while (*txt == ' ') txt++;
    int pos = 0;
    while (pos < prog_cnt && prog[pos].num < num) pos++;
    if (pos < prog_cnt && prog[pos].num == num) {
        if (*txt == 0) { for (int i = pos; i < prog_cnt - 1; i++) prog[i] = prog[i + 1]; prog_cnt--; }
        else { scpy(prog[pos].text, txt, 128); }
        return;
    }
    if (*txt == 0 || prog_cnt >= MAX_LINES) return;
    for (int i = prog_cnt; i > pos; i--) prog[i] = prog[i - 1];
    prog[pos].num = num; scpy(prog[pos].text, txt, 128); prog_cnt++;
}

void process_input(char *line) {
    char *s = line; while (*s == ' ') s++;
    if (*s >= '0' && *s <= '9') {
        uint16_t num = 0;
        while (*s >= '0' && *s <= '9') { num = num * 10 + (*s - '0'); s++; }
        store_line(num, s);
    } else exec_line_seq(s);
}
#include "boronul.h"
#include "modern.h"
#endif
