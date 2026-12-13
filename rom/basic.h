#ifndef BASIC_H
#define BASIC_H
#include "data.h"
#include "sprites.h"
void run_modern_basic(void);
void show_boot_menu(void);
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
#define TAPE_CMD      (*(volatile uint8_t  *)0xF0091C)
#define DISK_DEV      (*(volatile uint8_t  *)0xF0091D)
#define NET_HOST_PTR (*(volatile uint32_t *)0xF00920)
#define NET_PORT     (*(volatile uint16_t *)0xF00924)
#define NET_BUF_PTR  (*(volatile uint32_t *)0xF00926)
#define NET_LEN      (*(volatile uint32_t *)0xF0092A)
#define NET_STATUS   (*(volatile uint8_t  *)0xF0092E)
#define NET_CMD      (*(volatile uint8_t  *)0xF0092F)


#define MAX_LINES 256
typedef struct { uint16_t num; char text[76]; } ProgLine;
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
    print("Out of vars\n");
    return MAX_VARS - 1;
}

int resolve_svar(const char *name) {
    if (name[1] == 0) return name[0] - 'A';
    for (int i = 26; i < svar_cnt; i++) if (seq(svar_names[i], name)) return i;
    if (svar_cnt < MAX_SVARS - 1) { scpy(svar_names[svar_cnt], name, 16); svars[svar_cnt][0] = 0; return svar_cnt++; }
    print("Out of string vars\n");
    return MAX_SVARS - 1;
}

int resolve_arr(const char *name, int create) {
    if (name[1] == 0) return name[0] - 'A';
    for (int i = 26; i < arr_cnt; i++) if (seq(arr_names[i], name)) return i;
    if (create && arr_cnt < MAX_ARRS) { scpy(arr_names[arr_cnt], name, 16); return arr_cnt++; }
    return -1;
}

int32_t eval_expr(void);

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
            if (k >= 32 && k < 127) { part[0] = k; part[1] = 0; }
        } else if (match_kw("CHR$")) {
            if (*p == '(') p++;
            int32_t v = eval_expr(); skip_sp(); if (*p == ')') p++;
            part[0] = (char)(v & 0xFF); part[1] = 0;
        } else if (match_kw("STR$")) {
            if (*p == '(') p++;
            int32_t v = eval_expr(); skip_sp(); if (*p == ')') p++;
            int_to_buf(v, part);
        } else if (up(*p) >= 'A' && up(*p) <= 'Z') {
            char name[16]; int is_s = 0;
            parse_ident(name, &is_s);
            if (is_s) {
                int idx = resolve_svar(name);
                if (*p == '(') {
                    p++; int32_t s1 = eval_expr(); skip_sp();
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
    if (is_kw_ahead(s, "INKEY$") || is_kw_ahead(s, "CHR$") || is_kw_ahead(s, "STR$")) return 1;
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

int32_t eval_term(void) {
    int32_t v = eval_factor();
    while (1) {
        skip_sp();
        if (*p == '*') { p++; v = fp_mul(v, eval_factor()); }
        else if (*p == '/') { p++; int32_t d = eval_factor(); v = d ? fp_div(v, d) : 0; }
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
    TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1A0100; TAPE_LEN = pos; TAPE_CMD = 1;
}

void do_load(uint8_t dev) {
    char name[64]; parse_filename(name, 64);
    if (!name[0]) return;
    char *nbuf = (char *)0x1A0000; char *tbuf = (char *)0x1A0100;
    scpy(nbuf, name, 64); DISK_DEV = dev;
    if (dev == 0) tape_flash();
    TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1A0100; TAPE_CMD = 2;
    if (TAPE_LEN != 0xFFFFFFFF) {
        prog_cnt = 0; reset_vars();
        char *s = tbuf;
        while (*s) {
            while (*s == 32 || *s == 13 || *s == 10) s++;
            if (!*s) break;
            uint16_t num = 0;
            while (*s >= 48 && *s <= 57) { num = num * 10 + (*s - 48); s++; }
            while (*s == 32) s++;
            char ltxt[76]; int li = 0;
            while (*s && *s != 10 && *s != 13) { if (li < 75) ltxt[li++] = *s; s++; }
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
        } else if (k >= 32 && k < 127 && len < max_n - 1) {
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

/* Потоковый вывод в текстовый файл на диске A: (FOPEN / FPRINT / FCLOSE) */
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

    else if (match_kw("STOP")) { run_pc = prog_cnt; next_stmt_ptr = 0; }
    else if (match_kw("NEW")) { prog_cnt = 0; reset_vars(); }
    else if (match_kw("CLEAR")) { reset_vars(); }
    else if (match_kw("PAUSE")) {
        int32_t frames = eval_expr();
        if (frames <= 0) { while (!KEY_IN) {} }
        else { for (int32_t f = 0; f < frames; f++) { for (volatile uint32_t d = 0; d < 8500; d++) {} } }
    }
    else if (match_kw("FONT")) {
        int32_t m = eval_expr();
        if (m >= 1 && m <= 3) { fmode = m; cls(); }
    }
    else if (match_kw("BORDER")) BORDER_COLOR = eval_expr() & 15;
    else if (match_kw("INK"))    ink = eval_expr() & 255;
    else if (match_kw("PAPER"))  paper = eval_expr() & 255;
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
        int32_t n = eval_expr(); skip_sp(); if (*p == 44) p++;
        int32_t x = eval_expr(); skip_sp(); if (*p == 44) p++;
        int32_t y = eval_expr(); skip_sp();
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
        int32_t dur = eval_expr(); skip_sp(); if (*p == 44) p++;
        int32_t pitch = eval_expr();
        if (dur > 0) {
            *(volatile uint16_t *)0xF00700 = calc_div(beep_notes, pitch);
            *(volatile uint16_t *)0xF00702 = (uint16_t)dur;
            for (int32_t f = 0; f < dur; f++) { for (volatile uint32_t d = 0; d < 8500; d++) {} }
            *(volatile uint16_t *)0xF00700 = 0;
        }
    }
    else if (match_kw("SOUND")) {
        int32_t chip = eval_expr() & 1; skip_sp(); if (*p == 44) p++;
        int32_t reg = eval_expr() & 15; skip_sp(); if (*p == 44) p++;
        int32_t val = eval_expr() & 255;
        *(volatile uint8_t *)(0xF00710 + chip * 16 + reg) = (uint8_t)val;
    }
    else if (match_kw("PLAY")) {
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
        uint32_t addr = eval_expr(); skip_sp(); if (*p == 44) p++;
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
        uint32_t addr = eval_expr();
        if (name[0] && addr >= 0x100000 && addr < 0x500000) {
            scpy((char *)0x1A0000, name, 64); DISK_DEV = 1;
            TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = addr; TAPE_CMD = 2;
        }
    }

    else if (match_kw("BOX")) {
        int32_t x1 = eval_expr(); skip_sp(); if (*p == 44) p++;
        int32_t y1 = eval_expr(); skip_sp(); if (*p == 44) p++;
        int32_t x2 = eval_expr(); skip_sp(); if (*p == 44) p++;
        int32_t y2 = eval_expr(); draw_box(x1, y1, x2, y2, ink);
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
        uint32_t a = eval_expr(); skip_sp(); if (*p == 44) p++;
        uint32_t v = eval_expr(); *(volatile uint32_t *)a = v;
    }
    else if (match_kw("CALL")) {
        uint32_t a = eval_expr();
        if (a) ((void (*)(void))a)();
    }
    else if (match_kw("FILL")) {
        int32_t x = eval_expr(); skip_sp(); if (*p == 44) p++;
        int32_t y = eval_expr(); flood_fill(x, y, ink);
    }
    else if (match_kw("WINDOW")) {
        int32_t x = eval_expr(); skip_sp();
        if (*p == 44) {
            p++; int32_t y = eval_expr(); skip_sp(); if (*p == 44) p++;
            int32_t w = eval_expr(); skip_sp(); if (*p == 44) p++;
            int32_t h = eval_expr();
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
            int32_t d1 = eval_expr() + 1; skip_sp(); int32_t d2 = 1; int dims = 1;
            if (*p == 44) { p++; d2 = eval_expr() + 1; dims = 2; skip_sp(); }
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
            DISK_DEV = 1; TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1B0000; TAPE_LEN = f_out_len; TAPE_CMD = 1;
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
        if (name[0]) { scpy((char *)0x1A0000, name, 64); DISK_DEV = 1; TAPE_NAME_PTR = 0x1A0000; TAPE_CMD = 4; }
    }
    else if (match_kw("TYPE")) {
        char name[64]; parse_filename(name, 64);
        if (name[0]) {
            scpy((char *)0x1A0000, name, 64); DISK_DEV = 1; TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1A0100; TAPE_CMD = 2;
            if (TAPE_LEN != 0xFFFFFFFF) { cls(); print((char *)0x1A0100); print("\nPress any key..."); while (!KEY_IN) {} }
            else print("Disk file not found\n");
        }
    }
    else if (match_kw("DIR")) {
        DISK_DEV = 1; TAPE_BUF_PTR = 0x1A0100; TAPE_CMD = 3;
        cls(); print("=== ALT-DOS 68 [DISK A:] ===\n"); print((char *)0x1A0100);
        print("\nPress any key..."); while (!KEY_IN) {}
    }
    else if (match_kw("MENU")) show_boot_menu();
    else if (match_kw("MODERN")) { run_modern_basic(); fmode = 3; ink = 0; paper = 7; cls(); }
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
        DISK_DEV = 0; TAPE_BUF_PTR = 0x1A0100; TAPE_CMD = 3;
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
            if (KEY_IN == 27) { print("BREAK\n"); break; }
            NET_HOST_PTR = 0x1A0000;
            NET_CMD = 1;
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
        NET_CMD      = 6;
        if (NET_STATUS == 1) {
            print("Name:    "); print(host); print("\n");
            print("Address: "); print((char *)0x1A0100);
        } else {
            print("*** Can't find "); print(host); print(": Non-existent domain\n");
        }
    }
    else if (match_kw("ARP")) {
        NET_BUF_PTR = 0x1A0100;
        NET_CMD     = 7;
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
        reset_vars(); spr_clear_all(); snd_stop_all(); fsp = 0; gsp = 0; lsp = 0; run_pc = 0;
        while (run_pc >= 0 && run_pc < prog_cnt) {
            int cur = run_pc++; exec_line_seq(prog[cur].text);
            if (KEY_IN == 27) { print("BREAK\n"); break; }
        }
        run_pc = -1;
    }
    else if (match_kw("GOTO")) {
        run_pc = find_target_line(); next_stmt_ptr = 0; return;
    }
    else if (match_kw("GOSUB")) {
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
                if (ep) { char buf[76]; int l = ep - rest; if (l > 75) l = 75; memcpy(buf, rest, l); buf[l] = 0; exec_line_seq(buf); }
                else exec_line_seq(rest);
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
            int32_t row = eval_expr(); skip_sp(); if (*p == 44) p++;
            int32_t col = eval_expr(); skip_sp(); if (*p == ';') p++;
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
        match_kw("LET");
        char name[16]; int is_s = 0;
        if (parse_ident(name, &is_s)) {
            if (is_s) {
                int idx = resolve_svar(name);
                if (*p == '=') { p++; eval_str(svars[idx], 256); return; }
            } else {
                if (*p == '(') {
                    int aidx = resolve_arr(name, 0);
                    p++; int32_t i1 = eval_expr(); skip_sp(); int32_t i2 = 0;
                    if (*p == 44) { p++; i2 = eval_expr(); skip_sp(); }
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
        char sub[76]; int si = 0, in_q = 0;
        while (*ptr) {
            if (*ptr == 34) in_q = !in_q;
            if (*ptr == 58 && !in_q && !is_if_line) { ptr++; break; }
            if (si < 74) sub[si++] = *ptr;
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
        else { memcpy(prog[pos].text, txt, 75); prog[pos].text[75] = 0; }
        return;
    }
    if (*txt == 0 || prog_cnt >= MAX_LINES) return;
    for (int i = prog_cnt; i > pos; i--) prog[i] = prog[i - 1];
    prog[pos].num = num; memcpy(prog[pos].text, txt, 75); prog[pos].text[75] = 0; prog_cnt++;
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
