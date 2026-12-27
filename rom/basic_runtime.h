#ifndef BASIC_RUNTIME_H
#define BASIC_RUNTIME_H
#include "basic_core.h"
#include "basic_io.h"
#include "basic_gfx.h"
#include "basic_sound.h"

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

/* Execute from the current run_pc.  RUN and CONTINUE share this loop; keeping
 * the loop only inside the RUN command made CONTINUE unable to resume. */
void run_basic_from_current(void) {
    while (run_pc >= 0 && run_pc < prog_cnt) {
        int cur = run_pc++;
        exec_line_seq(prog[cur].text);
        if (KEY_IN == 27) { cont_pc = run_pc; print("BREAK\n"); break; }
    }
    run_pc = -1;
}

static int renum_match_kw(const char *s, const char *kw) {
    int k = 0;
    while (kw[k]) {
        if (up(s[k]) != kw[k]) return 0;
        k++;
    }
    return !is_id_char(s[k]);
}

static int renum_add(char *dst, int *di, char c) {
    if (*di >= 127) return 0;
    dst[(*di)++] = c;
    return 1;
}

static int renum_add_num(char *dst, int *di, uint16_t n) {
    char tmp[8]; int k = 0;
    if (n == 0) tmp[k++] = '0';
    while (n) { tmp[k++] = (char)('0' + n % 10); n /= 10; }
    while (k > 0) if (!renum_add(dst, di, tmp[--k])) return 0;
    return 1;
}

static int renum_lookup(uint32_t n, const uint16_t *oldn, const uint16_t *newn, int cnt) {
    for (int i = 0; i < cnt; i++) if ((uint32_t)oldn[i] == n) return (int)newn[i];
    return -1;
}

/* Copy a numeric target, replacing it when its old line number exists. */
static int renum_target(const char *src, int *pi, char *dst, int *di,
                        const uint16_t *oldn, const uint16_t *newn, int cnt) {
    int start = *pi;
    uint32_t v = 0;
    while (src[*pi] >= '0' && src[*pi] <= '9') {
        if (v <= 65535u) v = v * 10u + (uint32_t)(src[*pi] - '0');
        (*pi)++;
    }
    if (*pi == start) return 1;
    int found = (v <= 65535u) ? renum_lookup(v, oldn, newn, cnt) : -1;
    if (found >= 0) return renum_add_num(dst, di, (uint16_t)found);
    for (int k = start; k < *pi; k++) if (!renum_add(dst, di, src[k])) return 0;
    return 1;
}

/* Rewrite one program line.  Returns 0 when the result would exceed 127 chars. */
static int renum_line_text(const char *src, char *dst,
                           const uint16_t *oldn, const uint16_t *newn, int cnt) {
    int i = 0, di = 0, in_q = 0, at_start = 1, on_stmt = 0;
    while (src[i]) {
        char c = src[i];
        if (in_q) {
            if (!renum_add(dst, &di, c)) return 0;
            if (c == '"') in_q = 0;
            i++;
            continue;
        }
        if (c == '"') {
            if (!renum_add(dst, &di, c)) return 0;
            in_q = 1; at_start = 0; i++;
            continue;
        }
        if (c == ':') {
            if (!renum_add(dst, &di, c)) return 0;
            i++; at_start = 1; on_stmt = 0;
            continue;
        }
        if (c == ' ' || c == '\t') {
            if (!renum_add(dst, &di, c)) return 0;
            i++;
            continue;
        }
        int boundary = (i == 0 || !is_id_char(src[i - 1]));
        if (boundary && renum_match_kw(src + i, "REM")) {
            while (src[i]) if (!renum_add(dst, &di, src[i++])) return 0;
            break;
        }
        if (boundary && renum_match_kw(src + i, "DATA")) {
            while (src[i]) if (!renum_add(dst, &di, src[i++])) return 0;
            break;
        }
        if (boundary && renum_match_kw(src + i, "GOSUB")) {
            for (int k = 0; k < 5; k++) if (!renum_add(dst, &di, src[i++])) return 0;
            while (src[i] == ' ') if (!renum_add(dst, &di, src[i++])) return 0;
            if (!renum_target(src, &i, dst, &di, oldn, newn, cnt)) return 0;
            if (on_stmt) {
                for (;;) {
                    while (src[i] == ' ') if (!renum_add(dst, &di, src[i++])) return 0;
                    if (src[i] != ',') break;
                    if (!renum_add(dst, &di, src[i++])) return 0;
                    while (src[i] == ' ') if (!renum_add(dst, &di, src[i++])) return 0;
                    if (!renum_target(src, &i, dst, &di, oldn, newn, cnt)) return 0;
                }
            }
            at_start = 0;
            continue;
        }
        if (boundary && renum_match_kw(src + i, "GOTO")) {
            for (int k = 0; k < 4; k++) if (!renum_add(dst, &di, src[i++])) return 0;
            while (src[i] == ' ') if (!renum_add(dst, &di, src[i++])) return 0;
            if (!renum_target(src, &i, dst, &di, oldn, newn, cnt)) return 0;
            if (on_stmt) {
                for (;;) {
                    while (src[i] == ' ') if (!renum_add(dst, &di, src[i++])) return 0;
                    if (src[i] != ',') break;
                    if (!renum_add(dst, &di, src[i++])) return 0;
                    while (src[i] == ' ') if (!renum_add(dst, &di, src[i++])) return 0;
                    if (!renum_target(src, &i, dst, &di, oldn, newn, cnt)) return 0;
                }
            }
            at_start = 0;
            continue;
        }
        if (boundary && renum_match_kw(src + i, "GO")) {
            if (!renum_add(dst, &di, src[i++])) return 0;
            if (!renum_add(dst, &di, src[i++])) return 0;
            while (src[i] == ' ') if (!renum_add(dst, &di, src[i++])) return 0;
            int is_go = 0;
            if (renum_match_kw(src + i, "TO")) {
                if (!renum_add(dst, &di, src[i++])) return 0;
                if (!renum_add(dst, &di, src[i++])) return 0;
                is_go = 1;
            } else if (renum_match_kw(src + i, "SUB")) {
                if (!renum_add(dst, &di, src[i++])) return 0;
                if (!renum_add(dst, &di, src[i++])) return 0;
                if (!renum_add(dst, &di, src[i++])) return 0;
                is_go = 1;
            }
            if (is_go) {
                while (src[i] == ' ') if (!renum_add(dst, &di, src[i++])) return 0;
                if (!renum_target(src, &i, dst, &di, oldn, newn, cnt)) return 0;
                if (on_stmt) {
                    for (;;) {
                        while (src[i] == ' ') if (!renum_add(dst, &di, src[i++])) return 0;
                        if (src[i] != ',') break;
                        if (!renum_add(dst, &di, src[i++])) return 0;
                        while (src[i] == ' ') if (!renum_add(dst, &di, src[i++])) return 0;
                        if (!renum_target(src, &i, dst, &di, oldn, newn, cnt)) return 0;
                    }
                }
            }
            at_start = 0;
            continue;
        }
        if (boundary && renum_match_kw(src + i, "THEN")) {
            for (int k = 0; k < 4; k++) if (!renum_add(dst, &di, src[i++])) return 0;
            while (src[i] == ' ') if (!renum_add(dst, &di, src[i++])) return 0;
            if (!renum_target(src, &i, dst, &di, oldn, newn, cnt)) return 0;
            at_start = 0;
            continue;
        }
        if (boundary && renum_match_kw(src + i, "RESTORE")) {
            for (int k = 0; k < 7; k++) if (!renum_add(dst, &di, src[i++])) return 0;
            while (src[i] == ' ') if (!renum_add(dst, &di, src[i++])) return 0;
            if (!renum_target(src, &i, dst, &di, oldn, newn, cnt)) return 0;
            at_start = 0;
            continue;
        }
        if (boundary && at_start && renum_match_kw(src + i, "ON")) {
            if (!renum_add(dst, &di, src[i++])) return 0;
            if (!renum_add(dst, &di, src[i++])) return 0;
            on_stmt = 1; at_start = 0;
            continue;
        }
        if (!renum_add(dst, &di, c)) return 0;
        i++; at_start = 0;
    }
    dst[di] = 0;
    return 1;
}

void exec_stmt(const char *str) {
    p = str; skip_sp();
    if (!*p || match_kw("REM")) { next_stmt_ptr = 0; return; }

    if (basic_io_stmt()) return;
    if (basic_sound_stmt()) return;
    if (basic_gfx_stmt()) return;

    if (match_kw("DATA")) {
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
                vars[v] = buf_to_fp(inbuf);
            }
            skip_sp();
            if (*p == ',') p++; else break;
        }
    }
    else if (match_kw("STOP")) { cont_pc = run_pc; run_pc = prog_cnt; next_stmt_ptr = 0; }
    else if (match_kw("PAUSE")) {
        int32_t frames = eval_expr() >> 16;
        if (frames <= 0) { while (!KEY_IN) {} }
        else { for (int32_t f = 0; f < frames; f++) { if (KEY_IN) break; for (volatile uint32_t d = 0; d < 8500; d++) {} } }
    }
    else if (match_kw("RENUM")) {
        int32_t st = 10, sp = 10;
        skip_sp();
        if (*p >= 48 && *p <= 57) {
            st = eval_expr() >> 16; skip_sp();
            if (*p == 44) { p++; sp = eval_expr() >> 16; }
        }
        if (st <= 0 || sp <= 0 || (prog_cnt > 0 && st + (prog_cnt - 1) * sp > 65535)) {
            print("RENUM error\n");
            return;
        }
        static uint16_t oldn[MAX_LINES], newn[MAX_LINES];
        for (int i = 0; i < prog_cnt; i++) {
            oldn[i] = prog[i].num;
            newn[i] = (uint16_t)(st + i * sp);
        }
        char tmp[128];
        for (int i = 0; i < prog_cnt; i++) {
            if (!renum_line_text(prog[i].text, tmp, oldn, newn, prog_cnt)) {
                print("RENUM: line too long\n");
                return;
            }
        }
        for (int i = 0; i < prog_cnt; i++) {
            (void)renum_line_text(prog[i].text, tmp, oldn, newn, prog_cnt);
            scpy(prog[i].text, tmp, 128);
            prog[i].num = newn[i];
        }
    }
else if (match_kw("DELETE")) { int32_t l1 = eval_expr() >> 16, l2 = l1; skip_sp(); if (match_kw("TO") || *p == 44) { if (*p == 44) p++; l2 = eval_expr() >> 16; } int w = 0; for (int i = 0; i < prog_cnt; i++) { if (prog[i].num < l1 || prog[i].num > l2) prog[w++] = prog[i]; } prog_cnt = w; }
else if (match_kw("EXIT")) {
if (fsp > 0) { fsp--; int d = 1; while (run_pc < prog_cnt && d > 0) { const char *s = prog[run_pc++].text; while (*s == ' ' || (*s >= '0' && *s <= '9')) s++; if (is_kw_ahead(s, "FOR")) d++; else if (is_kw_ahead(s, "NEXT")) d--; } next_stmt_ptr = 0; }
else if (lsp > 0) { int rep = lstack[lsp - 1].is_repeat; lsp--; int d = 1; while (run_pc < prog_cnt && d > 0) { const char *s = prog[run_pc++].text; while (*s == ' ' || (*s >= '0' && *s <= '9')) s++; if (!rep && is_kw_ahead(s, "WHILE")) d++; else if (!rep && is_kw_ahead(s, "ENDWHILE")) d--; else if (rep && is_kw_ahead(s, "REPEAT")) d++; else if (rep && is_kw_ahead(s, "UNTIL")) d--; } next_stmt_ptr = 0; }
}
 else if (match_kw("CALL")) {
        uint32_t a = ((uint32_t)eval_expr() >> 16) & ~1UL;
        if (a) ((void (*)(void))a)();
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
        reset_vars(); scan_procs(); ql_fill = 0; spr_clear_all(); snd_stop_all(); fsp = 0; gsp = 0; lsp = 0; psp = 0; sel_sp = 0; cont_pc = -1; run_pc = 0;
        run_basic_from_current();
    }
    else if (match_kw("NEW")) { prog_cnt = 0; reset_vars(); memset(def_fns, 0, sizeof(def_fns)); fsp = 0; gsp = 0; lsp = 0; psp = 0; cont_pc = -1; cls(); }
    else if (match_kw("CLEAR")) { skip_sp(); if (*p && *p != ':') (void)eval_expr(); reset_vars(); spr_clear_all(); snd_stop_all(); fsp = 0; gsp = 0; lsp = 0; psp = 0; }
    else if (match_kw("CONTINUE") || match_kw("CONT")) {
        if (cont_pc >= 0 && cont_pc < prog_cnt) {
            run_pc = cont_pc; next_stmt_ptr = 0; cont_pc = -1;
            run_basic_from_current();
        } else print("No program to continue\n");
    }
    else if (match_kw("RANDOMIZE") || match_kw("RAND")) { skip_sp(); int32_t sd = (*p && *p != ':') ? (eval_expr() >> 16) : 0; if (!sd) sd = (int32_t)(*(volatile uint32_t *)0xF00008); fn_rnd(-(sd < 0 ? -sd : (sd ? sd : 1))); }
    else if (match_kw("SELECT")) {
match_kw("ON");
int32_t sv = eval_expr();
if (sel_sp < 16) { sel_stack[sel_sp] = sv; sel_matched[sel_sp] = 0; sel_sp++; }
}
else if (match_kw("CASE")) {
if (sel_sp > 0) {
int idx = sel_sp - 1;
if (match_kw("ELSE") || match_kw("REMAINDER")) {
if (sel_matched[idx]) { int d = 1; while (run_pc < prog_cnt && d > 0) { const char *s = prog[run_pc++].text; while (*s == ' ' || (*s >= '0' && *s <= '9')) s++; if (is_kw_ahead(s, "SELECT")) d++; else if (is_kw_ahead(s, "ENDSELECT")) d--; } }
else sel_matched[idx] = 1;
} else if (sel_matched[idx]) {
int d = 1; while (run_pc < prog_cnt && d > 0) { const char *s = prog[run_pc++].text; while (*s == ' ' || (*s >= '0' && *s <= '9')) s++; if (is_kw_ahead(s, "SELECT")) d++; else if (is_kw_ahead(s, "ENDSELECT")) d--; }
} else {
int hit = 0;
while (*p && *p != ':') { int32_t cv = eval_expr(); if (cv == sel_stack[idx]) hit = 1; skip_sp(); if (*p == 44) p++; else break; }
if (hit) { sel_matched[idx] = 1; }
else {
int d = 1;
while (run_pc < prog_cnt && d > 0) {
const char *s = prog[run_pc].text; while (*s == ' ' || (*s >= '0' && *s <= '9')) s++;
if (is_kw_ahead(s, "SELECT")) { d++; run_pc++; }
else if (is_kw_ahead(s, "ENDSELECT")) { d--; if (d > 0) run_pc++; }
else if (d == 1 && is_kw_ahead(s, "CASE")) break;
else run_pc++;
}
}
}
}
}
else if (match_kw("ENDSELECT") || (match_kw("END") && match_kw("SELECT"))) {
if (sel_sp > 0) sel_sp--;
}
else if (match_kw("LOCAL")) {
while (psp > 0) {
char vn[16]; int is_s = 0;
if (!parse_ident(vn, &is_s)) break;
if (!is_s && pstack[psp - 1].param_cnt < 8) {
int pv = resolve_var(vn); int pc2 = pstack[psp - 1].param_cnt++;
pstack[psp - 1].p_vars[pc2] = pv; pstack[psp - 1].old_vals[pc2] = vars[pv]; vars[pv] = 0;
}
skip_sp(); if (*p == 44) p++; else break;
}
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
    if (*ptr >= '0' && *ptr <= '9') { while (*ptr >= '0' && *ptr <= '9') ptr++; while (*ptr == ' ') ptr++; }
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
            if (si < 127) sub[si++] = *ptr;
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
#endif
