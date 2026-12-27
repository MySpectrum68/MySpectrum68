#ifndef BIOS_H
#define BIOS_H
#include <stdint.h>
#include "video.h"
#include "data.h"
#define NVRAM_BASE 0xF00A00
#define NVRAM_SAVE (*(volatile uint8_t *)0xF00AFF)
typedef struct {
uint32_t magic;
uint8_t boot_mode;
uint8_t def_font;
uint8_t def_ink;
uint8_t def_paper;
uint8_t def_border;
uint8_t key_click;
uint8_t autoexec;
uint8_t mesh_auto;
uint16_t mesh_port;
char mesh_ip[20];
char callsign[16];
} BiosConfig;
#define BIOS_CFG ((volatile BiosConfig *)0x11FE00)
void bios_load_defaults(void) {
for (int i = 0; i < (int)sizeof(BiosConfig); i++) ((volatile uint8_t *)BIOS_CFG)[i] = 0;
BIOS_CFG->magic = 0x4D533332UL;
BIOS_CFG->boot_mode = 0;
BIOS_CFG->def_font = 1;
BIOS_CFG->def_ink = 0;
BIOS_CFG->def_paper = 7;
BIOS_CFG->def_border = 7;
BIOS_CFG->key_click = 1;
BIOS_CFG->autoexec = 0;
BIOS_CFG->mesh_auto = 0;
BIOS_CFG->mesh_port = 4403;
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
BIOS_CFG->def_ink &= 15;
BIOS_CFG->def_paper &= 15;
BIOS_CFG->def_border &= 15;
}
static void bios_puts(int col, int row, const char *s, uint8_t fg, uint8_t bg) {
for (int i = 0; s[i] && (col + i) < 80; i++)
putc_xy((col + i) * 8, row * 16, s[i], fg, bg);
}
static void bios_fill_rect(int x1, int y1, int x2, int y2, uint8_t c) {
uint8_t *vr = (uint8_t *)VIDEO_BASE;
for (int y = y1; y <= y2; y++)
for (int x = x1; x <= x2; x++)
vr[y * 640 + x] = c;
}
static void bios_draw_frame(void) {
bios_fill_rect(0, 0, 639, 479, 1);
BORDER_COLOR = 1;
bios_puts(12, 1, "MySpectrum68 CMOS Setup Utility - (C) Kondrashkin Research", 14, 1);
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
bios_puts(3, 24, "Up/Down:Select Enter:Submenu/Change D:Defaults S:Save&Exit Esc:Exit", 15, 1);
bios_puts(18, 27, "Hardware: M68000 @ 4MB RAM | NVRAM: 0xF00A00", 7, 1);
}
static uint8_t bios_pick_color(const char *title, uint8_t cur_col, const char *col_names[16]) {
int bx = 136, by = 96, bw = 368, bh = 240;
bios_fill_rect(bx + 6, by + 6, bx + bw + 6, by + bh + 6, 0);
bios_fill_rect(bx, by, bx + bw, by + bh, 7);
draw_box(bx, by, bx + bw, by + bh, 15);
draw_box(bx + 2, by + 2, bx + bw - 2, by + bh - 2, 0);
bios_fill_rect(bx + 4, by + 4, bx + bw - 4, by + 22, 1);
bios_puts(20, 6, title, 14, 1);
bios_puts(19, 19, "Arrows: Choose Color Enter: OK Esc: Cancel", 0, 7);
int sel = cur_col & 15;
while (1) {
for (int idx = 0; idx < 16; idx++) {
int col_g = idx / 8;
int row_g = idx % 8;
int ix = bx + 16 + col_g * 176;
int iy = by + 34 + row_g * 20;
uint8_t bg = (idx == sel) ? 4 : 7;
uint8_t fg = (idx == sel) ? 15 : 0;
bios_fill_rect(ix, iy, ix + 164, iy + 17, bg);
bios_fill_rect(ix + 4, iy + 3, ix + 24, iy + 14, (uint8_t)idx);
draw_box(ix + 4, iy + 3, ix + 24, iy + 14, 0);
for (int k = 0; col_names[idx][k]; k++)
putc_xy(ix + 30 + k * 8, iy + 1, col_names[idx][k], fg, bg);
}
uint8_t k = 0;
while (1) {
k = KEY_IN;
if (k) { while (KEY_IN == k) {} }
if (!k) continue;
if (k == 17) { sel = (sel + 15) & 15; break; }
if (k == 18) { sel = (sel + 1) & 15; break; }
if (k == 19 || k == 20) { sel ^= 8; break; }
if (k == 13) return (uint8_t)sel;
if (k == 27) return cur_col;
}
}
}
static void bios_draw_preview(void) {
int px = 424, py = 80, pw = 176, ph = 136;
bios_puts(54, 4, "Screen Color Preview", 14, 1);
bios_fill_rect(px, py, px + pw, py + ph, BIOS_CFG->def_border & 15);
draw_box(px, py, px + pw, py + ph, 15);
bios_fill_rect(px + 16, py + 16, px + pw - 16, py + ph - 16, BIOS_CFG->def_paper & 15);
uint8_t ic = BIOS_CFG->def_ink & 15;
uint8_t pc = BIOS_CFG->def_paper & 15;
const char *t1 = "ALT-DOS 68 BASIC";
const char *t2 = "INK / PAPER Test";
const char *t3 = "10 PRINT 12345 ";
for (int i = 0; t1[i]; i++) putc_xy(px + 24 + i * 8, py + 28, t1[i], ic, pc);
for (int i = 0; t2[i]; i++) putc_xy(px + 24 + i * 8, py + 52, t2[i], ic, pc);
for (int i = 0; t3[i]; i++) putc_xy(px + 24 + i * 8, py + 76, t3[i], ic, pc);
}
static void bios_draw_rtc(void) {
uint16_t yy = *(volatile uint16_t *)0xF00940;
uint8_t mo = *(volatile uint8_t *)0xF00942;
uint8_t dd = *(volatile uint8_t *)0xF00943;
uint8_t hh = *(volatile uint8_t *)0xF00944;
uint8_t mm = *(volatile uint8_t *)0xF00945;
uint8_t ss = *(volatile uint8_t *)0xF00946;
if (yy < 2000) yy = 2026;
char buf[32];
buf[0]='R'; buf[1]='T'; buf[2]='C'; buf[3]=':'; buf[4]=' ';
buf[5]='0'+((yy/1000)%10); buf[6]='0'+((yy/100)%10); buf[7]='0'+((yy/10)%10); buf[8]='0'+(yy%10); buf[9]='-';
buf[10]='0'+(mo/10); buf[11]='0'+(mo%10); buf[12]='-';
buf[13]='0'+(dd/10); buf[14]='0'+(dd%10); buf[15]=' ';
buf[16]='0'+(hh/10); buf[17]='0'+(hh%10); buf[18]=':';
buf[19]='0'+(mm/10); buf[20]='0'+(mm%10); buf[21]=':';
buf[22]='0'+(ss/10); buf[23]='0'+(ss%10); buf[24]=0;
bios_puts(51, 15, buf, 10, 1);
}
void run_bios_setup(void) {
int saved_fmode = fmode;
fmode = 1;
const char *boot_names[4] = { "Boot Menu ", "OB-Navigator ", "Modern BASIC ", "Classic BASIC" };
const char *font_names[3] = { "1 (8x16) ", "2 (8x8) ", "3 (16x16)" };
const char *col_names[16] = {
"0:Black ", "1:Blue ", "2:Red ", "3:Magenta",
"4:Green ", "5:Cyan ", "6:Brown ", "7:LtGray ",
"8:DkGray ", "9:LtBlue ", "10:LtRed ", "11:LtMag ",
"12:LtGrn ", "13:LtCyan", "14:Yellow", "15:White "
};
const char *labels[7] = {
"First Boot Mode :",
"Default Screen Font :",
"Default INK Color :",
"Default PAPER Color :",
"Default BORDER Color :",
"Keyboard Click Sound :",
"Run A:/AUTOEXEC.BAS :"
};
bios_draw_frame();
int sel = 0, prev_sel = -1, full_redraw = 1;
uint8_t last_sec = 255;
while (1) {
for (int i = 0; i < 7; i++) {
if (!full_redraw && i != sel && i != prev_sel) continue;
int row = 5 + i * 2;
uint8_t fg = (i == sel) ? 15 : 14;
uint8_t bg = (i == sel) ? 4 : 1;
bios_puts(4, row, labels[i], (i == sel) ? 15 : 11, 1);
char val_str[28]; val_str[0] = 0;
int swatch = -1;
if (i == 0) scpy(val_str, boot_names[BIOS_CFG->boot_mode & 3], 28);
else if (i == 1) scpy(val_str, font_names[(BIOS_CFG->def_font - 1) % 3], 28);
else if (i == 2) { swatch = BIOS_CFG->def_ink & 15; scpy(val_str, col_names[swatch], 28); }
else if (i == 3) { swatch = BIOS_CFG->def_paper & 15; scpy(val_str, col_names[swatch], 28); }
else if (i == 4) { swatch = BIOS_CFG->def_border & 15; scpy(val_str, col_names[swatch], 28); }
else if (i == 5) scpy(val_str, BIOS_CFG->key_click ? "Enabled " : "Disabled ", 28);
else if (i == 6) scpy(val_str, BIOS_CFG->autoexec ? "Enabled " : "Disabled ", 28);
bios_puts(28, row, val_str, fg, bg);
if (swatch >= 0) {
bios_fill_rect(384, row * 16 + 2, 406, row * 16 + 13, (uint8_t)swatch);
draw_box(384, row * 16 + 2, 406, row * 16 + 13, 15);
} else {
bios_fill_rect(384, row * 16 + 2, 406, row * 16 + 13, 1);
}
}
if (full_redraw) {
bios_draw_preview();
bios_draw_rtc();
}
prev_sel = sel;
full_redraw = 0;
uint8_t k = 0;
while (1) {
uint8_t cur_sec = *(volatile uint8_t *)0xF00946;
if (cur_sec != last_sec) { last_sec = cur_sec; bios_draw_rtc(); }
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
else if (k == 13 && (sel == 2 || sel == 3 || sel == 4)) {
if (sel == 2) BIOS_CFG->def_ink = bios_pick_color("Select Default INK Color", BIOS_CFG->def_ink, col_names);
else if (sel == 3) BIOS_CFG->def_paper = bios_pick_color("Select Default PAPER Color", BIOS_CFG->def_paper, col_names);
else if (sel == 4) BIOS_CFG->def_border = bios_pick_color("Select Default BORDER Color", BIOS_CFG->def_border, col_names);
bios_draw_frame();
full_redraw = 1;
}
else if (k == 19 || k == 20 || k == 13) {
int dir = (k == 19) ? -1 : 1;
if (sel == 0) BIOS_CFG->boot_mode = (BIOS_CFG->boot_mode + dir + 4) & 3;
else if (sel == 1) BIOS_CFG->def_font = ((BIOS_CFG->def_font - 1 + dir + 3) % 3) + 1;
else if (sel == 2) { BIOS_CFG->def_ink = (BIOS_CFG->def_ink + dir + 16) & 15; bios_draw_preview(); }
else if (sel == 3) { BIOS_CFG->def_paper = (BIOS_CFG->def_paper + dir + 16) & 15; bios_draw_preview(); }
else if (sel == 4) { BIOS_CFG->def_border = (BIOS_CFG->def_border + dir + 16) & 15; bios_draw_preview(); }
else if (sel == 5) BIOS_CFG->key_click = !BIOS_CFG->key_click;
else if (sel == 6) BIOS_CFG->autoexec = !BIOS_CFG->autoexec;
}
}
}
#endif
