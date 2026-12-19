#ifndef BIOS_H
#define BIOS_H

#include <stdint.h>
#include "video.h"
#include "data.h"

#define NVRAM_BASE 0xF00A00
#define NVRAM_SAVE (*(volatile uint8_t *)0xF00AFF)

typedef struct {
    uint32_t magic;
    uint8_t  boot_mode;
    uint8_t  def_font;
    uint8_t  def_ink;
    uint8_t  def_paper;
    uint8_t  def_border;
    uint8_t  key_click;
    uint8_t  autoexec;
    uint8_t  mesh_auto;
    uint16_t mesh_port;
    char     mesh_ip[20];
    char     callsign[16];
} BiosConfig;

#define BIOS_CFG ((volatile BiosConfig *)0x11FE00)

void bios_load_defaults(void) {
    for (int i = 0; i < (int)sizeof(BiosConfig); i++) ((volatile uint8_t *)BIOS_CFG)[i] = 0;
    BIOS_CFG->magic      = 0x4D533332UL;
    BIOS_CFG->boot_mode  = 0;
    BIOS_CFG->def_font   = 1;
    BIOS_CFG->def_ink    = 0;
    BIOS_CFG->def_paper  = 7;
    BIOS_CFG->def_border = 7;
    BIOS_CFG->key_click  = 1;
    BIOS_CFG->autoexec   = 0;
    BIOS_CFG->mesh_auto  = 0;
    BIOS_CFG->mesh_port  = 4403;
    const char *ip = "192.168.0.51";
    for (int i = 0; i < 20; i++) { BIOS_CFG->mesh_ip[i] = ip[i]; if (!ip[i]) break; }
    const char *cs = "MY68-NODE";
    for (int i = 0; i < 16; i++) { BIOS_CFG->callsign[i] = cs[i]; if (!cs[i]) break; }
}

void bios_init(void) {
    if (BIOS_CFG->magic != 0x4D533332UL) {
        bios_load_defaults();
        NVRAM_SAVE = 1;
    }
    if (BIOS_CFG->def_font < 1 || BIOS_CFG->def_font > 3) BIOS_CFG->def_font = 1;
    BIOS_CFG->def_ink    &= 15;
    BIOS_CFG->def_paper  &= 15;
    BIOS_CFG->def_border &= 15;
}

static void bios_puts(int col, int row, const char *s, uint8_t fg, uint8_t bg) {
    for (int i = 0; s[i] && (col + i) < 80; i++)
        putc_xy((col + i) * 8, row * 16, s[i], fg, bg);
}

void run_bios_setup(void) {
    int saved_fmode = fmode;
    fmode = 1;
    const char *boot_names[4] = { "Boot Menu    ", "OB-Navigator ", "Modern BASIC ", "Classic BASIC" };
    const char *font_names[3] = { "1 (8x16) ", "2 (8x8)  ", "3 (16x16)" };
    const char *col_names[16] = {
        "0:Black  ", "1:Blue   ", "2:Red    ", "3:Magenta",
        "4:Green  ", "5:Cyan   ", "6:Brown  ", "7:LtGray ",
        "8:DkGray ", "9:LtBlue ", "10:LtRed ", "11:LtMag ",
        "12:LtGrn ", "13:LtCyan", "14:Yellow", "15:White "
    };
    const char *labels[7] = {
        "First Boot Mode      :",
        "Default Screen Font  :",
        "Default INK Color    :",
        "Default PAPER Color  :",
        "Default BORDER Color :",
        "Keyboard Click Sound :",
        "Run A:/AUTOEXEC.BAS  :"
    };

    draw_box(0, 0, 639, 479, 1);
    BORDER_COLOR = 1;
    bios_puts(14, 1, "MySpectrum68 CMOS Setup Utility - (C) Kondrashkin Research", 14, 1);
    putc_xy(8, 32, 201, 15, 1); putc_xy(624, 32, 187, 15, 1);
    putc_xy(8, 416, 200, 15, 1); putc_xy(624, 416, 188, 15, 1);
    for (int c = 2; c < 78; c++) {
        putc_xy(c * 8, 32, 205, 15, 1);
        putc_xy(c * 8, 368, 205, 15, 1);
        putc_xy(c * 8, 416, 205, 15, 1);
    }
    for (int r = 3; r < 26; r++) {
        putc_xy(8, r * 16, 186, 15, 1);
        putc_xy(624, r * 16, 186, 15, 1);
    }
    putc_xy(8, 368, 204, 15, 1); putc_xy(624, 368, 185, 15, 1);
    bios_puts(3, 24, "Up/Down:Select  Left/Right/Enter:Change  D:Defaults  S:Save&Exit  Esc:Exit", 15, 1);
    bios_puts(18, 27, "Hardware: M68000 @ 4MB RAM | NVRAM: 0xF00A00", 7, 1);

    int sel = 0, prev_sel = -1, full_redraw = 1;
    while (1) {
        for (int i = 0; i < 7; i++) {
            if (!full_redraw && i != sel && i != prev_sel) continue;
            int row = 5 + i * 2;
            uint8_t fg = (i == sel) ? 15 : 14;
            uint8_t bg = (i == sel) ? 4  : 1;
            bios_puts(5, row, labels[i], (i == sel) ? 15 : 11, 1);

            char val_str[28]; val_str[0] = 0;
            if (i == 0) scpy(val_str, boot_names[BIOS_CFG->boot_mode & 3], 28);
            else if (i == 1) scpy(val_str, font_names[(BIOS_CFG->def_font - 1) % 3], 28);
            else if (i == 2) scpy(val_str, col_names[BIOS_CFG->def_ink & 15], 28);
            else if (i == 3) scpy(val_str, col_names[BIOS_CFG->def_paper & 15], 28);
            else if (i == 4) scpy(val_str, col_names[BIOS_CFG->def_border & 15], 28);
            else if (i == 5) scpy(val_str, BIOS_CFG->key_click ? "Enabled " : "Disabled", 28);
            else if (i == 6) scpy(val_str, BIOS_CFG->autoexec  ? "Enabled " : "Disabled", 28);

            bios_puts(30, row, val_str, fg, bg);
        }

        prev_sel = sel;
        full_redraw = 0;

        uint8_t k = 0;
        while (1) {
            k = KEY_IN;
        if (k) { while (KEY_IN == k) {} }
            if (!k) continue;
            if (k == 17) { if (sel > 0) { sel--; break; } continue; }
            if (k == 18) { if (sel < 6) { sel++; break; } continue; }
            if (k == 27 || k == 'd' || k == 'D' || k == 's' || k == 'S' || k == 19 || k == 20 || k == 13) break;
        }
        if (k == 27) { fmode = saved_fmode; return; }
        else if (k == 'd' || k == 'D') { bios_load_defaults(); full_redraw = 1; }
        else if (k == 's' || k == 'S') { NVRAM_SAVE = 1; fmode = saved_fmode; return; }
        else if (k == 19 || k == 20 || k == 13) {
            int dir = (k == 19) ? -1 : 1;
            if (sel == 0) BIOS_CFG->boot_mode = (BIOS_CFG->boot_mode + dir + 4) & 3;
            else if (sel == 1) BIOS_CFG->def_font = ((BIOS_CFG->def_font - 1 + dir + 3) % 3) + 1;
            else if (sel == 2) BIOS_CFG->def_ink = (BIOS_CFG->def_ink + dir + 16) & 15;
            else if (sel == 3) BIOS_CFG->def_paper = (BIOS_CFG->def_paper + dir + 16) & 15;
            else if (sel == 4) BIOS_CFG->def_border = (BIOS_CFG->def_border + dir + 16) & 15;
            else if (sel == 5) BIOS_CFG->key_click = !BIOS_CFG->key_click;
            else if (sel == 6) BIOS_CFG->autoexec = !BIOS_CFG->autoexec;
        }
    }
}

#endif
