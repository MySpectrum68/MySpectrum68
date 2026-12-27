#ifndef COMPILER_H
#define COMPILER_H
#include "data.h"

/* =========================================================================
 *  ALT-DOS 68 NATIVE BASIC -> MOTOROLA 68000 MACHINE CODE COMPILER (.BIN)
 *  Генерирует чистый машинный код M68000 по адресу 0x1C0000 и пишет на Disk A:
 * ========================================================================= */

int32_t fp_atn(int32_t x);
int32_t fp_asn(int32_t x);
int32_t fp_acs(int32_t x);
int32_t fp_exp(int32_t x);
int32_t fp_ln(int32_t x);
void zx128_play(const char *s0, const char *s1, const char *s2);
static void comp_pow(void);

#define COMP_CODE_BASE 0x1C0000
#define COMP_VARS_BASE 0x1D8000  /* 26 переменных A..Z (по 4 байта = 104 байта) */
#define COMP_ARRS_BASE 0x1D8100  /* 8 массивов по 640 int32_t */
/* Leave a small tail in the 64K code window: label/fixup patch writes can
 * touch comp_pc..comp_pc+3 even after the last emit was rejected. */
#define COMP_CODE_MAX  0xFFF0u

static uint8_t *comp_out;
static uint32_t comp_pc;
static const char *cp;
static int comp_err;

/* Вспомогательные функции рантайма в ROM, вызываемые из скомпилированного кода M68000 */
static __attribute__((noinline, used)) int32_t rt_mul(int32_t a, int32_t b) { return fp_mul(a, b); }
static __attribute__((noinline, used)) int32_t rt_div(int32_t a, int32_t b) { return b ? fp_div(a, b) : 0; }
static __attribute__((noinline, used)) int32_t rt_sin(int32_t a) { return fp_sin(a); }
static __attribute__((noinline, used)) int32_t rt_cos(int32_t a) { return fp_cos(a); }
static __attribute__((noinline, used)) int32_t rt_sqr(int32_t a) { return fp_sqr(a); }
static __attribute__((noinline, used)) int32_t rt_rnd(int32_t a) { return fn_rnd(a); }
static __attribute__((noinline, used)) int32_t rt_atn(int32_t a) { return fp_atn(a); }
static __attribute__((noinline, used)) int32_t rt_asn(int32_t a) { return fp_asn(a); }
static __attribute__((noinline, used)) int32_t rt_acs(int32_t a) { return fp_acs(a); }
static __attribute__((noinline, used)) int32_t rt_exp(int32_t a) { return fp_exp(a); }
static __attribute__((noinline, used)) int32_t rt_ln(int32_t a)  { return fp_ln(a); }
static __attribute__((noinline, used)) int32_t rt_pow(int32_t a, int32_t b) {
    int32_t e = b >> 16, res = FP_ONE;
    if (e >= 0) { for (int32_t i = 0; i < e && i < 30; i++) res = fp_mul(res, a); }
    else { for (int32_t i = 0; i < -e && i < 30; i++) res = a ? fp_div(res, a) : 0; }
    return res;
}
static __attribute__((noinline, used)) int32_t rt_joy(int32_t port) {
    uint16_t jv = ((port >> 16) == 2) ? (*(volatile uint16_t *)0xF00932) : (*(volatile uint16_t *)0xF00930);
    return ((int32_t)jv) << 16;
}
static __attribute__((noinline, used)) int32_t rt_point(int32_t x, int32_t y) {
    int32_t px = x >> 16, py = y >> 16;
    if (px < 0 || px >= 640 || py < 0 || py >= 480) return 0;
    return (vram[py * 640 + px] != paper) ? FP_ONE : 0;
}
static __attribute__((noinline, used)) void rt_bright(int32_t v) { if (v) { ink |= 8; paper |= 8; } else { ink &= 7; paper &= 7; } }
static __attribute__((noinline, used)) void rt_inverse(int32_t v) { if (v) { uint8_t t = ink; ink = paper; paper = t; } }
static __attribute__((noinline, used)) void rt_rand(int32_t s) { int32_t sd = s >> 16; if (!sd) sd = (int32_t)(*(volatile uint32_t *)0xF00008); fn_rnd(-(sd < 0 ? -sd : (sd ? sd : 1))); }
static __attribute__((noinline, used)) void rt_play(uint32_t a0, uint32_t a1, uint32_t a2) { zx128_play((const char *)a0, (const char *)a1, (const char *)a2); }

/* Универсальный вызов любого сложного оператора BASIC из ROM (INPUT, READ/DATA, DRAW, строки A$, AY и т.д.) */
void exec_stmt(const char *str);
static __attribute__((noinline, used)) void rt_exec_rom_line(uint32_t text_addr) {
    int32_t *cv = (int32_t *)COMP_VARS_BASE;
    for (int i = 0; i < 26; i++) vars[i] = cv[i];
    exec_stmt((const char *)text_addr);
    for (int i = 0; i < 26; i++) cv[i] = vars[i];
}

void f_puts(const char *s);
void f_put_fp(int32_t v);
static __attribute__((noinline, used)) void rt_fopen(uint32_t fn_addr) {
    scpy(f_out_name, (const char *)fn_addr, 64); f_out_len = 0; f_out_open = 1;
}
static __attribute__((noinline, used)) void rt_fprint_str(uint32_t s_addr) { f_puts((const char *)s_addr); }
static __attribute__((noinline, used)) void rt_fprint_fp(int32_t v) { f_put_fp(v); }
static __attribute__((noinline, used)) void rt_fclose(void) {
    if (f_out_open) {
        FILE_OUT_BUF[f_out_len] = 0; scpy((char *)0x1A0000, f_out_name, 64);
        DISK_DEV = 1; TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = 0x1B0000; TAPE_LEN = f_out_len; tape_exec(1);
        f_out_open = 0;
    }
}

static __attribute__((noinline, used)) void rt_init_screen(void) { fmode = 3; ink = 7; paper = 0; cls(); }
static __attribute__((noinline, used)) void rt_cls(void) { cls(); }
static __attribute__((noinline, used)) void rt_ink(int32_t c) { ink = (uint8_t)(c >> 16); }
static __attribute__((noinline, used)) void rt_paper(int32_t c) { paper = (uint8_t)(c >> 16); }
static __attribute__((noinline, used)) void rt_border(int32_t c) { BORDER_COLOR = (uint8_t)(c >> 16); }
static __attribute__((noinline, used)) void rt_plot(int32_t x, int32_t y) { plot_x = (x + 32768) >> 16; plot_y = (y + 32768) >> 16; pset(plot_x, plot_y, ink); }
static __attribute__((noinline, used)) void rt_draw(int32_t dx, int32_t dy) { int32_t nx = plot_x + ((dx + 32768) >> 16), ny = plot_y + ((dy + 32768) >> 16); draw_line(plot_x, plot_y, nx, ny, ink); plot_x = nx; plot_y = ny; }
static __attribute__((noinline, used)) void rt_line(int32_t x1, int32_t y1, int32_t x2, int32_t y2) { draw_line(x1 >> 16, y1 >> 16, x2 >> 16, y2 >> 16, ink); }
static __attribute__((noinline, used)) void rt_circle(int32_t x, int32_t y, int32_t r) { draw_circle(x >> 16, y >> 16, r >> 16, ink); }
static __attribute__((noinline, used)) void rt_box(int32_t x1, int32_t y1, int32_t x2, int32_t y2) { draw_box(x1 >> 16, y1 >> 16, x2 >> 16, y2 >> 16, ink); }
static __attribute__((noinline, used)) void rt_print_fp(int32_t v) { print_fp(v); }
static __attribute__((noinline, used)) void rt_print_str(uint32_t addr) { print((const char *)addr); }
static __attribute__((noinline, used)) void rt_beep(int32_t d, int32_t p) { *(volatile uint16_t*)0xF00700=(uint16_t)(p>>16); *(volatile uint16_t*)0xF00702=(uint16_t)(d>>16); }
static __attribute__((noinline, used)) void rt_pause(int32_t f) {
    int32_t n = f >> 16;
    if (n <= 0) { while (!KEY_IN) {} }
    else { for (int32_t i = 0; i < n; i++) { uint32_t t = *(volatile uint32_t *)0xF00008; while (*(volatile uint32_t *)0xF00008 == t) {} } }
}

/* Эмиттеры машинных слов и длинных слов Motorola 68000 (Big-Endian) */
static void emit16(uint16_t w) {
    if (comp_pc + 2 > COMP_CODE_MAX) { comp_err = 1; return; }
    comp_out[comp_pc++] = (uint8_t)(w >> 8);
    comp_out[comp_pc++] = (uint8_t)(w & 0xFF);
}
static void emit32(uint32_t l) {
    emit16((uint16_t)(l >> 16));
    emit16((uint16_t)(l & 0xFFFF));
}

/* M68000 макросы кодогенерации */
static void m68k_push_imm(int32_t val) { emit16(0x2F3C); emit32((uint32_t)val); } /* MOVE.L #imm, -(A7) */
static void m68k_push_mem(uint32_t addr) { emit16(0x2F39); emit32(addr); }          /* MOVE.L (addr), -(A7) */
static void m68k_pop_mem(uint32_t addr) { emit16(0x23DF); emit32(addr); }           /* MOVE.L (A7)+, (addr) */
static void m68k_pop_d0(void) { emit16(0x201F); }                                   /* MOVE.L (A7)+, D0 */
static void m68k_push_d0(void) { emit16(0x2F00); }                                  /* MOVE.L D0, -(A7) */
static void m68k_jsr(void *fn) { emit16(0x4EB9); emit32((uint32_t)fn); }            /* JSR addr */
static void m68k_add_sp(uint16_t bytes) { if (bytes) { emit16(0xDEFC); emit16(bytes); } } /* ADDA.W #n, A7 */

static void c_skip(void) { while (*cp == ' ') cp++; }
static int c_kw(const char *kw) {
    c_skip();
    const char *s = cp;
    while (*kw) {
        char c = *s; if (c >= 'a' && c <= 'z') c -= 32;
        if (c != *kw) return 0;
        s++; kw++;
    }
    char nx = *s; if (nx >= 'a' && nx <= 'z') nx -= 32;
    if ((nx >= 'A' && nx <= 'Z') || (nx >= '0' && nx <= '9') || nx == '_') return 0;
    cp = s; return 1;
}

static char comp_arr_names[8];
static int comp_arr_cnt = 0;
static int comp_arr_id(char ch) {
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    for (int i = 0; i < comp_arr_cnt; i++) if (comp_arr_names[i] == ch) return i;
    if (comp_arr_cnt < 8) { comp_arr_names[comp_arr_cnt] = ch; return comp_arr_cnt++; }
    return 0;
}

static void comp_expr(void);

static void comp_factor(void) {
    c_skip();
    if (*cp == '-') {
        cp++; comp_pow();
        emit16(0x4497); /* NEG.L (A7) */
        return;
    }
    if (*cp == '(') {
        cp++; comp_expr(); c_skip(); if (*cp == ')') cp++;
        return;
    }
    if ((*cp >= '0' && *cp <= '9') || *cp == '.') {
        int32_t ip = 0, fp = 0, div = 1;
        while (*cp >= '0' && *cp <= '9') { ip = ip * 10 + (*cp - '0'); cp++; }
        if (*cp == '.') {
            cp++;
            while (*cp >= '0' && *cp <= '9') { if (div < 10000) { fp = fp * 10 + (*cp - '0'); div *= 10; } cp++; }
        }
        int32_t val = (ip << 16) + (int32_t)((((uint32_t)fp << 8) / (uint32_t)div) << 8);
        m68k_push_imm(val);
        return;
    }
    if (c_kw("PI")) { m68k_push_imm(205887); return; }
    if (c_kw("BIN")) { c_skip(); int32_t bv = 0; while (*cp == '0' || *cp == '1') { bv = (bv << 1) | (*cp - '0'); cp++; } m68k_push_imm(bv << 16); return; }
    if (c_kw("JOY")) { c_skip(); if (*cp=='(') { cp++; comp_expr(); c_skip(); if (*cp==')') cp++; } else m68k_push_imm(FP_ONE); m68k_jsr((void*)rt_joy); m68k_add_sp(4); m68k_push_d0(); return; }
    if (c_kw("POINT")) {
        c_skip(); if (*cp=='(') cp++; comp_expr(); c_skip(); if (*cp==',') cp++; comp_expr(); c_skip(); if (*cp==')') cp++;
        m68k_pop_d0(); emit16(0x221F); m68k_push_d0(); emit16(0x2F01);
        m68k_jsr((void*)rt_point); m68k_add_sp(8); m68k_push_d0(); return;
    }
    if (c_kw("ATN")) { c_skip(); if (*cp=='(') { cp++; comp_expr(); c_skip(); if (*cp==')') cp++; } else comp_factor(); m68k_jsr((void*)rt_atn); m68k_add_sp(4); m68k_push_d0(); return; }
    if (c_kw("ASN")) { c_skip(); if (*cp=='(') { cp++; comp_expr(); c_skip(); if (*cp==')') cp++; } else comp_factor(); m68k_jsr((void*)rt_asn); m68k_add_sp(4); m68k_push_d0(); return; }
    if (c_kw("ACS")) { c_skip(); if (*cp=='(') { cp++; comp_expr(); c_skip(); if (*cp==')') cp++; } else comp_factor(); m68k_jsr((void*)rt_acs); m68k_add_sp(4); m68k_push_d0(); return; }
    if (c_kw("EXP")) { c_skip(); if (*cp=='(') { cp++; comp_expr(); c_skip(); if (*cp==')') cp++; } else comp_factor(); m68k_jsr((void*)rt_exp); m68k_add_sp(4); m68k_push_d0(); return; }
    if (c_kw("LN"))  { c_skip(); if (*cp=='(') { cp++; comp_expr(); c_skip(); if (*cp==')') cp++; } else comp_factor(); m68k_jsr((void*)rt_ln);  m68k_add_sp(4); m68k_push_d0(); return; }
    if (c_kw("SIN")) { c_skip(); if (*cp=='(') { cp++; comp_expr(); c_skip(); if (*cp==')') cp++; } else comp_factor(); m68k_jsr((void*)rt_sin); m68k_add_sp(4); m68k_push_d0(); return; }
    if (c_kw("COS")) { c_skip(); if (*cp=='(') { cp++; comp_expr(); c_skip(); if (*cp==')') cp++; } else comp_factor(); m68k_jsr((void*)rt_cos); m68k_add_sp(4); m68k_push_d0(); return; }
    if (c_kw("SQR")) { c_skip(); if (*cp=='(') { cp++; comp_expr(); c_skip(); if (*cp==')') cp++; } else comp_factor(); m68k_jsr((void*)rt_sqr); m68k_add_sp(4); m68k_push_d0(); return; }
    if (c_kw("RND")) { c_skip(); if (*cp=='(') { cp++; comp_expr(); c_skip(); if (*cp==')') cp++; } else comp_factor(); m68k_jsr((void*)rt_rnd); m68k_add_sp(4); m68k_push_d0(); return; }
    if (c_kw("INT")) {
        c_skip(); if (*cp=='(') { cp++; comp_expr(); c_skip(); if (*cp==')') cp++; } else comp_factor();
        emit16(0x0297); emit32(0xFFFF0000);
        return;
    }
    if (c_kw("ABS")) {
        c_skip(); if (*cp=='(') { cp++; comp_expr(); c_skip(); if (*cp==')') cp++; } else comp_factor();
        m68k_pop_d0();
        emit16(0x4A80); /* TST.L D0 */
        emit16(0x6C02); /* BGE.S +2 */
        emit16(0x4480); /* NEG.L D0 */
        m68k_push_d0();
        return;
    }
    char ch = *cp;
    if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')) {
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        cp++; c_skip();
        if (*cp == '(') {
            /* Чтение элемента массива M(idx) */
            int aid = comp_arr_id(ch);
            cp++; comp_expr(); c_skip(); if (*cp == ')') cp++;
            m68k_pop_d0();
            emit16(0xE088); /* LSR.L #8, D0 */
            emit16(0xE088); /* LSR.L #8, D0 -> D0 = int index */
            emit16(0xE588); /* LSL.L #2, D0 -> D0 = index * 4 */
            emit16(0x207C); emit32(COMP_ARRS_BASE + (uint32_t)aid * 2560); /* MOVEA.L #arr_base, A0 */
            emit16(0x2F30); emit16(0x0800); /* MOVE.L (A0, D0.L), -(A7) */
        } else {
            m68k_push_mem(COMP_VARS_BASE + (uint32_t)(ch - 'A') * 4);
        }
        return;
    }
    m68k_push_imm(0);
}

static void comp_pow(void) {
    comp_factor();
    for (;;) {
        c_skip();
        if (*cp == '^') {
            cp++; comp_pow();
            m68k_pop_d0(); emit16(0x221F); m68k_push_d0(); emit16(0x2F01);
            m68k_jsr((void*)rt_pow); m68k_add_sp(8); m68k_push_d0();
        } else break;
    }
}
static void comp_term(void) {
    comp_pow();
    for (;;) {
        c_skip();
        if (*cp == '*') {
            cp++; comp_pow();
            /* В стеке: [SP]=b, [SP+4]=a -> rt_mul(a, b) */
            m68k_pop_d0();       /* D0 = b */
            emit16(0x221F);      /* MOVE.L (A7)+, D1 (a) */
            m68k_push_d0();      /* arg2 = b */
            emit16(0x2F01);      /* MOVE.L D1, -(A7) (arg1 = a) */
            m68k_jsr((void*)rt_mul);
            m68k_add_sp(8);
            m68k_push_d0();
        } else if (*cp == '/') {
            cp++; comp_pow();
            m68k_pop_d0();       /* D0 = b */
            emit16(0x221F);      /* MOVE.L (A7)+, D1 (a) */
            m68k_push_d0();      /* arg2 = b */
            emit16(0x2F01);      /* MOVE.L D1, -(A7) (arg1 = a) */
            m68k_jsr((void*)rt_div);
            m68k_add_sp(8);
            m68k_push_d0();
        } else break;
    }
}

static void comp_expr(void) {
    comp_term();
    for (;;) {
        c_skip();
        if (*cp == '+') {
            cp++; comp_term();
            m68k_pop_d0();
            emit16(0xD197); /* ADD.L D0, (A7) */
        } else if (*cp == '-') {
            cp++; comp_term();
            m68k_pop_d0();
            emit16(0x9197); /* SUB.L D0, (A7) */
        } else break;
    }
}
typedef struct { uint16_t line_num; uint32_t code_ofs; } LineLabel;
typedef struct { uint32_t patch_ofs; uint16_t target_line; } JmpFixup;
typedef struct { char var; uint32_t loop_pc; uint32_t step_addr; uint32_t lim_addr; } CompFor;

#define c_labels ((LineLabel *)0x1F0000)
#define c_fixups ((JmpFixup  *)0x1F1000)
#define c_fors   ((CompFor   *)0x1F2000)
typedef struct { int is_rep; uint32_t start_pc; uint32_t exit_patch; } CompLoop;
#define c_loops ((CompLoop *)0x1F3000)
static int c_lsp;
static int c_lbl_cnt, c_fix_cnt, c_fsp;
static uint32_t c_str_pool;

static uint32_t comp_store_str(const char *s, int len) {
    uint32_t need = (uint32_t)((len + 4) & ~3);
    if (c_str_pool + need > COMP_VARS_BASE) { comp_err = 1; return 0; }
    uint32_t addr = c_str_pool; char *dst = (char *)addr;
    for (int i = 0; i < len; i++) dst[i] = s[i];
    dst[len] = 0; c_str_pool += need; return addr;
}

static void comp_cond_jump_false(uint32_t *patch_addr) {
    comp_expr(); c_skip(); int op = 0;
    if (*cp == '=') { cp++; op = 1; }
    else if (*cp == '<' && cp[1] == '>') { cp += 2; op = 2; }
    else if (*cp == '<' && cp[1] == '=') { cp += 2; op = 5; }
    else if (*cp == '>' && cp[1] == '=') { cp += 2; op = 6; }
    else if (*cp == '<') { cp++; op = 3; }
    else if (*cp == '>') { cp++; op = 4; }
    comp_expr(); m68k_pop_d0(); emit16(0x221F); emit16(0xB280);
    uint16_t bcc = (op==1)?0x6706 : (op==2)?0x6606 : (op==3)?0x6D06 : (op==4)?0x6E06 : (op==5)?0x6F06 : 0x6C06;
    emit16(bcc); emit16(0x4EF9); *patch_addr = comp_pc; emit32(0);
}
static void comp_stmt(void) {
    c_skip(); if (!*cp || *cp == ':') return;
    if (c_kw("REM") || c_kw("DATA")) { while (*cp) cp++; return; }
    if (c_kw("CLS")) { m68k_jsr((void*)rt_cls); return; }
    if (c_kw("INK")) { comp_expr(); m68k_jsr((void*)rt_ink); m68k_add_sp(4); return; }
    if (c_kw("PAPER")) { comp_expr(); m68k_jsr((void*)rt_paper); m68k_add_sp(4); return; }
    if (c_kw("BORDER")) { comp_expr(); m68k_jsr((void*)rt_border); m68k_add_sp(4); return; }
    if (c_kw("DIM")) { c_skip(); char ch = *cp; if ((ch>='A'&&ch<='Z')||(ch>='a'&&ch<='z')) { cp++; comp_arr_id(ch); while (*cp && *cp != ':') cp++; } return; }
    if (c_kw("DRAW")) {
        comp_expr(); c_skip(); if (*cp==',') cp++; comp_expr();
        m68k_pop_d0(); emit16(0x221F); m68k_push_d0(); emit16(0x2F01);
        m68k_jsr((void*)rt_draw); m68k_add_sp(8); return;
    }
    if (c_kw("PLOT")) {
        comp_expr(); c_skip(); if (*cp==',') cp++; comp_expr();
        m68k_pop_d0(); emit16(0x221F); m68k_push_d0(); emit16(0x2F01);
        m68k_jsr((void*)rt_plot); m68k_add_sp(8); return;
    }
    if (c_kw("CIRCLE")) {
        comp_expr(); c_skip(); if (*cp==',') cp++; comp_expr(); c_skip(); if (*cp==',') cp++; comp_expr();
        emit16(0x241F); emit16(0x221F); emit16(0x201F);
        emit16(0x2F02); emit16(0x2F01); emit16(0x2F00);
        m68k_jsr((void*)rt_circle); m68k_add_sp(12); return;
    }
    if (c_kw("BOX")) {
        comp_expr(); c_skip(); if (*cp==',') cp++; comp_expr(); c_skip(); if (*cp==',') cp++;
        comp_expr(); c_skip(); if (*cp==',') cp++; comp_expr();
        emit16(0x261F); emit16(0x241F); emit16(0x221F); emit16(0x201F);
        emit16(0x2F03); emit16(0x2F02); emit16(0x2F01); emit16(0x2F00);
        m68k_jsr((void*)rt_box); m68k_add_sp(16); return;
    }
    if (c_kw("LINE")) {
        comp_expr(); c_skip(); if (*cp==',') cp++; comp_expr(); c_skip(); if (*cp==',') cp++;
        comp_expr(); c_skip(); if (*cp==',') cp++; comp_expr();
        emit16(0x261F); emit16(0x241F); emit16(0x221F); emit16(0x201F);
        emit16(0x2F03); emit16(0x2F02); emit16(0x2F01); emit16(0x2F00);
        m68k_jsr((void*)rt_line); m68k_add_sp(16); return;
    }
    if (c_kw("BEEP")) { comp_expr(); c_skip(); if (*cp==',') cp++; comp_expr(); m68k_pop_d0(); emit16(0x221F); m68k_push_d0(); emit16(0x2F01); m68k_jsr((void*)rt_beep); m68k_add_sp(8); return; }
    if (c_kw("PAUSE")) { comp_expr(); m68k_jsr((void*)rt_pause); m68k_add_sp(4); return; }
    if (c_kw("FOPEN")) {
        c_skip(); if (*cp=='"') cp++; const char *st=cp; int sl=0;
        while (*cp && *cp!='"' && *cp!=' ' && *cp!=':') { cp++; sl++; }
        if (*cp=='"') cp++;
        m68k_push_imm((int32_t)comp_store_str(st, sl)); m68k_jsr((void*)rt_fopen); m68k_add_sp(4); return;
    }
    if (c_kw("FPRINT")) {
        int nl = 1;
        while (*cp && *cp != ':') {
            c_skip(); if (!*cp || *cp == ':') break;
            if (*cp == '"') {
                cp++; const char *st = cp; int sl = 0; while (*cp && *cp != '"') { cp++; sl++; } if (*cp == '"') cp++;
                m68k_push_imm((int32_t)comp_store_str(st, sl)); m68k_jsr((void*)rt_fprint_str); m68k_add_sp(4);
            } else { comp_expr(); m68k_jsr((void*)rt_fprint_fp); m68k_add_sp(4); }
            c_skip();
            if (*cp == ';') { cp++; nl = 0; }
            else if (*cp == ',') { cp++; m68k_push_imm((int32_t)comp_store_str("  ", 2)); m68k_jsr((void*)rt_fprint_str); m68k_add_sp(4); nl = 0; }
            else { nl = 1; break; }
        }
        if (nl) { m68k_push_imm((int32_t)comp_store_str("\n", 1)); m68k_jsr((void*)rt_fprint_str); m68k_add_sp(4); }
        return;
    }
    if (c_kw("FCLOSE")) { m68k_jsr((void*)rt_fclose); return; }
    if (c_kw("PRINT")) {
        int nl = 1;
        while (*cp && *cp != ':') {
            c_skip(); if (!*cp || *cp == ':') break;
            if (*cp == '"') {
                cp++; const char *st = cp; int sl = 0; while (*cp && *cp != '"') { cp++; sl++; } if (*cp == '"') cp++;
                m68k_push_imm((int32_t)comp_store_str(st, sl)); m68k_jsr((void*)rt_print_str); m68k_add_sp(4);
            } else { comp_expr(); m68k_jsr((void*)rt_print_fp); m68k_add_sp(4); }
            c_skip();
            if (*cp == ';') { cp++; nl = 0; }
            else if (*cp == ',') { cp++; m68k_push_imm((int32_t)comp_store_str("  ", 2)); m68k_jsr((void*)rt_print_str); m68k_add_sp(4); nl = 0; }
            else { nl = 1; break; }
        }
        if (nl) { m68k_push_imm((int32_t)comp_store_str("\n", 1)); m68k_jsr((void*)rt_print_str); m68k_add_sp(4); }
        return;
    }
        if (c_kw("WHILE")) {
        uint32_t spc = comp_pc;
        uint32_t ep = 0;
        comp_cond_jump_false(&ep);
        if (c_lsp < 16) { c_loops[c_lsp].is_rep = 0; c_loops[c_lsp].start_pc = spc; c_loops[c_lsp].exit_patch = ep; c_lsp++; }
        return;
    }
    if (c_kw("ENDWHILE")) {
        if (c_lsp > 0 && !c_loops[c_lsp - 1].is_rep) {
            c_lsp--;
            emit16(0x4EF9); emit32(COMP_CODE_BASE + c_loops[c_lsp].start_pc);
            uint32_t ea = COMP_CODE_BASE + comp_pc, po = c_loops[c_lsp].exit_patch;
            comp_out[po]=ea>>24; comp_out[po+1]=ea>>16; comp_out[po+2]=ea>>8; comp_out[po+3]=ea;
        }
        return;
    }
    if (c_kw("REPEAT")) {
        if (c_lsp < 16) { c_loops[c_lsp].is_rep = 1; c_loops[c_lsp].start_pc = comp_pc; c_loops[c_lsp].exit_patch = 0; c_lsp++; }
        return;
    }
    if (c_kw("UNTIL")) {
        if (c_lsp > 0 && c_loops[c_lsp - 1].is_rep) {
            c_lsp--;
            uint32_t ep = 0;
            comp_cond_jump_false(&ep);
            uint32_t target = COMP_CODE_BASE + c_loops[c_lsp].start_pc;
            comp_out[ep]=target>>24; comp_out[ep+1]=target>>16; comp_out[ep+2]=target>>8; comp_out[ep+3]=target;
        }
        return;
    }
    if (c_kw("SWAP")) {
        c_skip(); char a = *cp; if (a>='a'&&a<='z') a-=32; cp++; c_skip(); if (*cp==',') cp++; c_skip();
        char b = *cp; if (b>='a'&&b<='z') b-=32; cp++;
        if (a>='A'&&a<='Z'&&b>='A'&&b<='Z') {
            uint32_t va = COMP_VARS_BASE + (uint32_t)(a-'A')*4, vb = COMP_VARS_BASE + (uint32_t)(b-'A')*4;
            m68k_push_mem(va); m68k_push_mem(vb); m68k_pop_mem(va); m68k_pop_mem(vb);
        }
        return;
    }
    if (c_kw("BRIGHT"))  { comp_expr(); m68k_jsr((void*)rt_bright); m68k_add_sp(4); return; }
    if (c_kw("INVERSE")) { comp_expr(); m68k_jsr((void*)rt_inverse); m68k_add_sp(4); return; }
    if (c_kw("RANDOMIZE") || c_kw("RAND")) { c_skip(); if (*cp && *cp != ':') comp_expr(); else m68k_push_imm(0); m68k_jsr((void*)rt_rand); m68k_add_sp(4); return; }
    if (c_kw("PLAY")) {
        uint32_t sa[3] = {0, 0, 0};
        for (int k = 0; k < 3; k++) {
            c_skip();
            if (*cp == '"') { cp++; const char *st = cp; int sl = 0; while (*cp && *cp != '"') { cp++; sl++; } if (*cp == '"') cp++; sa[k] = comp_store_str(st, sl); }
            c_skip(); if (*cp == ',') cp++; else break;
        }
        m68k_push_imm((int32_t)sa[2]); m68k_push_imm((int32_t)sa[1]); m68k_push_imm((int32_t)sa[0]);
        m68k_jsr((void*)rt_play); m68k_add_sp(12); return;
    }
    if (c_kw("GOTO") || (c_kw("GO") && c_kw("TO"))) { c_skip(); uint16_t ln=0; while (*cp>='0'&&*cp<='9') { ln=ln*10+(*cp-'0'); cp++; } emit16(0x4EF9); if (c_fix_cnt<512) { c_fixups[c_fix_cnt].patch_ofs=comp_pc; c_fixups[c_fix_cnt].target_line=ln; c_fix_cnt++; } emit32(0); return; }
    if (c_kw("GOSUB") || (c_kw("GO") && c_kw("SUB"))) { c_skip(); uint16_t ln=0; while (*cp>='0'&&*cp<='9') { ln=ln*10+(*cp-'0'); cp++; } emit16(0x4EB9); if (c_fix_cnt<512) { c_fixups[c_fix_cnt].patch_ofs=comp_pc; c_fixups[c_fix_cnt].target_line=ln; c_fix_cnt++; } emit32(0); return; }
    if (c_kw("RETURN")) { emit16(0x4E75); return; }
    if (c_kw("STOP") || c_kw("END")) { emit16(0x4CDF); emit16(0x7CFC); emit16(0x4E75); return; }
    if (c_kw("FOR")) {
        c_skip(); char ch = *cp; if (ch>='a'&&ch<='z') ch-=32; cp++; c_skip(); if (*cp=='=') cp++;
        uint32_t va = COMP_VARS_BASE + (uint32_t)(ch-'A')*4; comp_expr(); m68k_pop_mem(va); c_kw("TO");
        if (c_str_pool + 8 > COMP_VARS_BASE) { comp_err = 1; return; }
        uint32_t la = c_str_pool; c_str_pool += 4; uint32_t sa = c_str_pool; c_str_pool += 4;
        comp_expr(); m68k_pop_mem(la);
        if (c_kw("STEP")) { comp_expr(); m68k_pop_mem(sa); } else { m68k_push_imm(65536); m68k_pop_mem(sa); }
        if (c_fsp < 16) { c_fors[c_fsp].var=ch; c_fors[c_fsp].loop_pc=comp_pc; c_fors[c_fsp].lim_addr=la; c_fors[c_fsp].step_addr=sa; c_fsp++; }
        return;
    }
    if (c_kw("NEXT")) {
        c_skip(); if ((*cp>='A'&&*cp<='Z')||(*cp>='a'&&*cp<='z')) cp++;
        if (c_fsp > 0) {
            c_fsp--; CompFor *f = &c_fors[c_fsp]; uint32_t va = COMP_VARS_BASE + (uint32_t)(f->var-'A')*4;
            m68k_push_mem(va); m68k_push_mem(f->step_addr); m68k_pop_d0(); emit16(0xD197); m68k_pop_mem(va);
            m68k_push_mem(f->step_addr); m68k_pop_d0(); emit16(0x4A80);
            emit16(0x6B14); /* BMI.S +20 -> к отрицательному STEP (20 байт до ветки <0) */
            m68k_push_mem(va); m68k_pop_d0(); emit16(0xB0B9); emit32(f->lim_addr);
            emit16(0x6E14); /* BGT.S +20 -> выход (6 + 12 + 2 = 20 байт) */
            emit16(0x4EF9); emit32(COMP_CODE_BASE + f->loop_pc);
            m68k_push_mem(va); m68k_pop_d0(); emit16(0xB0B9); emit32(f->lim_addr);
            emit16(0x6D06); /* BLT.S +6 -> выход (6 байт) */
            emit16(0x4EF9); emit32(COMP_CODE_BASE + f->loop_pc);
        }
        return;
    }
    if (c_kw("IF")) {
        uint32_t patches[4]; int pcnt = 0; comp_cond_jump_false(&patches[pcnt++]);
        while (c_kw("AND") && pcnt < 4) comp_cond_jump_false(&patches[pcnt++]);
        c_kw("THEN"); c_skip();
        if (*cp >= '0' && *cp <= '9') {
            uint16_t ln = 0; while (*cp >= '0' && *cp <= '9') { ln = ln * 10 + (*cp - '0'); cp++; }
            emit16(0x4EF9); if (c_fix_cnt < 512) { c_fixups[c_fix_cnt].patch_ofs = comp_pc; c_fixups[c_fix_cnt].target_line = ln; c_fix_cnt++; } emit32(0);
        } else {
            while (*cp) { comp_stmt(); c_skip(); if (*cp == ':') { cp++; continue; } break; }
        }
        uint32_t ea = COMP_CODE_BASE + comp_pc;
        for (int i = 0; i < pcnt; i++) { uint32_t po = patches[i]; comp_out[po]=ea>>24; comp_out[po+1]=ea>>16; comp_out[po+2]=ea>>8; comp_out[po+3]=ea; }
        return;
    }
    c_kw("LET"); c_skip(); char ch = *cp;
    if ((ch>='A'&&ch<='Z')||(ch>='a'&&ch<='z')) {
        if (ch>='a'&&ch<='z') ch-=32; cp++; c_skip();
        if (*cp == '(') {
            int aid = comp_arr_id(ch); cp++; comp_expr(); c_skip(); if (*cp==')') cp++; c_skip(); if (*cp=='=') cp++; comp_expr();
            emit16(0x221F); m68k_pop_d0(); emit16(0xE088); emit16(0xE088); emit16(0xE588);
            emit16(0x207C); emit32(COMP_ARRS_BASE + (uint32_t)aid * 2560); emit16(0x2181); emit16(0x0800); return;
        } else if (*cp == '=' || *cp == ' ') {
            if (*cp=='=') cp++; comp_expr(); m68k_pop_mem(COMP_VARS_BASE + (uint32_t)(ch-'A')*4); return;
        }
        cp--; /* Многобуквенная или строковая переменная (OX, A$) -> в универсальный раннер */
    }
    /* Fallback: любой сложный оператор BASIC (READ, DATA, INPUT, DRAW, A$, многобуквенные переменные) */
    {
        const char *rem_s = cp;
        int len = 0; while (rem_s[len]) len++;
        uint32_t saddr = comp_store_str(rem_s, len);
        m68k_push_imm((int32_t)saddr);
        m68k_jsr((void*)rt_exec_rom_line);
        m68k_add_sp(4);
        while (*cp) cp++;
    }
}

void compile_basic_to_bin(const char *out_name) {
    if (prog_cnt == 0) { print("No BASIC program!\n"); return; }
    comp_out = (uint8_t *)COMP_CODE_BASE; comp_pc = 0; c_lbl_cnt = 0; c_fix_cnt = 0; c_fsp = 0; c_lsp = 0; comp_arr_cnt = 0; c_str_pool = COMP_CODE_BASE + 0x10000; comp_err = 0;
    emit16(0x48E7); emit16(0x3F3E); m68k_jsr((void*)reset_data); m68k_jsr((void*)rt_init_screen); emit16(0x207C); emit32(COMP_VARS_BASE); emit16(0x303C); emit16(5200); emit16(0x4298); emit16(0x51C8); emit16(0xFFFC);
    for (int i = 0; i < prog_cnt && !comp_err; i++) {
        if (c_lbl_cnt < 512) { c_labels[c_lbl_cnt].line_num = prog[i].num; c_labels[c_lbl_cnt].code_ofs = comp_pc; c_lbl_cnt++; }
        cp = prog[i].text; c_skip(); if (*cp >= '0' && *cp <= '9') { while (*cp >= '0' && *cp <= '9') cp++; c_skip(); } while (*cp && !comp_err) { comp_stmt(); c_skip(); if (*cp == ':') { cp++; continue; } break; }
    }
    emit16(0x4CDF); emit16(0x7CFC); emit16(0x4E75);
    for (int f = 0; f < c_fix_cnt; f++) {
        uint32_t t = COMP_CODE_BASE + comp_pc - 6;
        for (int l = 0; l < c_lbl_cnt; l++) if (c_labels[l].line_num >= c_fixups[f].target_line) { t = COMP_CODE_BASE + c_labels[l].code_ofs; break; }
        uint32_t po = c_fixups[f].patch_ofs; comp_out[po]=t>>24; comp_out[po+1]=t>>16; comp_out[po+2]=t>>8; comp_out[po+3]=t;
    }
    if (comp_err) { print("Compile error: program too large\n"); return; }
    scpy((char *)0x1A0000, out_name, 64); DISK_DEV = 1; TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = COMP_CODE_BASE; TAPE_LEN = c_str_pool - COMP_CODE_BASE; tape_exec(1);
    print("M68000 COMPILE OK! Code: "); print_int((int32_t)comp_pc); print(" bytes -> "); print(out_name); print("\n");
}
#endif
