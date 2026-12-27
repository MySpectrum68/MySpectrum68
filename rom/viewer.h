#ifndef VIEWER_H
#define VIEWER_H

#include <stdint.h>
#include "video.h"
#include "data.h"

#define IMG_ORIG_W (*(volatile uint32_t *)0xF00908)
#define IMG_ORIG_H (*(volatile uint32_t *)0xF0090C)
#define IMG_STATUS (*(volatile uint8_t  *)0xF0091E)

static int is_image_ext(const char *fn) {
    int n = slen(fn);
    if (n < 4) return 0;
    char e[6];
    int p = n - 1, k = 0;
    while (p >= 0 && fn[p] != '.' && k < 5) {
        char c = fn[p--];
        if (c >= 'a' && c <= 'z') c -= 32;
        e[k++] = c;
    }
    e[k] = 0;
    // e содержит расширение задом наперёд: PMB, GNP, GPJ, GEPJ, FIG
    if (e[0]=='P' && e[1]=='M' && e[2]=='B' && e[3]==0) return 1;
    if (e[0]=='G' && e[1]=='N' && e[2]=='P' && e[3]==0) return 1;
    if (e[0]=='G' && e[1]=='P' && e[2]=='J' && e[3]==0) return 1;
    if (e[0]=='G' && e[1]=='E' && e[2]=='P' && e[3]=='J' && e[4]==0) return 1;
    if (e[0]=='F' && e[1]=='I' && e[2]=='G' && e[3]==0) return 1;
    return 0;
}

void view_image_file(const char *fname, uint8_t dev) {
    int saved_fmode = fmode;
    uint8_t saved_bc = BORDER_COLOR;
    int saved_ink = ink, saved_paper = paper;
    uint16_t saved_tmode = TEXT_MODE;
    uint32_t saved_base = VIDEO_BASE;
    uint8_t *saved_vram = vram;
    uint16_t saved_sx = SCROLL_X, saved_sy = SCROLL_Y;
    VIDEO_BASE = 0x120000UL; vram = (uint8_t *)0x120000;
    SCROLL_X = 0; SCROLL_Y = 0;
    fmode = 1;
    BORDER_COLOR = 0;
    cls();
    TEXT_MODE = 0;

    scpy((char *)0x1A0000, fname, 64);
    DISK_DEV = dev;
    TAPE_NAME_PTR = 0x1A0000;
    IMG_STATUS = 0;
    tape_exec(5);

    if (IMG_STATUS != 1) {
        ink = 10; paper = 0;
        print("Error loading image: "); print(fname); print("\nPress any key...");
        while (!KEY_IN) {}
        fmode = saved_fmode; BORDER_COLOR = saved_bc; TEXT_MODE = saved_tmode;
        ink = saved_ink; paper = saved_paper;
        VIDEO_BASE = saved_base; vram = saved_vram;
        SCROLL_X = saved_sx; SCROLL_Y = saved_sy;
        return;
    }

    // Сохраняем копию отрисованного кадра в верхнюю свободную RAM (0x300000), чтобы перерисовывать оверлей
    memcpy((void *)0x300000, (const void *)vram, 640 * 480);

    int show_info = 1;
    while (1) {
        memcpy((void *)vram, (const void *)0x300000, 640 * 480);
        if (show_info) {
            for (int c = 0; c < 80; c++) putc_xy(c * 8, 0, ' ', 15, 1);
            char wb[12], hb[12];
            int_to_buf((int32_t)IMG_ORIG_W, wb);
            int_to_buf((int32_t)IMG_ORIG_H, hb);
            int col = 1;
            for (int i = 0; fname[i] && col < 45; i++) putc_xy((col++) * 8, 0, fname[i], 14, 1);
            const char *sep = " | ";
            for (int i = 0; sep[i]; i++) putc_xy((col++) * 8, 0, sep[i], 7, 1);
            for (int i = 0; wb[i]; i++) putc_xy((col++) * 8, 0, wb[i], 15, 1);
            putc_xy((col++) * 8, 0, 'x', 7, 1);
            for (int i = 0; hb[i]; i++) putc_xy((col++) * 8, 0, hb[i], 15, 1);
            const char *hint = "  [I] Info  [Esc] Exit";
            for (int i = 0; hint[i] && col < 79; i++) putc_xy((col++) * 8, 0, hint[i], 11, 1);
        }
        uint8_t k = 0;
        while (!(k = KEY_IN)) {}
        if (k == 'i' || k == 'I') show_info = !show_info;
        else if (k == 27 || k == 13 || k == 32) break;
    }

    fmode = saved_fmode;
    BORDER_COLOR = saved_bc;
    TEXT_MODE = saved_tmode;
    ink = saved_ink; paper = saved_paper;
    VIDEO_BASE = saved_base; vram = saved_vram;
    SCROLL_X = saved_sx; SCROLL_Y = saved_sy;
}

#endif
