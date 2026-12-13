#ifndef SMB_H
#define SMB_H
#include <stdint.h>
#include "video.h"
#include "data.h"
#include "mouse.h"
#include "smb_chr.h"
#include "smb_levels.h"
#define SMB_PAD    (*(volatile uint8_t  *)0xF00902)
#define SMB_PAT    ((volatile uint8_t   *)0x1E0000)
#define SMB_OAM    ((volatile uint8_t   *)0xF00500)
#define SMB_PRE_BG 0x200000UL
#define SMB_COLS   212
#define SMB_ROWS   15
#define SMB_W      (SMB_COLS * 32)
static int smb_muted = 0;
static uint8_t smb_map[SMB_ROWS][SMB_COLS];
static void smb_snd_off(void) {
    *(volatile uint8_t *)0xF00708 = 0;
    for (int r = 0; r < 14; r++) *(volatile uint8_t *)(0xF00710 + r) = 0;
}
static void smb_sfx(uint16_t p1, uint16_t p2, uint8_t vol, int dur) {
    if (smb_muted) return;
    if (vol > 6) vol = 6;
    *(volatile uint8_t *)(0xF00710 + 7) = 0x3E;
    for (int s = 0; s < 4; s++) {
        uint16_t p = p1 + ((int)(p2 - p1) * s) / 3;
        *(volatile uint8_t *)(0xF00710 + 0) = p & 0xFF;
        *(volatile uint8_t *)(0xF00710 + 1) = (p >> 8) & 0x0F;
        *(volatile uint8_t *)(0xF00710 + 8) = vol;
        for (volatile int d = 0; d < dur * 130; d++) {}
    }
    *(volatile uint8_t *)(0xF00710 + 8) = 0;
}
static void smb_dma_fill(uint32_t dst, uint32_t len, uint8_t val) {
    *(volatile uint32_t *)0xF00014 = dst; *(volatile uint32_t *)0xF00018 = len;
    *(volatile uint8_t  *)0xF0001C = val; *(volatile uint8_t  *)0xF0001F = 1;
}
static void smb_set_nes_palette(int underground) {
    volatile uint32_t *pal = (volatile uint32_t *)0xF00100;
    pal[0]  = underground ? 0x00000000 : 0x007488FF; // Светлое васильковое небо как на эталоне
    pal[1]  = 0x00E42800; // Ярко-красный (Марио)
    pal[2]  = 0x00783400; // Тёмно-коричневый (волосы Марио и шляпка Гумбы)
    pal[3]  = 0x00FCA044; // Персиковый (кожа Марио)
    pal[4]  = underground ? 0x006888FC : 0x00FFFFFF; // Насыщенный оранжево-коричневый (земля, кирпичи, пустой блок)
    pal[5]  = underground ? 0x000070EC : 0x00C84C0C; // Чисто белые швы и верхняя кромка земли (вместо розового!)
    pal[6]  = 0x00000000; // Чёрный контур
    pal[7]  = 0x0000A800; // Насыщенный зелёный (холмы и трубы)
    pal[8]  = 0x0080E810; // Светло-зелёный (блик труб)
    pal[9]  = 0x00E89C20; // Золотисто-горчичный (блоки [?])
    pal[10] = 0x00FFFFFF; // Белоснежные облака
    pal[11] = 0x005878F8; // Тень облаков
    pal[12] = 0x0090F018; // Ярко-салатовые кусты
    pal[13] = 0x00C8FF40; // Светлый блик кустов
    pal[14] = 0x00FFFFFF; // Чисто белое лицо и ножка Гумбы
    pal[15] = 0x00FFFFFF; // Чистый белый (Огненный Марио)
}
static void smb_restore_palette(void) {
    volatile uint32_t *pal = (volatile uint32_t *)0xF00100;
    const uint32_t def[16] = {
        0x00000000,0x000000D7,0x00D70000,0x00D700D7,0x0000D700,0x0000D7D7,0x00D7D700,0x00D7D7D7,
        0x00555555,0x000000FF,0x00FF0000,0x00FF00FF,0x0000FF00,0x0000FFFF,0x00FFFF00,0x00FFFFFF
    };
    for (int i = 0; i < 16; i++) pal[i] = def[i];
}
static void smb_pack_meta16(int pat, int t_tl, int t_tr, int t_bl, int t_br, const uint8_t c4[4]) {
    int ids[4] = { t_tl, t_tr, t_bl, t_br };
    for (int q = 0; q < 4; q++) {
        int qx = (q & 1) * 8, qy = (q >> 1) * 8;
        if (ids[q] == 0xFC) {
            for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) SMB_PAT[pat * 256 + (qy + y) * 16 + (qx + x)] = 0;
            continue;
        }
        const uint8_t *chr = smb_chr[ids[q] & 511];
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++)
                SMB_PAT[pat * 256 + (qy + y) * 16 + (qx + x)] = c4[chr[y * 8 + x] & 3];
    }
}
static void smb_pack_mt_nes(int pat, int tl, int bl, int tr, int br, const uint8_t c4[4]) {
    smb_pack_meta16(pat, 256 + tl, 256 + tr, 256 + bl, 256 + br, c4);
}
static void smb_build_rom_graphics(void) {
    static const uint8_t p_mario[4]  = { 0, 1, 3, 2 };
    static const uint8_t p_bush[4]   = { 0, 12, 13, 6 };
    static const uint8_t p_fire_m[4] = { 0, 15, 1, 3 };
    static const uint8_t p_goomba[4] = { 0, 13, 6, 12 };
    static const uint8_t p_koopa[4]  = { 0, 15, 3, 7 };
    static const uint8_t p_green[4]  = { 0, 7, 8, 6 };
    static const uint8_t p_gold[4]   = { 0, 9, 4, 6 };
    static const uint8_t p_brick[4]  = { 6, 4, 5, 6 };
    static const uint8_t p_pipe[4]   = { 0, 7, 8, 6 };
    static const uint8_t p_cloud[4]  = { 0, 10, 11, 6 };
    // Малый Марио (0..3): стоит, шаг 1, шаг 2, прыжок
    smb_pack_meta16(0, 0x32, 0x33, 0x34, 0x35, p_mario); // Gfx[00] Стоит
    smb_pack_meta16(1, 0x36, 0x37, 0x38, 0x39, p_mario); // Gfx[02] Бег 1
    smb_pack_meta16(2, 0x3A, 0x37, 0x3B, 0x3C, p_mario); // Gfx[04] Бег 2
    smb_pack_meta16(3, 0x3D, 0x3E, 0x3F, 0x40, p_mario); // Gfx[06] Бег 3
    smb_pack_meta16(56, 0x32, 0x41, 0x42, 0x43, p_mario); // Gfx[08] Прыжок!
    smb_pack_meta16(57, 0x32, 0x33, 0x44, 0x45, p_mario); // Gfx[10] Торможение (Skid)!
    // Супер-Марио верх (4) и низ (5..7), приседание (8)
    smb_pack_meta16(4, 0x00, 0x01, 0x02, 0x03, p_mario);
    smb_pack_meta16(5, 0x04, 0x05, 0x06, 0x07, p_mario);
    smb_pack_meta16(6, 0x08, 0x09, 0x0A, 0x0B, p_mario);
    smb_pack_meta16(7, 0x1C, 0x1D, 0x1E, 0x1F, p_mario);
    smb_pack_meta16(8, 0x2C, 0x2D, 0x2E, 0x2F, p_mario);
    // Огненный Марио (9..13)
    smb_pack_meta16(9,  0x00, 0x01, 0x02, 0x03, p_fire_m);
    smb_pack_meta16(10, 0x04, 0x05, 0x06, 0x07, p_fire_m);
    smb_pack_meta16(11, 0x08, 0x09, 0x0A, 0x0B, p_fire_m);
    smb_pack_meta16(12, 0x1C, 0x1D, 0x1E, 0x1F, p_fire_m);
    smb_pack_meta16(13, 0x2C, 0x2D, 0x2E, 0x2F, p_fire_m);
    // Враги и бонусы: Гумба (38..40), Гриб (41), Цветок (42), Монетка (43), Купа верх/низ (44..46), Панцирь (47), Огн. шар (48)
    { static const uint8_t pg_top[4] = { 0, 14, 6, 2 }, pg_mid[4] = { 0, 14, 14, 2 }, pg_bot[4] = { 0, 14, 14, 6 };
      for (int q = 0; q < 4; q++) {
          int qx = (q & 1) * 8, qy = (q >> 1) * 8;
          const uint8_t *chr = smb_chr[0x70 + q];
          for (int y = 0; y < 8; y++) {
              const uint8_t *pq = (q < 2) ? pg_top : ((y < 2) ? pg_mid : pg_bot);
              for (int x = 0; x < 8; x++)
                  SMB_PAT[38 * 256 + (qy + y) * 16 + (qx + x)] = pq[chr[y * 8 + x] & 3];
          }
      } }
    smb_pack_meta16(39, 0x70, 0x71, 0x73, 0x72, p_goomba);
    for (int i = 0; i < 256; i++) SMB_PAT[40 * 256 + i] = 0;
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        uint8_t raw = smb_chr[0x75][y * 8 + x] & 3;
        uint8_t c = (raw == 0) ? 0 : ((raw == 1) ? 14 : ((raw == 2) ? 6 : 2));
        SMB_PAT[40 * 256 + (y + 8) * 16 + x] = c;
        SMB_PAT[40 * 256 + (y + 8) * 16 + (15 - x)] = c;
    }
    smb_pack_meta16(41, 0x76, 0x77, 0x78, 0x79, p_mario);  // Супер-Гриб
    for (int q = 0; q < 4; q++) {
        int qx = (q & 1) * 8, qy = (q >> 1) * 8;
        const uint8_t *chr = smb_chr[(0x7A + q) & 511];
        const uint8_t *pal_q = (q < 2) ? p_fire_m : p_green;
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++)
            SMB_PAT[42 * 256 + (qy + y) * 16 + (qx + x)] = pal_q[chr[y * 8 + x] & 3];
    } // Огненный Цветок
    for (int i = 0; i < 256; i++) SMB_PAT[43 * 256 + i] = 0;
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        static const uint8_t c_coin[4] = { 0, 9, 14, 9 }; uint8_t c = c_coin[smb_chr[0x60][y * 8 + x] & 3];
        SMB_PAT[43 * 256 + y * 16 + (x + 4)] = c;
        SMB_PAT[43 * 256 + (15 - y) * 16 + (x + 4)] = c;
    }
    // Купа Трупа: голова (0xFC, 0xFC, 0xA0, 0xA1) + тело кадр 1 (0xA2, 0xA3, 0xA4, 0xA5) и кадр 2 (0xA6, 0xA7, 0xA8, 0xA9)
    smb_pack_meta16(44, 0xFC, 0xFC, 0xFC, 0xA0, p_koopa);
    smb_pack_meta16(45, 0xA1, 0xA2, 0xA3, 0xA4, p_koopa);
    smb_pack_meta16(46, 0xFC, 0xFC, 0xFC, 0xA5, p_koopa);
    smb_pack_meta16(47, 0xA6, 0xA7, 0xA8, 0xA9, p_koopa);
    smb_pack_meta16(50, 0xAA, 0xAB, 0xAC, 0xAD, p_koopa);
    smb_pack_meta16(48, 0x64, 0x65, 0x66, 0x67, p_fire_m);
    for (int i = 0; i < 256; i++) SMB_PAT[49 * 256 + i] = 0;
    { static const uint8_t p_sh[4] = { 0, 4, 5, 4 };
      for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++)
          SMB_PAT[49 * 256 + y * 16 + x] = p_sh[smb_chr[0x84][y * 8 + x] & 3]; }
    // Фоновые тайлы (16..36) из MetatileTable PRG-ROM:
    static const uint8_t p_brk_exact[4] = { 0, 4, 5, 6 };
    smb_pack_meta16(16, 256+0xB4, 256+0xB5, 256+0xB6, 256+0xB7, p_brick);
    smb_pack_meta16(17, 256+0x45, 256+0x45, 256+0x47, 256+0x47, p_brk_exact);
    smb_pack_meta16(18, 256+0x53, 256+0x54, 256+0x55, 256+0x56, p_gold);
    smb_pack_meta16(19, 256+0x57, 256+0x58, 256+0x59, 256+0x5A, p_brk_exact);
    smb_pack_mt_nes(20, 0x60, 0x64, 0x61, 0x65, p_pipe);
    smb_pack_mt_nes(32, 0x62, 0x66, 0x63, 0x67, p_pipe);
    smb_pack_mt_nes(21, 0x68, 0x68, 0x69, 0x69, p_pipe);
    smb_pack_mt_nes(33, 0x26, 0x26, 0x6A, 0x6A, p_pipe);
    smb_pack_meta16(22, 256+0xAB, 256+0xAC, 256+0xAD, 256+0xAE, p_brick);
    smb_pack_mt_nes(23, 0x24, 0x24, 0x24, 0x35, p_cloud);
    smb_pack_mt_nes(34, 0x36, 0x25, 0x37, 0x25, p_cloud);
    smb_pack_mt_nes(24, 0x24, 0x38, 0x24, 0x24, p_cloud);
    smb_pack_mt_nes(25, 0x24, 0x24, 0x24, 0x35, p_bush);
    smb_pack_mt_nes(35, 0x36, 0x25, 0x37, 0x25, p_bush);
    smb_pack_mt_nes(31, 0x24, 0x38, 0x24, 0x24, p_bush);
    smb_pack_mt_nes(26, 0x24, 0x30, 0x30, 0x26, p_green);
    smb_pack_mt_nes(30, 0x24, 0x31, 0x24, 0x32, p_green);
    smb_pack_mt_nes(29, 0x33, 0x26, 0x24, 0x33, p_green);
    smb_pack_mt_nes(36, 0x26, 0x26, 0x34, 0x26, p_green);
    smb_pack_meta16(27, 256+0x9B, 256+0x9C, 256+0xA0, 256+0xA1, p_brick);
    smb_pack_meta16(28, 256+0x24, 256+0x2F, 256+0x24, 256+0x2F, p_green);
}
static void smb_spr_set(int slot, int x, int y, uint8_t pat, uint8_t attr) {
    volatile uint16_t *w = (volatile uint16_t *)(SMB_OAM + slot * 8);
    if (x < -32 || x > 640 || y < 0 || y > 479 || attr == 0) {
        if (w[2] != 0) w[2] = 0;
        return;
    }
    uint16_t wx = (uint16_t)x, wy = (uint16_t)y, wa = (uint16_t)(((uint16_t)pat << 8) | attr);
    if (w[0] != wx) w[0] = wx;
    if (w[1] != wy) w[1] = wy;
    if (w[2] != wa) w[2] = wa;
}
static void smb_spr_clear(void) {
    for (int i = 0; i < 64; i++) SMB_OAM[i * 8 + 5] = 0;
}
static void smb_draw_tile32_to_prebg(int col, int row, uint8_t tile_id) {
    uint8_t *base = (uint8_t *)SMB_PRE_BG + (uint32_t)(row * 32) * SMB_W + col * 32;
    if (tile_id == 0) {
        for (int dy = 0; dy < 32; dy++) {
            uint8_t *d = base + (uint32_t)dy * SMB_W;
            for (int dx = 0; dx < 32; dx++) d[dx] = 0;
        }
        return;
    }
    const volatile uint8_t *tp = SMB_PAT + (15 + tile_id) * 256;
    for (int dy = 0; dy < 32; dy++) {
        uint8_t *d = base + (uint32_t)dy * SMB_W;
        const volatile uint8_t *sr = tp + (dy >> 1) * 16;
        for (int dx = 0; dx < 32; dx++) d[dx] = sr[dx >> 1];
    }
}
static int smb_cur_stage = 0; // 0=1-1, 1=1-2, 2=1-3, 3=1-4
static void smb_build_level(int under) {
    if (!under) {
        for (int r = 0; r < SMB_ROWS; r++)
            for (int c = 0; c < SMB_COLS; c++) {
                smb_map[r][c] = smb_worlds[smb_cur_stage & 3][r][c];
                smb_draw_tile32_to_prebg(c, r, smb_map[r][c]);
            }
        return;
    }
    for (int r = 0; r < SMB_ROWS; r++) for (int c = 0; c < SMB_COLS; c++) smb_map[r][c] = 0;
    if (under) {
        for (int c = 0; c < 20; c++) { smb_map[13][c] = 1; smb_map[14][c] = 1; }
        for (int r = 0; r < 13; r++) { smb_map[r][0] = 2; smb_map[r][19] = 2; }
        for (int c = 4; c <= 10; c++) smb_map[2][c] = 2;
        for (int c = 4; c <= 10; c++) for (int r = 10; r <= 12; r++) smb_map[r][c] = 2;
        smb_map[11][17] = 5; smb_map[11][18] = 17;
        smb_map[12][17] = 6; smb_map[12][18] = 18;
        for (int r = 0; r < SMB_ROWS; r++) for (int c = 0; c < 20; c++) smb_draw_tile32_to_prebg(c, r, smb_map[r][c]);
        return;
    }
    for (int c = 0; c < SMB_COLS; c++) {
        if ((c >= 69 && c <= 70) || (c >= 86 && c <= 88) || (c >= 153 && c <= 154)) continue;
        smb_map[13][c] = 1; smb_map[14][c] = 1;
    }
    int hills[] = {0, 16, 48, 64, 96, 112, 144, 160};
    for (int i = 0; i < 8; i++) {
        int x = hills[i]; smb_map[12][x] = 11; smb_map[12][x+1] = 21; smb_map[12][x+2] = 14; smb_map[11][x+1] = 15;
    }
    int bushes[] = {11, 23, 59, 71, 107, 119, 155};
    for (int i = 0; i < 7; i++) { int x = bushes[i]; smb_map[12][x] = 10; smb_map[12][x+1] = 20; smb_map[12][x+2] = 16; }
    int clouds[] = {8, 19, 27, 36, 56, 67, 75, 84, 104, 115, 123, 132, 152, 163, 171};
    for (int i = 0; i < 15; i++) { int x = clouds[i], y = (i & 1) ? 2 : 3; smb_map[y][x] = 8; smb_map[y][x+1] = 19; smb_map[y][x+2] = 9; }
    smb_map[9][16] = 3;
    smb_map[9][20] = 2; smb_map[9][21] = 3; smb_map[9][22] = 2; smb_map[9][23] = 3; smb_map[9][24] = 2;
    smb_map[5][22] = 3;
    int pipes[6][2] = { {28,2}, {38,3}, {46,4}, {57,4}, {163,2}, {179,2} };
    for (int p = 0; p < 6; p++) {
        int px = pipes[p][0], ph = pipes[p][1], top = 13 - ph;
        smb_map[top][px] = 5; smb_map[top][px+1] = 17;
        for (int y = top + 1; y < 13; y++) { smb_map[y][px] = 6; smb_map[y][px+1] = 18; }
    }
    smb_map[9][77] = 2; smb_map[9][78] = 3; smb_map[9][79] = 2;
    for (int x = 80; x <= 87; x++) smb_map[5][x] = 2;
    for (int x = 91; x <= 93; x++) smb_map[5][x] = 2;
    smb_map[5][94] = 3; smb_map[9][94] = 2;
    smb_map[9][100] = 2; smb_map[9][101] = 2;
    smb_map[9][106] = 3; smb_map[9][109] = 3; smb_map[9][112] = 3; smb_map[5][109] = 3;
    smb_map[9][118] = 2;
    for (int x = 121; x <= 123; x++) smb_map[5][x] = 2;
    smb_map[5][128] = 2; smb_map[5][129] = 3; smb_map[5][130] = 3; smb_map[5][131] = 2;
    smb_map[9][129] = 2; smb_map[9][130] = 2;
    for (int s = 0; s < 4; s++) for (int y = 12 - s; y <= 12; y++) smb_map[y][134 + s] = 7;
    for (int s = 0; s < 4; s++) for (int y = 12 - s; y <= 12; y++) smb_map[y][143 - s] = 7;
    for (int s = 0; s < 4; s++) for (int y = 12 - s; y <= 12; y++) smb_map[y][148 + s] = 7;
    for (int y = 9; y <= 12; y++) smb_map[y][152] = 7;
    for (int s = 0; s < 4; s++) for (int y = 12 - s; y <= 12; y++) smb_map[y][158 - s] = 7;
    smb_map[9][168] = 2; smb_map[9][169] = 2; smb_map[9][170] = 3; smb_map[9][171] = 2;
    for (int s = 0; s < 8; s++) for (int y = 12 - s; y <= 12; y++) smb_map[y][181 + s] = 7;
    for (int y = 5; y <= 12; y++) smb_map[y][189] = 7;
    smb_map[12][198] = 7;
    for (int y = 3; y <= 11; y++) smb_map[y][198] = 13;
    for (int y = 8; y <= 12; y++) for (int x = 202; x <= 206; x++) smb_map[y][x] = 12;
    for (int r = 0; r < SMB_ROWS; r++) for (int c = 0; c < SMB_COLS; c++) smb_draw_tile32_to_prebg(c, r, smb_map[r][c]);
}
static int smb_solid(uint8_t t) { return ((t >= 1 && t <= 7) || t == 17 || t == 18); }
static int smb_chr_glyph(char c) {
    if (c >= '0' && c <= '9') return 256 + (c - '0');
    if (c >= 'A' && c <= 'Z') return 256 + 10 + (c - 'A');
    if (c == '-') return 256 + 0x28;
    if (c == '*') return 256 + 0x29;
    return -1;
}
static void smb_puts(int x, int y, const char *s, uint8_t fg) {
    for (int i = 0; s[i] && x + i * 16 < 624; i++) {
        int g = smb_chr_glyph(s[i]);
        if (g < 0) continue;
        const uint8_t *chr = smb_chr[g];
        for (int dy = 0; dy < 16; dy++) {
            uint8_t *dst = vram + (y + dy) * 640 + x + i * 16;
            const uint8_t *row = chr + (dy >> 1) * 8;
            for (int dx = 0; dx < 16; dx++) {
                uint8_t px = row[dx >> 1];
                if (px) dst[dx] = (px == 3) ? 6 : fg;
            }
        }
    }
}
typedef struct { int x, y, vx, vy, type, state, timer; } SmbEnt;
void run_smb(void) {
    int saved_fmode = fmode; fmode = 1; mouse_show(0);
    *(volatile uint16_t *)0xF00020 = 0; *(volatile uint16_t *)0xF00022 = 0; *(volatile uint16_t *)0xF00024 = 640;
    *(volatile uint32_t *)0xF00000 = 0x110000;
    smb_set_nes_palette(smb_cur_stage == 1 || smb_cur_stage == 3); smb_build_rom_graphics(); smb_build_level(0); smb_spr_clear(); smb_dma_fill(0x110000, 640 * 480, 0); smb_dma_fill(0x160000, 640 * 480, 0);
    SmbEnt ents[24] = {
        {22*32, 12*32, -2, 0, 1, 1, 0}, {40*32, 12*32, -2, 0, 1, 1, 0},
        {51*32, 12*32, -2, 0, 1, 1, 0}, {53*32, 12*32, -2, 0, 1, 1, 0},
        {80*32,  4*32, -2, 0, 1, 1, 0}, {82*32,  4*32, -2, 0, 1, 1, 0},
        {97*32, 12*32, -2, 0, 1, 1, 0}, {99*32, 12*32, -2, 0, 1, 1, 0},
        {107*32,11*32, -2, 0, 5, 1, 0},
        {114*32,12*32, -2, 0, 1, 1, 0}, {116*32,12*32, -2, 0, 1, 1, 0},
        {124*32,12*32, -2, 0, 1, 1, 0}, {126*32,12*32, -2, 0, 1, 1, 0},
        {174*32,12*32, -2, 0, 1, 1, 0}, {176*32,12*32, -2, 0, 1, 1, 0}
    };
    uint32_t page = 0x160000;
    int dirty_bg = 1;
    int mx = 3 * 32, my = 12 * 32, vx = 0, vy = 0, on_g = 1, dir = 1, jump_hold = 0;
    int cam = 0, coins = 0, score = 0, power = 0, duck = 0, invuln = 0, under = 0, tick = 0, wf = 0;
    while (1) {
        tick++;
        if (invuln > 0) invuln--;
        if (!under) {
            int target_cam = mx - 240;
            if (target_cam > cam) cam = target_cam;
            if (cam > SMB_W - 640) cam = SMB_W - 640;
        } else cam = 0;
        BORDER_COLOR = 0;
        vram = (uint8_t *)page;
        for (int y = 0; y < 480; y++) {
            *(volatile uint32_t *)0xF00010 = SMB_PRE_BG + (uint32_t)y * SMB_W + cam;
            *(volatile uint32_t *)0xF00014 = page + (uint32_t)y * 640;
            *(volatile uint32_t *)0xF00018 = 640;
            *(volatile uint8_t  *)0xF0001F = 2;
        }
        char b1[16], b2[16]; int_to_buf(score, b1); int_to_buf(coins, b2);
        smb_puts(48, 16, "MARIO", 15); smb_puts(48, 34, b1, 15);
        smb_puts(224, 34, "*0", 14); smb_puts(256, 34, b2, 15);
        smb_puts(368, 16, "WORLD", 15); char w_str[4] = { '1', '-', under ? 'U' : (char)('1' + smb_cur_stage), 0 }; smb_puts(384, 34, w_str, 15);
        smb_puts(496, 16, "POWER", 15); smb_puts(496, 34, (power == 2) ? "FIRE" : ((power == 1) ? "SUPER" : "SMALL"), 14);
        uint8_t flip = (dir < 0) ? 4 : 0;
        int vis = !(invuln && (tick & 2));
        smb_spr_set(61, 700, 0, 0, 0);
        if (!vis) { smb_spr_set(60, 700, 0, 0, 0); }
        else if (power == 0) {
            static const uint8_t run3[4] = { 1, 2, 3, 2 };
            int skidding = (on_g && ((dir < 0 && vx > 2) || (dir > 0 && vx < -2)));
            uint8_t p = (!on_g && (vy < 0 || vy > 4)) ? 56 : (skidding ? 57 : ((vx == 0) ? 0 : run3[wf & 3]));
            smb_spr_set(60, mx - cam, my, p, 3 | flip);
            smb_spr_set(61, 700, 0, 0, 0);
        } else {
            uint8_t base = (power == 2) ? 9 : 4;
            if (duck) {
                smb_spr_set(60, mx - cam, my + 32, base + 4, 3 | flip);
                smb_spr_set(61, 700, 0, 0, 0);
            } else {
                uint8_t bot = (!on_g && (vy < 0 || vy > 4)) ? (base + 3) : ((vx == 0) ? (base + 1) : (uint8_t)(base + 1 + (wf & 1)));
                smb_spr_set(60, mx - cam, my, base, 3 | flip);
                smb_spr_set(61, mx - cam, my + 32, bot, 3 | flip);
            }
        }
        int sl = 4;
        for (int i = 0; i < 24 && sl < 62; i++) {
            if (!ents[i].state) continue;
            int sx = ents[i].x - cam;
            if (sx < -32 || sx > 640) continue;
            int tp = ents[i].type;
            if (tp == 5 && ents[i].state == 1) {
                uint8_t f = (ents[i].vx > 0) ? 4 : 0;
                uint8_t kf = (uint8_t)((tick >> 3) & 1);
                smb_spr_set(sl++, sx, ents[i].y - 16, 44 + kf * 2, 3 | f);
                smb_spr_set(sl++, sx, ents[i].y + 16, 45 + kf * 2, 3 | f);
            } else {
                uint8_t ep = 38, ea = 3;
                if (tp == 1) {
                    if (ents[i].state == 2) ep = 40;
                    else if ((tick >> 3) & 1) ea = 7;
                }
                else if (tp == 2) ep = 41;
                else if (tp == 3) ep = 43;
                else if (tp == 4) ep = 42;
                else if (tp == 5) ep = 50;
                else if (tp == 6) ep = 48;
                else if (tp == 7) ep = 49;
                smb_spr_set(sl++, sx, ents[i].y, ep, ea);
            }
        }
        while (sl < 60) smb_spr_set(sl++, 700, 0, 0, 0);
        { uint32_t t = *(volatile uint32_t *)0xF00008; while (*(volatile uint32_t *)0xF00008 == t) {} }
        *(volatile uint32_t *)0xF00000 = page;
        page = (page == 0x160000) ? 0x110000 : 0x160000;
        uint8_t k = KEY_IN, pad = SMB_PAD;
        if (k == 'm' || k == 'M') { smb_muted = !smb_muted; if (smb_muted) smb_snd_off(); }
        if (k == 27) { smb_spr_clear(); smb_snd_off(); smb_restore_palette(); *(volatile uint32_t *)0xF00000 = 0x110000; vram = (uint8_t *)0x110000; fmode = saved_fmode; mouse_show(1); return; }
        int left  = (pad & 1) || k == 19 || k == 'a' || k == 'A';
        int right = (pad & 2) || k == 20 || k == 'd' || k == 'D';
        int down  = (pad & 8) || k == 18 || k == 's' || k == 'S';
        int jump  = (pad & 4) || k == 17 || k == 32 || k == 'w' || k == 'W';
        int fire  = (k == 13 || k == 'z' || k == 'Z' || k == 'x' || k == 'X');
        duck = (power > 0 && down && on_g);
        if (!under && down && on_g && mx >= 56 * 32 && mx <= 59 * 32 && my + (power ? 64 : 32) == 9 * 32) {
            smb_sfx(300, 800, 6, 22); under = 1; smb_set_nes_palette(1); smb_build_level(1); dirty_bg = 1;
            for (int i = 0; i < 24; i++) ents[i].state = 0;
            for (int c = 4; c <= 10; c++) {
                ents[c - 4] = (SmbEnt){c * 32, 5 * 32, 0, 0, 3, 1, 9999};
                ents[c + 3] = (SmbEnt){c * 32, 8 * 32, 0, 0, 3, 1, 9999};
            }
            mx = 2 * 32; my = 2 * 32; vx = 0; vy = 0; continue;
        }
        if (under && right && on_g && mx >= 16 * 32 - 8) {
            smb_sfx(300, 800, 6, 22); under = 0; smb_set_nes_palette(0); smb_build_level(0);
            for (int i = 0; i < 24; i++) ents[i].state = 0;
            mx = 163 * 32; my = (power ? 9 : 10) * 32; cam = 158 * 32; vx = 0; vy = 0; continue;
        }
        if (fire && power == 2) {
            int fcnt = 0;
            for (int i = 0; i < 24; i++) if (ents[i].state && ents[i].type == 6) fcnt++;
            if (fcnt < 2) for (int i = 0; i < 24; i++) if (!ents[i].state) {
                ents[i] = (SmbEnt){mx + (dir > 0 ? 24 : -8), my + 16, dir * 11, 4, 6, 1, 90};
                smb_sfx(220, 480, 6, 8); break;
            }
        }
        if (!duck && left) { dir = -1; if (vx > -9) vx--; }
        else if (!duck && right) { dir = 1; if (vx < 9) vx++; }
        else { if (vx > 0) vx--; else if (vx < 0) vx++; }
        if (jump && on_g) { vy = -17; on_g = 0; jump_hold = 10; smb_sfx(420, 160, 6, 12); }
        else if (jump && jump_hold > 0 && vy < 0) { vy -= 1; jump_hold--; }
        else jump_hold = 0;
        int h_box = (power > 0 && !duck) ? 64 : 32;
        int y_off = (power > 0 && duck) ? 32 : 0;
        mx += vx;
        if (mx < cam) mx = cam;
        int c_l = (mx + 4) / 32, c_r = (mx + 27) / 32, r_t = (my + y_off + 4) / 32, r_b = (my + y_off + h_box - 4) / 32;
        if (c_l >= 0 && c_r < SMB_COLS && r_t >= 0 && r_b < SMB_ROWS) {
            if (vx > 0 && (smb_solid(smb_map[r_t][c_r]) || smb_solid(smb_map[r_b][c_r]))) { mx = c_r * 32 - 28; vx = 0; }
            if (vx < 0 && (smb_solid(smb_map[r_t][c_l]) || smb_solid(smb_map[r_b][c_l]))) { mx = (c_l + 1) * 32 - 4; vx = 0; }
        }
        my += vy; if (vy < 14) vy += 2; on_g = 0;
        c_l = (mx + 6) / 32; c_r = (mx + 25) / 32; r_t = (my + y_off) / 32; r_b = (my + y_off + h_box - 1) / 32;
        if (vy < 0 && r_t >= 0 && r_t < SMB_ROWS) {
            for (int c = c_l; c <= c_r; c++) if (c >= 0 && c < SMB_COLS && smb_solid(smb_map[r_t][c])) {
                my = (r_t + 1) * 32 - y_off; vy = 2;
                if (smb_map[r_t][c] == 3) {
                    smb_map[r_t][c] = 4; smb_draw_tile32_to_prebg(c, r_t, 4); dirty_bg = 1;
                    if (c == 21 || c == 78 || c == 109) {
                        int item_t = (power == 0) ? 2 : 4;
                        for (int e = 0; e < 24; e++) if (!ents[e].state) { ents[e] = (SmbEnt){c*32, (r_t-1)*32, (item_t == 2) ? 3 : 0, 0, item_t, 1, 0}; break; }
                        smb_sfx(500, 180, 6, 15);
                    } else {
                        coins++; score += 200;
                        for (int e = 0; e < 24; e++) if (!ents[e].state) { ents[e] = (SmbEnt){c*32, (r_t-1)*32, 0, -8, 3, 1, 14}; break; }
                        smb_sfx(240, 120, 6, 12);
                    }
                } else if (smb_map[r_t][c] == 2 && power > 0) {
                    smb_map[r_t][c] = 0; smb_draw_tile32_to_prebg(c, r_t, 0); dirty_bg = 1; score += 50; smb_sfx(700, 900, 6, 10);
                    int bvx[4] = {-4, 4, -3, 3}, bvy[4] = {-13, -13, -8, -8}, bx0[4] = {0, 16, 0, 16}, by0[4] = {0, 0, 16, 16};
                    for (int kb = 0; kb < 4; kb++) for (int e = 0; e < 24; e++) if (!ents[e].state) {
                        ents[e] = (SmbEnt){c*32 + bx0[kb], r_t*32 + by0[kb], bvx[kb], bvy[kb], 7, 1, 28}; break;
                    }
                } else smb_sfx(600, 750, 5, 8);
            }
        } else if (vy >= 0 && r_b >= 0 && r_b < SMB_ROWS) {
            for (int c = c_l; c <= c_r; c++) if (c >= 0 && c < SMB_COLS && smb_solid(smb_map[r_b][c])) {
                my = r_b * 32 - y_off - h_box; vy = 0; on_g = 1;
            }
        }
        for (int i = 0; i < 24; i++) {
            if (!ents[i].state) continue;
            int tp = ents[i].type;
            if (tp == 7) { ents[i].x += ents[i].vx; ents[i].y += ents[i].vy; ents[i].vy += 2; if (--ents[i].timer <= 0 || ents[i].y > 480) ents[i].state = 0; continue; }
            if (tp == 3 && !under) { ents[i].y += ents[i].vy; ents[i].vy++; if (--ents[i].timer <= 0) ents[i].state = 0; continue; }
            if (ents[i].state == 2) { if (--ents[i].timer <= 0) ents[i].state = 0; continue; }
            if (!under && (ents[i].x < cam - 64 || ents[i].x > cam + 700)) { if (tp == 6) ents[i].state = 0; continue; }
            ents[i].x += ents[i].vx;
            int ec = (ents[i].vx > 0 ? ents[i].x + 28 : ents[i].x + 4) / 32, er = (ents[i].y + 16) / 32;
            if (ec >= 0 && ec < SMB_COLS && er >= 0 && er < SMB_ROWS && smb_solid(smb_map[er][ec])) {
                if (tp == 6) { ents[i].state = 0; continue; }
                ents[i].vx = -ents[i].vx; if (tp == 5 && ents[i].state == 4) smb_sfx(600, 750, 5, 6);
            }
            if (tp != 3 && tp != 4) {
                ents[i].y += ents[i].vy; if (ents[i].vy < 12) ents[i].vy += 2;
                int fb = (ents[i].y + 31) / 32, fc = (ents[i].x + 16) / 32;
                if (fc >= 0 && fc < SMB_COLS && fb >= 0 && fb < SMB_ROWS && smb_solid(smb_map[fb][fc])) {
                    ents[i].y = fb * 32 - 32; ents[i].vy = (tp == 6) ? -9 : 0;
                }
            }
            if (ents[i].y > 480) ents[i].state = 0;
            if (tp == 6 || (tp == 5 && ents[i].state == 4)) {
                for (int j = 0; j < 24; j++) if (i != j && ents[j].state == 1 && (ents[j].type == 1 || ents[j].type == 5)) {
                    int ddx = ents[i].x - ents[j].x; if (ddx < 0) ddx = -ddx; int ddy = ents[i].y - ents[j].y; if (ddy < 0) ddy = -ddy;
                    if (ddx < 28 && ddy < 28) { ents[j].state = 0; score += 200; smb_sfx(500, 220, 6, 8); if (tp == 6) ents[i].state = 0; }
                }
                if (tp == 6) { if (--ents[i].timer <= 0) ents[i].state = 0; continue; }
            }
            int dx = ents[i].x - mx; if (dx < 0) dx = -dx;
            int dy = ents[i].y - (my + y_off + h_box - 32); if (dy < 0) dy = -dy;
            if (dx < 26 && dy < 28) {
                if (tp == 3 && under) { ents[i].state = 0; coins++; score += 200; smb_sfx(240, 120, 6, 10); }
                else if (tp == 2) { ents[i].state = 0; if (power == 0) { power = 1; my -= 32; } score += 1000; smb_sfx(450, 140, 6, 18); }
                else if (tp == 4) { ents[i].state = 0; if (power == 0) my -= 32; power = 2; score += 1000; smb_sfx(450, 140, 6, 18); }
                else if (tp == 5 && ents[i].state == 3) { ents[i].state = 4; ents[i].vx = (mx < ents[i].x) ? 10 : -10; score += 400; smb_sfx(500, 220, 6, 10); }
                else if (vy > 0 && (my + y_off + h_box - vy) <= ents[i].y + 16) {
                    vy = -12; score += 100; smb_sfx(500, 220, 6, 10);
                    if (tp == 5) { ents[i].state = 3; ents[i].vx = 0; } else { ents[i].state = 2; ents[i].timer = 16; }
                } else if (!invuln) {
                    if (power > 0) { power = 0; invuln = 60; smb_sfx(250, 650, 6, 15); }
                    else { mx = 3 * 32; my = 12 * 32; vx = 0; vy = 0; cam = 0; smb_sfx(300, 800, 6, 20); }
                }
            }
        }
        if (!under && ((smb_cur_stage < 3 && mx >= 198 * 32) || (smb_cur_stage == 3 && mx >= 193 * 32))) {
            smb_sfx(500, 130, 6, 25); score += 5000;
            smb_cur_stage = (smb_cur_stage + 1) & 3;
            smb_set_nes_palette(smb_cur_stage == 1 || smb_cur_stage == 3);
            smb_build_level(0); dirty_bg = 1;
            mx = 3 * 32; my = (power ? 11 : 12) * 32; cam = 0; vx = 0; vy = 0;
        }
        if (k >= '1' && k <= '4') {
            smb_cur_stage = k - '1'; under = 0;
            smb_set_nes_palette(smb_cur_stage == 1 || smb_cur_stage == 3);
            smb_build_level(0); dirty_bg = 1;
            mx = 3 * 32; my = (power ? 11 : 12) * 32; cam = 0; vx = 0; vy = 0;
        }
        if (my > 480) { power = 0; mx = 3 * 32; my = 12 * 32; vx = 0; vy = 0; cam = 0; smb_sfx(300, 800, 6, 20); }
        if (vx != 0) { if ((tick & 3) == 0) wf++; } else wf = 0;
    }
}
#endif
