#include <stdint.h>
#include <stddef.h>
void *memset(void *d, int c, size_t n) { uint8_t *a = d; while (n--) *a++ = c; return d; }
void *memcpy(void *d, const void *s, size_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; return d; }
int32_t __mulsi3(int32_t a, int32_t b) { uint32_t ua = a, ub = b, r = 0; while (ub) { if (ub & 1) r += ua; ua <<= 1; ub >>= 1; } return (int32_t)r; }
int32_t __divsi3(int32_t a, int32_t b) { if (!b) return 0; int neg = (a < 0) ^ (b < 0); uint32_t ua = a < 0 ? -a : a, ub = b < 0 ? -b : b, q = 0, r = 0; for (int i = 31; i >= 0; i--) { r = (r << 1) | ((ua >> i) & 1); if (r >= ub) { r -= ub; q |= (1U << i); } } return neg ? -(int32_t)q : (int32_t)q; }
int32_t __modsi3(int32_t a, int32_t b) { return a - __divsi3(a, b) * b; }
uint32_t __udivsi3(uint32_t a, uint32_t b) { if (!b) return 0; uint32_t q = 0, r = 0; for (int i = 31; i >= 0; i--) { r = (r << 1) | ((a >> i) & 1); if (r >= b) { r -= b; q |= (1U << i); } } return q; }
uint32_t __umodsi3(uint32_t a, uint32_t b) { return a - __udivsi3(a, b) * b; }

#include "video.h"

#define KEY_IN       (*(volatile uint8_t  *)0xF00900)
#define TAPE_NAME_PTR (*(volatile uint32_t *)0xF00910)
#define TAPE_BUF_PTR  (*(volatile uint32_t *)0xF00914)
#define TAPE_LEN      (*(volatile uint32_t *)0xF00918)
#define TAPE_CMD      (*(volatile uint16_t *)0xF0091C)
#define DISK_DEV      (*(volatile uint8_t  *)0xF0091D)

#define NET_HOST_PTR (*(volatile uint32_t *)0xF00920)
#define NET_PORT     (*(volatile uint16_t *)0xF00924)
#define NET_BUF_PTR  (*(volatile uint32_t *)0xF00926)
#define NET_LEN      (*(volatile uint32_t *)0xF0092A)
#define NET_STATUS   (*(volatile uint8_t  *)0xF0092E)
#define NET_CMD      (*(volatile uint8_t  *)0xF0092F)

#define AI_REQ_BUF   ((char *)0x250000)
#define AI_RESP_BUF  ((char *)0x254000)
#define AI_CODE_BUF  ((char *)0x260000)

static int s_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void s_cpy(char *d, const char *s, int m) { int i = 0; while (s[i] && i < m - 1) { d[i] = s[i]; i++; } d[i] = 0; }

static void draw_ui(int with_scr, const char *status) {
    fmode = 3; ink = 7; paper = 1; BORDER_COLOR = 1;
    cls();
    draw_box(0, 0, 639, 22, 5);
    ink = 0; paper = 5; cx = 8; cy = 3;
    print("MySpectrum68 AI STUDIO (Free LLM + Vision) | [F2] Shot | [F5] Save | [ESC] Exit");
    ink = 7; paper = 1; cx = 8; cy = 456;
    print(status);
    if (with_scr) {
        ink = 6; cx = 500; cy = 456;
        print("[+SCREENSHOT]");
    }
}

static int extract_code(const char *resp, char *out, int max_n) {
    const char *p = resp;
    while (*p) {
        if (p[0] == '`' && p[1] == '`' && p[2] == '`') {
            p += 3;
            while (*p && *p != '\n') p++;
            if (*p == '\n') p++;
            int i = 0;
            while (*p && !(p[0] == '`' && p[1] == '`' && p[2] == '`') && i < max_n - 1) {
                out[i++] = *p++;
            }
            out[i] = 0;
            return i;
        }
        p++;
    }
    return 0;
}

void app_main(void) {
    TEXT_MODE = 0; vram = (uint8_t *)0x120000; fmode = 1; ink = 15; paper = 0;
    /* Сохраняем снимок экрана до запуска AI Studio в резервный буфер 0x200000 */
    volatile uint32_t *src = (volatile uint32_t *)0x120000;
    volatile uint32_t *dst = (volatile uint32_t *)0x200000;
    for (int i = 0; i < 76800; i++) dst[i] = src[i];

    char prompt[512];
    int with_scr = 0;
    int has_code = 0;
    AI_RESP_BUF[0] = 0;
    draw_ui(with_scr, "Ready. Type task & press ENTER (or F2 to attach screen)");

    while (1) {
        /* Окно вывода ответа нейросети */
        draw_box(8, 28, 631, 385, 0);
        ink = 7; paper = 0; cx = 14; cy = 34;
        if (AI_RESP_BUF[0]) {
            const char *r = AI_RESP_BUF;
            int line = 0;
            while (*r && line < 21) {
                char ln[78]; int li = 0;
                while (*r && *r != '\n' && *r != '\r' && li < 76) ln[li++] = *r++;
                if (*r == '\r') r++;
                if (*r == '\n') r++;
                ln[li] = 0;
                cx = 14; cy = 34 + line * 16;
                print(ln);
                line++;
            }
        } else {
            print("Example: Write a bouncing ball game in Sinclair BASIC");
        }

        /* Поле ввода запроса внизу */
        draw_box(8, 392, 631, 448, 7);
        ink = 0; paper = 7; cx = 14; cy = 398;
        print("> ");
        int plen = 0; prompt[0] = 0;

        while (1) {
            uint8_t k = 0;
            while (!(k = KEY_IN)) {}
            if (k == 27) { fmode = 3; ink = 0; paper = 7; cls(); return; }
            if (k == 18) { /* F2: прикрепить скриншот */
                with_scr = !with_scr;
                draw_box(490, 452, 635, 476, 1);
                if (with_scr) { ink = 6; paper = 1; cx = 500; cy = 456; print("[+SCREENSHOT]"); }
                ink = 0; paper = 7; cx = 14 + (plen + 2) * 8; cy = 398;
                continue;
            }
            if (k == 21 && has_code && s_len(AI_CODE_BUF) > 0) { /* F5: сохранить код на диск A: */
                s_cpy((char *)0x1A0000, "AI/AI_PROG.BAS", 32);
                for (int j = 0; j < 15; j++) ((volatile char *)0xF00E00)[j] = ((char *)0x1A0000)[j];
                DISK_DEV = 1;
                TAPE_NAME_PTR = 0x1A0000;
                TAPE_BUF_PTR  = 0x260000;
                TAPE_LEN      = (uint32_t)s_len(AI_CODE_BUF);
                TAPE_CMD      = 1;
                for (volatile uint32_t tw = 0; tw < 2000000UL && (TAPE_CMD == 1 || TAPE_CMD == 2); tw++) {}
                draw_box(8, 452, 494, 476, 1);
                ink = 4; paper = 1; cx = 8; cy = 456;
                print("Saved to A:\\AI\\AI_PROG.BAS! Run in BASIC: DLOAD \"AI_PROG.BAS\"");
                ink = 0; paper = 7; cx = 14 + (plen + 2) * 8; cy = 398;
                continue;
            }
            if (k == 13) break;
            if (k == 8 && plen > 0) {
                plen--; prompt[plen] = 0;
                if (cx >= 22) cx -= 8;
                print(" ");
                if (cx >= 22) cx -= 8;
            } else if (k >= 32 && plen < 220) {
                prompt[plen++] = (char)k; prompt[plen] = 0;
                char ch[2] = { (char)k, 0 };
                print(ch);
            }
        }

        if (plen == 0) continue;
        draw_box(8, 452, 635, 476, 1);
        ink = 6; paper = 1; cx = 8; cy = 456;
        print("Thinking via AI Bridge (0xF00920)...");

        s_cpy(AI_REQ_BUF, prompt, 512);
        NET_HOST_PTR = 0x250000;
        NET_PORT     = (uint16_t)with_scr;
        NET_BUF_PTR  = 0x254000;
        NET_LEN      = 32768;
        NET_CMD      = 8; /* Команда 8: AI Chat / Vision Bridge */

        if (NET_STATUS == 1 && NET_LEN > 0) {
            if (NET_LEN > 32760) NET_LEN = 32760;
            AI_RESP_BUF[NET_LEN] = 0;
            int clen = extract_code(AI_RESP_BUF, AI_CODE_BUF, 16000);
            has_code = (clen > 0);
            draw_ui(with_scr, has_code ? "Code block detected! Press [F5] to save A:\\AI\\AI_PROG.BAS" : "Done. Enter next prompt or [ESC] to exit.");
        } else {
            s_cpy(AI_RESP_BUF, "AI Bridge error. Check A:\\AI.CFG or network connection.", 128);
            draw_ui(with_scr, "Error receiving AI response.");
        }
    }
}
