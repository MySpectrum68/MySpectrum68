#ifndef DATA_H
#define DATA_H
#include "video.h"

#define KEY_IN (*(volatile uint8_t *)0xF00900)

/* ---- Hardware register map (single source for firmware headers) ---------- */
/* File / tape extended bus: 0xF00910..0xF0091F */
#define TAPE_NAME_PTR  (*(volatile uint32_t *)0xF00910)
#define TAPE_BUF_PTR   (*(volatile uint32_t *)0xF00914)
#define TAPE_LEN       (*(volatile uint32_t *)0xF00918)
#define TAPE_CMD       (*(volatile uint16_t *)0xF0091C)
#define DISK_DEV       (*(volatile uint8_t  *)0xF0091F)

/* Network bridge: 0xF00920..0xF0092F */
#define NET_HOST_PTR   (*(volatile uint32_t *)0xF00920)
#define NET_PORT       (*(volatile uint16_t *)0xF00924)
#define NET_BUF_PTR    (*(volatile uint32_t *)0xF00926)
#define NET_LEN        (*(volatile uint32_t *)0xF0092A)
#define NET_STATUS     (*(volatile uint8_t  *)0xF0092E)
#define NET_CMD        (*(volatile uint8_t  *)0xF0092F)

/* BASIC / compiler streaming output buffer in extended RAM. */
#define f_out_name     ((char *)0x1AF000)
#define f_out_len      (*(volatile uint32_t *)0x1AF040)
#define f_out_open     (*(volatile int *)0x1AF044)
#define FILE_OUT_BUF   ((char *)0x1B0000)

/* Large scratch buffer in extended DDR RAM.  BASIC file commands keep their
 * data here, out of the f_out_* / FILE_OUT_BUF area; run_disk_bin() also uses
 * it as a bounded staging area before copying a .BIN to 0x1C0000. */
#define LOAD_BUF_BASE  0x400000UL
#define LOAD_BUF_MAX   0x1F0000UL


#define FP_SHIFT 16
#define FP_ONE   65536

static inline int32_t fp_mul(int32_t a, int32_t b) {
    int neg = 0;
    uint32_t ua = (a < 0) ? (neg ^= 1, (uint32_t)-a) : (uint32_t)a;
    uint32_t ub = (b < 0) ? (neg ^= 1, (uint32_t)-b) : (uint32_t)b;
    uint32_t ahi = ua >> 16, alo = ua & 0xFFFF;
    uint32_t bhi = ub >> 16, blo = ub & 0xFFFF;
    uint32_t res = ((ahi * bhi) << 16) + (ahi * blo) + (alo * bhi) + ((alo * blo) >> 16);
    return neg ? -(int32_t)res : (int32_t)res;
}

int32_t fp_div(int32_t a, int32_t b) {
    if (b == 0) return 0;
    int neg = 0;
    uint32_t ua = (a < 0) ? (neg ^= 1, (uint32_t)-a) : (uint32_t)a;
    uint32_t ub = (b < 0) ? (neg ^= 1, (uint32_t)-b) : (uint32_t)b;
    uint32_t q = 0, r = 0;
    for (int i = 47; i >= 0; i--) {
        uint32_t bit = (i >= 16) ? ((ua >> (i - 16)) & 1U) : 0U;
        r = (r << 1) | bit;
        if (r >= ub) {
            r -= ub;
            if (i < 32) q |= (1U << i);
        }
    }
    return neg ? -(int32_t)q : (int32_t)q;
}

int32_t fp_sin(int32_t x) {
    const int32_t PI      = 205887;
    const int32_t TWO_PI  = 411775;
    const int32_t HALF_PI = 102944;
    while (x > PI)  x -= TWO_PI;
    while (x < -PI) x += TWO_PI;
    int sign = 1;
    if (x < 0) { x = -x; sign = -1; }
    if (x > HALF_PI) x = PI - x;
    if (x < 0) x = 0;
    int32_t x2 = fp_mul(x, x);
    int32_t x3 = fp_mul(x2, x);
    int32_t x5 = fp_mul(x3, x2);
    int32_t x7 = fp_mul(x5, x2);
    int32_t res = x - fp_mul(x3, 10923) + fp_mul(x5, 546) - fp_mul(x7, 13);
    if (res > 65536) res = 65536;
    return sign * res;
}

int32_t fp_cos(int32_t x) {
    return fp_sin(x + 102944);
}

int32_t fp_sqr(int32_t n) {
    if (n <= 0) return 0;
    uint32_t hi = (uint32_t)n >> 16;
    uint32_t lo = (uint32_t)n << 16;
    uint32_t root = 0, rem_hi = 0;
    for (int i = 0; i < 32; i++) {
        rem_hi = (rem_hi << 2) | (hi >> 30);
        hi = (hi << 2) | (lo >> 30);
        lo <<= 2;
        root <<= 1;
        uint32_t test = (root << 1) + 1;
        if (rem_hi >= test) { rem_hi -= test; root++; }
    }
    return (int32_t)root;
}

int32_t buf_to_fp(const char *s) {
    while (*s == ' ') s++;
    int neg = 0; if (*s == '-') { neg = 1; s++; }
    int32_t ip = 0;
    while (*s >= '0' && *s <= '9') { ip = ip * 10 + (*s - '0'); s++; }
    int32_t fp = 0;
    if (*s == '.') {
        s++;
        uint32_t num = 0, den = 1;
        while (*s >= '0' && *s <= '9') {
            if (den < 100000) { num = num * 10 + (*s - '0'); den *= 10; }
            s++;
        }
        fp = (int32_t)(((num << 8) / den) << 8);
    }
    int32_t res = (ip << 16) + fp;
    return neg ? -res : res;
}

#define MAX_VARS  128
#define MAX_SVARS 64
#define MAX_ARRS  32

char svars[MAX_SVARS][256];
char svar_names[MAX_SVARS][16];
int svar_cnt = 26;

typedef struct {
    int active;
    int dims;
    int d1;
    int d2;
    int32_t *ptr;
} ArrayDesc;

ArrayDesc arrays[MAX_ARRS];
char arr_names[MAX_ARRS][16];
int arr_cnt = 26;

int32_t *array_heap = (int32_t *)0x170000;
uint32_t rnd_seed = 0x12345678UL;

void reset_data(void) {
    memset(svars, 0, sizeof(svars));
    memset(svar_names, 0, sizeof(svar_names));
    svar_cnt = 26;
    memset(arrays, 0, sizeof(arrays));
    memset(arr_names, 0, sizeof(arr_names));
    arr_cnt = 26;
    array_heap = (int32_t *)0x170000;
}

int32_t fn_rnd(int32_t max_val) {
    rnd_seed = rnd_seed * 1664525UL + 1013904223UL;
    if (max_val <= 1) return 0;
    return (int32_t)((rnd_seed >> 8) % (uint32_t)max_val);
}

int32_t fn_sqr(int32_t n) {
    if (n <= 0) return 0;
    uint32_t x = n, y = (x + 1) >> 1;
    while (y < x) { x = y; y = (x + (uint32_t)n / x) >> 1; }
    return (int32_t)x;
}

int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }

int seq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return (*a == 0 && *b == 0);
}

void scpy(char *d, const char *s, int max_n) {
    int i = 0;
    while (s[i] && i < max_n - 1) { d[i] = s[i]; i++; }
    d[i] = 0;
}

void scat(char *d, const char *s, int max_n) {
    int i = slen(d), j = 0;
    while (s[j] && i < max_n - 1) { d[i++] = s[j++]; }
    d[i] = 0;
}

void int_to_buf(int32_t v, char *buf) {
    char tmp[16]; int i = 0, p = 0; uint32_t u;
    if (v < 0) { buf[p++] = '-'; u = 0u - (uint32_t)v; } else u = (uint32_t)v;
    if (u == 0) { buf[p++] = '0'; buf[p] = 0; return; }
    while (u > 0) { tmp[i++] = '0' + (u % 10); u /= 10; }
    while (i > 0) buf[p++] = tmp[--i];
    buf[p] = 0;
}

int32_t buf_to_int(const char *s) {
    while (*s == ' ') s++;
    int neg = 0; if (*s == '-') { neg = 1; s++; }
    int32_t v = 0;
    while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); s++; }
    return neg ? -v : v;
}
int run_disk_bin(const char *fname);

static inline void tape_exec(uint8_t cmd) {
    *(volatile uint16_t *)0xF0091C = (uint16_t)cmd;
    for (volatile uint32_t tw = 0; tw < 2000000UL && (*(volatile uint16_t *)0xF0091C == 1 || *(volatile uint16_t *)0xF0091C == (uint16_t)cmd); tw++) {}
}
static inline void net_exec(uint8_t cmd) {
    *(volatile uint8_t *)0xF0092F = cmd;
    for (volatile uint32_t nw = 0; nw < 3000000UL && *(volatile uint8_t *)0xF0092F == cmd; nw++) {}
}
#endif
