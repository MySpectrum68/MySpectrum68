#include <stdint.h>
#include <stddef.h>
void *memset(void *s, int c, size_t n) {
    unsigned char *p = (unsigned char *)s;
    while (n--) *p++ = (unsigned char)c;
    return s;
}
void *memcpy(void *dst, const void *src, size_t n) {
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    while (n--) *d++ = *s++;
    return dst;
}
uint32_t __mulsi3(uint32_t a, uint32_t b) {
    uint32_t r = 0;
    while (b) { if (b & 1) r += a; a <<= 1; b >>= 1; }
    return r;
}
uint32_t __udivsi3(uint32_t n, uint32_t d) {
    uint32_t q = 0, r = 0;
    for (int i = 31; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1);
        if (r >= d) { r -= d; q |= (1U << i); }
    }
    return q;
}
int32_t __divsi3(int32_t a, int32_t b) {
    int neg = 0; uint32_t ua = a, ub = b;
    if (a < 0) { neg = !neg; ua = -ua; }
    if (b < 0) { neg = !neg; ub = -ub; }
    uint32_t q = __udivsi3(ua, ub);
    return neg ? -(int32_t)q : (int32_t)q;
}
uint32_t __umodsi3(uint32_t a, uint32_t b) { return a - __udivsi3(a, b) * b; }
int32_t __modsi3(int32_t a, int32_t b) {
    int neg = (a < 0); uint32_t ua = neg ? -(uint32_t)a : (uint32_t)a;
    uint32_t ub = (b < 0) ? -(uint32_t)b : (uint32_t)b;
    uint32_t r = __umodsi3(ua, ub);
    return neg ? -(int32_t)r : (int32_t)r;
}
#include "data.h"
#include "video.h"
#include "mouse.h"
#include "browser.h"
void app_main(void) { TEXT_MODE = 0; vram = (uint8_t *)0x120000; fmode = 1; ink = 7; paper = 0; const char *arg = (const char *)0x1A0080; run_browser(arg[0] ? arg : "http://example.com"); }
