#ifndef BASIC_IO_H
#define BASIC_IO_H
#include "basic_core.h"
#include "compiler.h"
#include "fat16.h"

void parse_filename(char *out, int max_n) {
    skip_sp();
    if (is_str_expr()) { eval_str(out, max_n); return; }
    int i = 0;
    while (*p && *p != ' ' && *p != ':' && i < max_n - 1) out[i++] = *p++;
    out[i] = 0;
}

#define TAPE_STRIPE (*(volatile uint8_t *)0xF00005)
void tape_flash(void) {
volatile uint32_t *fc = (volatile uint32_t *)0xF00028;
TAPE_STRIPE = 1;
*(volatile uint16_t *)0xF00700 = 850;
*(volatile uint16_t *)0xF00702 = 15;
uint32_t t0 = *fc;
for (volatile uint32_t g = 0; g < 4000000UL && (*fc - t0) < 15; g++) {}
TAPE_STRIPE = 2;
*(volatile uint16_t *)0xF00700 = 420;
*(volatile uint16_t *)0xF00702 = 35;
t0 = *fc;
for (volatile uint32_t g = 0; g < 9000000UL && (*fc - t0) < 35; g++) {}
TAPE_STRIPE = 0;
*(volatile uint16_t *)0xF00702 = 0;
*(volatile uint16_t *)0xF00700 = 0;
}

void do_save(uint8_t dev) {
    char name[64]; parse_filename(name, 64);
    if (!name[0]) return;
    char *nbuf = (char *)0x1A0000; char *tbuf = (char *)LOAD_BUF_BASE;
    scpy(nbuf, name, 64);
    int pos = 0;
    for (int i = 0; i < prog_cnt; i++) {
        char num_s[16]; int_to_buf(prog[i].num, num_s);
        int nlen = slen(num_s), tlen = slen(prog[i].text);
        if ((uint32_t)pos + (uint32_t)nlen + 1u + (uint32_t)tlen + 1u >= LOAD_BUF_MAX) {
            print("Program too large\n");
            return;
        }
        for (int j = 0; num_s[j]; j++) tbuf[pos++] = num_s[j];
        tbuf[pos++] = 32;
        for (int j = 0; prog[i].text[j]; j++) tbuf[pos++] = prog[i].text[j];
        tbuf[pos++] = 10;
    }
    tbuf[pos] = 0; DISK_DEV = dev;
    if (dev == 0) tape_flash();
    TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = LOAD_BUF_BASE; TAPE_LEN = pos; tape_exec(1);
}

void do_load(uint8_t dev) {
    char name[64]; parse_filename(name, 64);
    if (!name[0]) return;
    char *nbuf = (char *)0x1A0000; char *tbuf = (char *)LOAD_BUF_BASE;
    scpy(nbuf, name, 64); DISK_DEV = dev;
    if (dev == 0) tape_flash();
    /* Disk images may be served by the ALT-DOS file service (newly DSAVEd
     * files) or live in boot.vhd.  Try the service first, then fall back to
     * the FAT16 reader when the service cannot find the file. */
    TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = LOAD_BUF_BASE; TAPE_LEN = 0; tape_exec(2);
    if (TAPE_LEN == 0xFFFFFFFF && dev == 1 && (SD_CTRL & 2)) {
        /* The file service appends .BAS to extension-less disk names; do the
         * same for the FAT16 fallback so both paths resolve the same file. */
        const char *base = name;
        for (const char *q = name; *q; q++) if (*q == '/' || *q == '\\') base = q + 1;
        int has_dot = 0;
        for (const char *q = base; *q; q++) if (*q == '.') { has_dot = 1; break; }
        char fnbuf[68];
        scpy(fnbuf, name, 64);
        if (!has_dot) scat(fnbuf, ".BAS", 68);
        TAPE_LEN = fat16_load_file(fnbuf, (uint8_t *)tbuf, LOAD_BUF_MAX, 0);
    }
    if (TAPE_LEN != 0xFFFFFFFF) {
        if (TAPE_LEN > LOAD_BUF_MAX) { print("File too large\n"); return; }
        tbuf[TAPE_LEN] = 0;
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

static int basic_io_stmt(void) {
    const char *start_p = p;
    if (match_kw("BLOAD")) {
        char name[64]; parse_filename(name, 64); skip_sp(); if (*p == 44) p++;
        uint32_t addr = (uint32_t)(eval_expr() >> 16);
        if (name[0] && addr >= 0x100000 && addr < 0x500000 && !(addr >= 0x1F8000 && addr < 0x200000)) {
            scpy((char *)0x1A0000, name, 64); DISK_DEV = 1;
            TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = addr; tape_exec(2);
        }
    }
    else if (match_kw("POKE")) {
        uint32_t a = (uint32_t)eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        uint8_t v = (uint8_t)(eval_expr() >> 16); *(volatile uint8_t *)a = v;
    }
    else if (match_kw("DPOKE")) {
        uint32_t a = ((uint32_t)eval_expr() >> 16) & ~1UL; skip_sp(); if (*p == 44) p++;
        uint16_t v = (uint16_t)(eval_expr() >> 16); *(volatile uint16_t *)a = v;
    }
    else if (match_kw("LPOKE")) {
        uint32_t a = ((uint32_t)eval_expr() >> 16) & ~1UL; skip_sp(); if (*p == 44) p++;
        uint32_t v = (uint32_t)eval_expr() >> 16; if (a >= 0x100000) *(volatile uint32_t *)a = v;
    }
    else if (match_kw("OUT")) { uint32_t pt = (uint32_t)(eval_expr() >> 16); skip_sp(); if (*p == 44) p++; uint8_t vl = (uint8_t)(eval_expr() >> 16); if ((pt & 0xFF) == 0xFE) BORDER_COLOR = vl & 7; else *(volatile uint8_t *)(0xF00000 + (pt & 0xFFFF)) = vl; }
 else if (match_kw("COPY")) { scpy((char *)0x1A0000, "SCRDUMP.RAW", 16); DISK_DEV = 1; TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = (uint32_t)(uintptr_t)vram; TAPE_LEN = 307200; tape_exec(1); }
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
            char *tbuf = (char *)LOAD_BUF_BASE;
            scpy((char *)0x1A0000, name, 64); DISK_DEV = 1; TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = LOAD_BUF_BASE; tape_exec(2);
            if (TAPE_LEN != 0xFFFFFFFF && TAPE_LEN <= LOAD_BUF_MAX) {
                tbuf[TAPE_LEN] = 0; cls(); print(tbuf); print("\nPress any key..."); while (!KEY_IN) {}
            } else if (TAPE_LEN != 0xFFFFFFFF) print("File too large\n");
            else print("Disk file not found\n");
        }
    }
    else if (match_kw("DIR")) {
        if (!(SD_CTRL & 2)) { print("No SD/VHD mounted\n"); return 1; }
        fat16_list_dir((char *)LOAD_BUF_BASE, LOAD_BUF_MAX);
        cls(); print("=== ALT-DOS 68 [DISK A:] ===\n"); print((char *)LOAD_BUF_BASE);
        print("\nPress any key..."); while (!KEY_IN) {}
    }
    else if (match_kw("CAT")) {
        *(volatile char *)LOAD_BUF_BASE = 0;
        *(volatile char *)0x1A0000 = 0; TAPE_NAME_PTR = 0x1A0000; DISK_DEV = 0; TAPE_BUF_PTR = LOAD_BUF_BASE; tape_exec(3);
        cls(); print("=== VIRTUAL TAPE [T:] ===\n"); print((char *)LOAD_BUF_BASE);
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
        if (!host[0]) { print("Usage: PING \"host\"\n"); return 1; }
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
        if (!host[0]) { print("Usage: NSLOOKUP host\n"); return 1; }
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
    else if (match_kw("MERGE") || match_kw("DMERGE")) {
        uint8_t dev = (*(p - 6) == 'D' || *(p - 6) == 'd') ? 1 : 0; char name[64]; parse_filename(name, 64);
        if (name[0]) {
            char *nbuf = (char *)0x1A0000, *tbuf = (char *)LOAD_BUF_BASE; scpy(nbuf, name, 64); DISK_DEV = dev; if (dev == 0) tape_flash();
            TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = LOAD_BUF_BASE; tape_exec(2);
            if (TAPE_LEN != 0xFFFFFFFF) {
                if (TAPE_LEN > LOAD_BUF_MAX) { print("File too large\n"); return 1; }
                tbuf[TAPE_LEN] = 0; char *s2 = tbuf;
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
        if (name[0]) { scpy((char *)0x1A0000, name, 64); DISK_DEV = dev; if (dev == 0) tape_flash(); TAPE_NAME_PTR = 0x1A0000; TAPE_BUF_PTR = LOAD_BUF_BASE; tape_exec(2); print((TAPE_LEN != 0xFFFFFFFF) ? "OK\n" : "Verify error\n"); }
    }
    return p != start_p;
}

#endif
