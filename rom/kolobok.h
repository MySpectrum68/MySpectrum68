#ifndef KOLOBOK_H
#define KOLOBOK_H
#include <stdint.h>
#include "video.h"
#include "data.h"
#include "mouse.h"
#define KEY_PAD   (*(volatile uint8_t  *)0xF00902)
#define SCROLL_X  (*(volatile uint16_t *)0xF00020)
#define SCROLL_Y  (*(volatile uint16_t *)0xF00022)
#define FB_STRIDE (*(volatile uint16_t *)0xF00024)
#define SPR_PAT   ((volatile uint8_t   *)0x1E0000)
#define SPR_OAM   ((volatile uint8_t   *)0xF00500)
#define WORLD_W   3840
static int kb_muted = 0;
static void kb_snd_off(void) {
    *(volatile uint8_t *)0xF00708 = 0;
    for (int r = 0; r < 14; r++) *(volatile uint8_t *)(0xF00710 + r) = 0;
}
static void kb_beep(uint16_t per, uint8_t vol, int dur) {
    if (kb_muted) return;
    if (vol > 6) vol = 6;
    uint16_t p = (per > 40) ? (per / 3) : 120;
    *(volatile uint8_t *)(0xF00710 + 7) = 0x3E;
    for (int s = 0; s < 4; s++) {
        *(volatile uint8_t *)(0xF00710 + 0) = p & 0xFF;
        *(volatile uint8_t *)(0xF00710 + 1) = (p >> 8) & 0x0F;
        *(volatile uint8_t *)(0xF00710 + 8) = (vol > s * 2) ? (vol - s * 2) : 0;
        for (volatile int d = 0; d < dur * 160; d++) {}
        if (p > 16) p -= 6;
    }
    *(volatile uint8_t *)(0xF00710 + 8) = 0;
}
static void kb_dma_fill(uint32_t dst, uint32_t len, uint8_t val) {
    *(volatile uint32_t *)0xF00014 = dst; *(volatile uint32_t *)0xF00018 = len;
    *(volatile uint8_t  *)0xF0001C = val; *(volatile uint8_t  *)0xF0001F = 1;
}
static void kb_spr_set(int slot, int x, int y, uint8_t pat, uint8_t attr) {
    volatile uint8_t *s = SPR_OAM + slot * 8;
    if (x < -48 || x > 640 || y < 0 || y > 479) { s[5] = 0; return; }
    s[0] = (uint8_t)(x >> 8); s[1] = (uint8_t)(x & 0xFF);
    s[2] = (uint8_t)(y >> 8); s[3] = (uint8_t)(y & 0xFF);
    s[4] = pat; s[5] = attr;
}
static void kb_spr_clear_all(void) {
    for (int i = 0; i < 64; i++) SPR_OAM[i * 8 + 5] = 0;
}
static uint8_t kb_hex_col(char c) {
    if (c == '1') return 16;
    if (c == '1') return 16;
    if (c >= '0' && c <= '9') return (uint8_t)(c - '0');
    if (c >= 'A' && c <= 'F') return (uint8_t)(c - 'A' + 10);
    return 0;
}
static void kb_load_tile(int pat, const char *rows[16]) {
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++)
            SPR_PAT[pat * 256 + y * 16 + x] = kb_hex_col(rows[y][x]);
}
static void kb_build_patterns(void) {
    *(volatile uint32_t *)(0xF00100 + 16 * 4) = 0x00121212;
    *(volatile uint32_t *)(0xF00100 + 16 * 4) = 0x00121212;
    // Колобок 32x32 (TL=0, TR=1, BL=2, BR=3) ? художественный пиксель-арт с бликами и тенями
    static const char *hero_tl[16] = {
        "................",
        "...........11111",
        "........111EEEEE",
        "......11EEEEEEEE",
        ".....1EEEEFFEEFF",
        "....1EEEEFFFFFFF",
        "...1EEEEFFFFFFEE",
        "..1EEEEEFFFFEEEE",
        "..1EEEEEEEEEEEEE",
        ".1EEEEEEEEEEEEEE",
        ".1EEEEEEEEEEEEEE",
        ".1EEEEEEEEEEEEEE",
        ".1EEEEEEEEEEEEEE",
        ".16EEEEEEEEEEEEE",
        ".166EEEEEEEEEEEE",
        "..166EEEEEEEEEEE"
    };
    static const char *hero_tr[16] = {
        "................",
        "11111...........",
        "EEEEE111........",
        "EEEEEEEE11......",
        "EEEEEEEEEE1.....",
        "EEEEEEEEEEE1....",
        "..666....6661...",
        ".1FFF1..1FFF11..",
        ".1F111..1F1111..",
        ".1F111..1F1111..",
        ".1FFF1..1FFF11..",
        "..111....11161..",
        "............61..",
        "............61..",
        "...........661..",
        "..........661..."
    };
    static const char *hero_bl_idle[16] = {
        "..1666EEEEEEEEEE",
        "...16666EEEEEEEE",
        "....116666EEEEEE",
        "......11666666EE",
        "........11111111",
        "................",
        "......11111.....",
        ".....1222221....",
        ".....12FF22111..",
        ".....1222222221.",
        "....11111111111.",
        "................",
        "................",
        "................",
        "................",
        "................"
    };
    static const char *hero_br_idle[16] = {
        "EEEEEEEEE661....",
        "AAEEEEEE661.....",
        "AAEE222261......",
        "EEEE22211.......",
        "1111111.........",
        "................",
        "....11111.......",
        "...1222221......",
        "...12FF22111....",
        "...1222222221...",
        "..11111111111...",
        "................",
        "................",
        "................",
        "................",
        "................"
    };
    static const char *hero_bl_step[16] = {
        "..1666EEEEEEEEEE",
        "...16666EEEEEEEE",
        "....116666EEEEEE",
        "......11666666EE",
        "........11111111",
        "..11111.........",
        ".1222221........",
        ".12FF22111......",
        ".1222222221.....",
        "11111111111.....",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................"
    };
    static const char *hero_br_step[16] = {
        "EEEEEEEEE661....",
        "AAEEEEEE661.....",
        "AAEE222261......",
        "EEEE22211.......",
        "1111111.........",
        "................",
        ".......11111....",
        "......1222221...",
        "......12FF22111.",
        "......1222222221",
        ".....11111111111",
        "................",
        "................",
        "................",
        "................",
        "................"
    };
    kb_load_tile(0, hero_tl); kb_load_tile(1, hero_tr); kb_load_tile(2, hero_bl_idle); kb_load_tile(3, hero_br_idle);
    kb_load_tile(4, hero_tl); kb_load_tile(5, hero_tr); kb_load_tile(6, hero_bl_step); kb_load_tile(7, hero_br_step);
    // Дед (12 верх, 13 низ)
    static const char *ded_t[16] = {
        "....11111111....",
        "...1666666661...",
        "..166666666661..",
        "..111111111111..",
        "...1EEEEEEEE1...",
        "...1E11EE11E1...",
        "...1EEEEEEEE1...",
        "...1EEEAAEEE1...",
        "..1FFFFFFFFFF1..",
        "..1FFFFFFFFFF1..",
        "...1FFFFFFFF1...",
        "...1FFFFFFFF1...",
        "....1FFFFFF1....",
        "....1FFFFFF1....",
        ".....1FFFF1.....",
        "......1111......"
    };
    static const char *ded_b[16] = {
        "...111FFFF111...",
        "..19991FF19991..",
        ".19999911999991.",
        ".19999999999991.",
        ".1E1999999991E1.",
        ".1E1999999991E1.",
        "..112222222211..",
        "...1222EE2221...",
        "...1999999991...",
        "...1999999991...",
        "...1999999991...",
        "....11111111....",
        "....18811881....",
        "....18811881...",
        "...1888118881...",
        "...1111..1111..."
    };
    kb_load_tile(12, ded_t); kb_load_tile(13, ded_b);
    // Медведь (14 верх, 15 низ)
    static const char *bear_t[16] = {
        "..111......111..",
        ".16661111116661.",
        ".16E66666666E61.",
        "..166666666661..",
        "..166116611661..",
        "..166666666661..",
        "..166EEEEEE661..",
        "..16EE1111EE61..",
        "..16EEE11EEE61..",
        "...16EEEEEE61...",
        "....11666611....",
        "..111666666111..",
        ".16666EEEE66661.",
        ".1666EEEEEE6661.",
        "16666EEEEEE66661",
        "16666EEEEEE66661"
    };
    static const char *bear_b[16] = {
        "16666EEEEEE66661",
        "1E666EEEEEE666E1",
        ".1166EEEEEE6611.",
        "..1666EEEE6661..",
        "..166666666661..",
        "..166666666661..",
        "...1666666661...",
        "...1666116661...",
        "...1666116661...",
        "...1666116661...",
        "...1666116661...",
        "..166661166661..",
        "..1E6E6116E6E1..",
        "..11111..11111..",
        "................",
        "................"
    };
    kb_load_tile(14, bear_t); kb_load_tile(15, bear_b);
    // Кот (16 верх, 17 низ)
    static const char *cat_t[16] = {
        "..11........11..",
        ".1771......1771.",
        ".17A71111117A71.",
        ".17777777777771.",
        ".177CC7777CC771.",
        ".177C17777C1771.",
        "1177777AA7777711",
        ".17777777777771.",
        "111777FFFF777111",
        "...1777777771...",
        "....11777711....",
        "...1777FF7771...",
        "..1777FFFF7771..",
        "..1777FFFF7771..",
        "..1777FFFF7771..",
        "..1777FFFF7771.."
    };
    static const char *cat_b[16] = {
        "..1777FFFF77711.",
        "..17777FF7771771",
        "..17777777771881",
        "...1777777711771",
        "...1777117771771",
        "...177711777111.",
        "...1777117771...",
        "...1FFF11FFF1...",
        "..1FFFF11FFFF1..",
        "..11111..11111..",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................"
    };
    kb_load_tile(16, cat_t); kb_load_tile(17, cat_b);
}
static void kb_build_items_and_props(void) {
    // Огненный куст (18 верх, 19 низ)
    static const char *fire_t[16] = {
        ".......1........",
        "......1F1.......",
        ".....1FEF1..1...",
        "....1FEEEF11E1..",
        "..1.1FEEEF1FEF1.",
        ".1E11FEEEEFEEE1.",
        ".1FE1FEEEEEEEE1.",
        "1FEEEFEEAAAEEE1.",
        "1FEEEEEEAAAEEEE1",
        "1AEEEEEEAAAEEEE1",
        "1AAEEEEEAAAEEEA1",
        "1AAAEEEEAAAEEAA1",
        "1AAAAEEEEEEAAAA1",
        ".1AAAAEEEEAAAA1.",
        ".12AAAAEEAAAA21.",
        "..1222AAAA2221.."
    };
    static const char *fire_b[16] = {
        "..1222AAAA2221..",
        ".1222AAAAAA2221.",
        "1222AAAAAAAA2221",
        "122AAAAAAAAAA221",
        "122AAEEEEEEAA221",
        "122AEEEEEEEEA221",
        "122AEEFFFFEEA221",
        "122AEEFFFFEEA221",
        "122AEEEEEEEEA221",
        "1222AAAAAAAA2221",
        ".1222AAAAAA2221.",
        ".16222AAAA22261.",
        "..166222222661..",
        "...1666666661...",
        "....11111111....",
        "................"
    };
    kb_load_tile(18, fire_t); kb_load_tile(19, fire_b);
    // Кованые ворота (20 верх, 21 низ)
    static const char *gate_t[16] = {
        ".11..........11.",
        "1881........1881",
        "1881111111111881",
        "1888888888888881",
        "1881188118811881",
        "1881188118811881",
        "1881188118811881",
        "1881188118811881",
        "1888888888888881",
        "1881188118811881",
        "1881188118811881",
        "1881188118811881",
        "1881188118811881",
        "1881188118811881",
        "1881188118811881",
        "1881188118811881"
    };
    static const char *gate_b[16] = {
        "1881111111111881",
        "1881EEEEEEEE1881",
        "1881E66EE66E1881",
        "1881EE1111EE1881",
        "1881EE1111EE1881",
        "1881EEEEEEEE1881",
        "1881111111111881",
        "1881188118811881",
        "1881188118811881",
        "1881188118811881",
        "1888888888888881",
        "1881188118811881",
        "1881188118811881",
        "1881188118811881",
        "1888888888888881",
        "1111111111111111"
    };
    kb_load_tile(20, gate_t); kb_load_tile(21, gate_b);
    // Яблоко (22), Ведро пустое (23), Ведро с водой (24), Мёд (25), Ключ (26), Самовар (27), Зерно (28), Облако (29)
    static const char *apple[16] = {
        ".......1111.....",
        "......1661C1....",
        ".......111CC1...",
        "....11111111....",
        "...1EEEEEEEE1...",
        "..1EEEFFEEEEA1..",
        "..1EEFFFFEEEA1..",
        "..1EEFFEEEEAA1..",
        "..1EEEEEEEEAA1..",
        "..1EEEEEEEAAA1..",
        "...1EEEEEAAA1...",
        "....11EEEA11....",
        "......1111......",
        "................",
        "................",
        "................"
    };
    static const char *bucket_e[16] = {
        ".....111111.....",
        "....18888881....",
        "...1811111181...",
        "...1777777771...",
        "...17F7777781...",
        "...17F7777781...",
        "....17F77781....",
        "....18888881....",
        "....17F77781....",
        "....17F77781....",
        ".....177781.....",
        ".....111111.....",
        "................",
        "................",
        "................",
        "................"
    };
    static const char *bucket_w[16] = {
        ".....111111.....",
        "....18888881....",
        "...18BBBBBB81...",
        "...1BFBBBBBB1...",
        "...17F7777781...",
        "...17F7777781...",
        "....17F77781....",
        "....18888881....",
        "....17F77781....",
        "....17F77781....",
        ".....177781.....",
        ".....111111.....",
        "................",
        "................",
        "................",
        "................"
    };
    static const char *honey[16] = {
        ".....111111.....",
        "....1EEEEEE1....",
        "....1EFFFFE1....",
        ".....111111.....",
        "...1166666611...",
        "..1666EEEE6661..",
        "..166EFFFFE661..",
        "..166EFFFFE661..",
        "..1666EEEE6661..",
        "...1666666661...",
        "....11666611....",
        "......1111......",
        "................",
        "................",
        "................",
        "................"
    };
    static const char *key_spr[16] = {
        "................",
        "................",
        "................",
        "..1111..........",
        ".1EEEE1.........",
        ".1E11E111111111.",
        ".1E11EEEEEEEEEE1",
        ".1EEEE1111E11E1.",
        "..1111....E11E1.",
        "..........11.11.",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................"
    };
    static const char *samovar[16] = {
        "......1111......",
        ".....16EE61.....",
        "......1111......",
        "....11EEEE11....",
        "...1EEEFFEEE1...",
        "..11EEFFFFEE11..",
        ".161EEEEEEEE1E1.",
        ".161EEEEEEEE1E1.",
        "..11EEEEEEEE11..",
        "...1EEEEEEEE1...",
        "....11EEEE11....",
        ".....166661.....",
        "....16666661....",
        "....11111111....",
        "................",
        "................"
    };
    static const char *star[16] = {
        "................",
        ".......11.......",
        "......1EE1......",
        ".....1EFFE1.....",
        "..1111EFFE1111..",
        ".1EEEFFFFFFEEE1.",
        "..111EFFFFE111..",
        ".....1EFFE1.....",
        "....1EE11EE1....",
        "....11....11....",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................"
    };
    static const char *cloud[16] = {
        "................",
        "................",
        "......1111......",
        "....11FFFF11....",
        "..11FFFFFFFF11..",
        ".1FFFFFFFFFFFF1.",
        ".1FFFFFFFFFFFF1.",
        "1FFFFFFFFFFFFFF1",
        "177FFFFFFFFFF771",
        ".17777777777771.",
        "..111111111111..",
        "................",
        "................",
        "................",
        "................",
        "................"
    };
    kb_load_tile(22, apple); kb_load_tile(23, bucket_e); kb_load_tile(24, bucket_w);
    kb_load_tile(25, honey); kb_load_tile(26, key_spr); kb_load_tile(27, samovar);
    kb_load_tile(28, star);     static const char *hero_tr_jump[16] = {
        "................","11111...........","EEEEE111........","EEEEEEEE11......",
        "..666....6661...",".1FFF1..1FFF11..",".1F111..1F1111..",".1F111..1F1111..",
        ".1FFF1..1FFF11..","..111....1111...","............61..","............61..",
        "............61..","............61..","...........661..","..........661..."
    };
    static const char *hero_bl_jump[16] = {
        "..1666EEEEEEEEEE","...16666EEEEEEEE","....116666EEEEEE","......11666666EE",
        "...1111111111111","..1222221.......","..12FF22111.....","..1222222221....",
        ".11111111111....","................","................","................",
        "................","................","................","................"
    };
    static const char *hero_br_jump[16] = {
        "EEEEEEEEE661....","AAEE111EE661....","AAEE121EE61.....","EEEE11111.......",
        "1111111.........",".......11111....","......1222221...","......12FF22111.",
        "......1222222221",".....11111111111","................","................",
        "................","................","................","................"
    };
    static const char *hero_tr_blink[16] = {
        "................","11111...........","EEEEE111........","EEEEEEEE11......",
        "EEEEEEEEEE1.....","EEEEEEEEEEE1....","..666....6661...","............11..",
        ".11111..111111..","............11..","............11..","............61..",
        "............61..","............61..","...........661..","..........661..."
    };
    static const char *fire_t2[16] = {
        ".........1......","........1F1.....","...1...1FEF1....","..1E1.1FEEEF1...",
        ".1FEF1FEEEF1.1..",".1EEEFEEEEF11E1.",".1EEEEEEEEF1FE1.",".1EEEAAAEEEFEEF1",
        "1EEEEAAAEEEEEEF1","1EEEEAAAEEEEEEF1","1AEEEAAAEEEEEAA1","1AAEEAAAEEEEAAA1",
        "1AAAAEEEEEEAAAA1",".1AAAAEEEEAAAA1.",".12AAAAEEAAAA21.","..1222AAAA2221.."
    };
    static const char *fire_b2[16] = {
        "..1222AAAA2221..",".1222AAAAAA2221.","1222AAAAAAAA2221","122AAAAAAAAAA221",
        "122AAEEEEEEAA221","122AEEFFFFEEA221","122AEFFFFFFEA221","122AEEFFFFEEA221",
        "122AEEEEEEEEA221","1222AAAAAAAA2221",".1222AAAAAA2221.",".16222AAAA22261.",
        "..166222222661..","...1666666661...","....11111111....","................"
    };
    static const char *cat_b2[16] = {
        "..1777FFFF7771..","..17777FF7771...","..17777777771...","...17777777111..",
        "...1777117771771","...1777117771881","...1777117771771","...1FFF11FFF111.",
        "..1FFFF11FFFF1..","..11111..11111..","................","................",
        "................","................","................","................"
    };
    for(int i=0;i<256;i++) SPR_PAT[8*256+i]=SPR_PAT[i]; kb_load_tile(9, hero_tr_jump); kb_load_tile(10, hero_bl_jump); kb_load_tile(11, hero_br_jump);
    kb_load_tile(33, hero_tr_blink); kb_load_tile(34, fire_t2); kb_load_tile(35, fire_b2);     static const char *ded_t2[16] = {
        "................","....11111111....","...1666666661...","..166666666661..",
        "..111111111111..","...1EEEEEEEE1...","...1E11EE11E1...","...1EEEEEEEE1...",
        "...1EEEAAEEE1...","..1FFFFFFFFFF1..","..1FFFFFFFFFF1..","...1FFFFFFFF1...",
        "...1FFFFFFFF1...","....1FFFFFF1....",".....1FFFF1.....","......1111......"
    };
    static const char *ded_b2[16] = {
        "...111FFFF111...","..19991FF19991..",".19999911999991.",".19999999999991.",
        ".19991EE1999991.",".19991EE1999991.","..112222222211..","...1222EE2221...",
        "...1999999991...","...1999999991...","...1999999991...","....11111111....",
        "....18811881....","....18811881....","...1888118881...","...1111..1111..."
    };
    static const char *bear_t2[16] = {
        "..111......111..",".16661111116661.",".16E66666666E61.","..166666666661..",
        "..166116611661..","..166666666661..","..166EEEEEE661..","..16EE1111EE61..",
        "..16EEE11EEE61..","...16EEEEEE61...","....1166661111..","..1116666661661.",
        ".16666EEEE616E61",".1666EEEEEE16661","16666EEEEEE1661.","16666EEEEEE611.."
    };
    static const char *bear_b2[16] = {
        "16666EEEEEE66661","1E666EEEEEE66661",".1166EEEEEE6611.","..1666EEEE6661..",
        "..166666666661..","..166666666661..","...1666666661...","...1666116661...",
        "...1666116661...","...1666116661...","...1666116661...","..166661166661..",
        "..1E6E6116E6E1..","..11111..11111..","................","................"
    };
    kb_load_tile(37, ded_t2); kb_load_tile(38, ded_b2);
    kb_load_tile(39, bear_t2); kb_load_tile(40, bear_b2);
    kb_load_tile(36, cat_b2);
    kb_load_tile(29, cloud);
}
static void kb_meta_px(int base, int cols, int rows, int x, int y, uint8_t c) {
    if (x < 0 || x >= cols * 16 || y < 0 || y >= rows * 16) return;
    int pat = base + (y >> 4) * cols + (x >> 4);
    SPR_PAT[pat * 256 + (y & 15) * 16 + (x & 15)] = c;
}
static void kb_meta_box(int base, int cols, int rows, int x1, int y1, int x2, int y2, uint8_t c) {
    for (int y = y1; y <= y2; y++) for (int x = x1; x <= x2; x++) kb_meta_px(base, cols, rows, x, y, c);
}
static void kb_meta_hline(int base, int cols, int rows, int x1, int x2, int y, uint8_t c) {
    for (int x = x1; x <= x2; x++) kb_meta_px(base, cols, rows, x, y, c);
}
static void kb_build_env_tiles(void) {
    for (int p = 60; p < 156; p++) for (int i = 0; i < 256; i++) SPR_PAT[p * 256 + i] = 0;
    static const char *t_grass[16] = {
        "CECCCCCCCECCCCCC","CCCCCCCCCCCCCCCC","44C4444C4444C444","1414444144441444",
        "6666666666666666","66E6666666666666","6688666666666666","6878666666666666",
        "6666666666886666","6666666666866666","6666666666666666","6666866666E66666",
        "6666666666666666","6666666666668866","6666666666666666","1111111111111111"
    };
    static const char *t_log_mid[16] = {
        "1111111111111111","CCCECCCCCCCCECCC","4444444444444444","EEEEEEEEEEEEEEEE",
        "6666666666666666","6611166666666666","6666666666111166","2266666666666666",
        "6666661166666666","6666666666662266","6611166666666666","6666666666111666",
        "2222222222222222","1111111111111111","................","................"
    };
    static const char *t_log_l[16] = {
        "....111111111111","..11EEEEEEEEEEEE",".1EE6666EEEEEEEE","1EE66EE666666666",
        "1E66E11E66666666","1E6E1EE1E6666666","1E6E1EE1E6666666","1E66E11E66666666",
        "1EE66EE666666666",".1EE666622222222","..11EEEE22222222","....111111111111",
        "................","................","................","................"
    };
    static const char *t_log_r[16] = {
        "111111111111....","EEEEEEEEEEEE11..","EEEEEEEE6666EE1.","666666666EE66EE1",
        "66666666E11E66E1","6666666E1EE1E6E1","6666666E1EE1E6E1","66666666E11E66E1",
        "666666666EE66EE1","222222226666EE1.","22222222EEEE11..","111111111111....",
        "................","................","................","................"
    };
    static const char *t_stone[16] = {
        "1111111111111111","7777777177777771","8888888188888881","8878888188888781",
        "8888888188888881","8888888188888881","1111111111111111","7771777777777771",
        "8881888888888881","8881888878888881","8881888888888881","8881888888888781",
        "1111111111111111","8888888188888881","8888888188888881","1111111111111111"
    };
    static const char *t_crystal[16] = {
        "1111111111111111","FFFFFFFFFFFFFFFF","BBBBBBBBBBBBBBBB","B99BBBBBBFBBBBBB",
        "9999BBBBFFFBBBBB","B99BBBBBBFBBBBBB","BBBBBBBBBBBBBBBB","BBBB99BBBBBBBBBB",
        "BBB9999BBBBBFBBB","BBBB99BBBBBFFFBB","BBBBBBBBBBBBFBBB","9999999999999999",
        "1111111111111111","................","................","................"
    };
    static const char *t_water[16] = {
        "BBBBBBBBBBBBBBBB","FBBFBBBBBFBBFBBB","9999999999999999","99B99999999B9999",
        "9999999999999999","999999B999999999","9999999999999999","9999999999999999",
        "99B9999999999999","99999999999B9999","9999999999999999","9999999999999999",
        "1111111111111111","1111111111111111","1111111111111111","1111111111111111"
    };
    static const char *t_sun[16] = {
        ".......11.......","..1....EE....1..","...1..1EE1..1...","....11EEEE11....",
        "...1EEEEEEEE1...","..1EEEFFFFEEE1..",".1EEEFFFFFFEEE1.","11EEEFFFFFFEEE11",
        "11EEEFFFFFFEEE11",".1EEEFFFFFFEEE1.","..1EEEFFFFEEE1..","...1EEEEEEEE1...",
        "....11EEEE11....","...1..1EE1..1...","..1....EE....1..",".......11......."
    };
    static const char *t_moon[16] = {
        ".....11111......","...11EEEEE1.....","..1EEEFFFF1.....",".1EEEFFFF1......",
        ".1EEFFFF1.......","1EEEFFF1........","1EEEFFF1........","1EEEFFF1........",
        "1EEEFFF1........","1EEEFFF1........",".1EEFFFF1.......",".1EEEFFFF1......",
        "..1EEEFFFF1.....","...11EEEEE1.....",".....11111......","................"
    };
    kb_load_tile(30, t_grass); kb_load_tile(31, t_log_mid); kb_load_tile(42, t_log_l); kb_load_tile(43, t_log_r);
    kb_load_tile(44, t_stone); kb_load_tile(45, t_crystal); kb_load_tile(46, t_water);
    kb_load_tile(47, t_sun); kb_load_tile(48, t_moon);
    // 1. Ёлка 3x4 (48x64 px, паттерны 60..71) ? 1:1 без масштабирования
    kb_meta_box(60, 3, 4, 20, 48, 27, 63, 6);
    kb_meta_box(60, 3, 4, 19, 48, 19, 63, 16); kb_meta_box(60, 3, 4, 28, 48, 28, 63, 16);
    for (int tier = 0; tier < 3; tier++) {
        int y0 = 2 + tier * 13, h = 18 + tier * 2, mw = 11 + tier * 5;
        for (int r = 0; r < h; r++) {
            int w = 1 + (r * mw) / h;
            uint8_t c = (r > h - 4) ? 4 : ((r < 5) ? 12 : 4);
            kb_meta_hline(60, 3, 4, 24 - w, 24 + w, y0 + r, c);
            if (r < h - 3) kb_meta_hline(60, 3, 4, 24 - w + 1, 24, y0 + r, 12);
            kb_meta_px(60, 3, 4, 24 - w, y0 + r, 16); kb_meta_px(60, 3, 4, 24 + w, y0 + r, 16);
        }
        kb_meta_hline(60, 3, 4, 24 - mw, 24 + mw, y0 + h, 16);
    }
    // 2. Берёза 3x4 (48x64 px, паттерны 72..83) ? 1:1 без масштабирования
    kb_meta_box(72, 3, 4, 21, 28, 26, 63, 15);
    kb_meta_box(72, 3, 4, 20, 28, 20, 63, 16); kb_meta_box(72, 3, 4, 27, 28, 27, 63, 16);
    for (int y = 32; y < 62; y += 5) kb_meta_hline(72, 3, 4, (y & 2) ? 21 : 24, (y & 2) ? 23 : 26, y, 16);
    for (int dy = -16; dy <= 16; dy++)
        for (int dx = -18; dx <= 18; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= 290) {
                uint8_t c = (d2 > 235) ? 16 : ((dy > 6) ? 4 : ((dx < -4 && dy < -3) ? 14 : 12));
                kb_meta_px(72, 3, 4, 24 + dx, 18 + dy, c);
            }
        }
    // 3. Избушка Деда 5x4 (80x64 px, паттерны 84..103) ? 1:1 без масштабирования
    kb_meta_box(84, 5, 4, 54, 4, 62, 20, 8); kb_meta_box(84, 5, 4, 53, 3, 63, 5, 16);
    kb_meta_box(84, 5, 4, 12, 28, 67, 63, 6);
    for (int y = 28; y <= 63; y += 5) {
        kb_meta_hline(84, 5, 4, 10, 69, y, 16);
        kb_meta_hline(84, 5, 4, 11, 68, y + 1, 14);
    }
    for (int r = 0; r < 26; r++) {
        kb_meta_hline(84, 5, 4, 6 + r, 73 - r, 28 - r, (r & 3) ? 2 : 10);
        kb_meta_px(84, 5, 4, 6 + r, 28 - r, 16); kb_meta_px(84, 5, 4, 73 - r, 28 - r, 16);
    }
    kb_meta_box(84, 5, 4, 24, 37, 39, 52, 16); kb_meta_box(84, 5, 4, 26, 39, 37, 50, 14);
    kb_meta_hline(84, 5, 4, 26, 37, 44, 6); kb_meta_box(84, 5, 4, 31, 39, 32, 50, 6);
    kb_meta_box(84, 5, 4, 48, 38, 60, 63, 16); kb_meta_box(84, 5, 4, 50, 40, 58, 62, 14);
    // 4. Водяная мельница 4x4 (64x64 px, паттерны 104..119) ? 1:1
    kb_meta_box(104, 4, 4, 8, 22, 55, 63, 6);
    for (int y = 22; y <= 63; y += 6) kb_meta_hline(104, 4, 4, 8, 55, y, 16);
    for (int r = 0; r < 20; r++) kb_meta_hline(104, 4, 4, 4 + r, 59 - r, 22 - r, 2);
    for (int dy = -15; dy <= 15; dy++) for (int dx = -15; dx <= 15; dx++) {
        int d2 = dx * dx + dy * dy;
        if (d2 <= 225 && d2 >= 36) kb_meta_px(104, 4, 4, 32 + dx, 44 + dy, (d2 > 180) ? 16 : 8);
    }
    kb_meta_hline(104, 4, 4, 17, 47, 44, 16); kb_meta_box(104, 4, 4, 31, 29, 33, 59, 16);
    // 5. Хрустальная башня Кащея 4x6 (64x96 px, паттерны 120..143) ? 1:1
    kb_meta_box(120, 4, 6, 12, 28, 51, 95, 8);
    for (int y = 28; y < 96; y += 8) kb_meta_hline(120, 4, 6, 12, 51, y, 16);
    for (int r = 0; r < 26; r++) {
        int w = 1 + (r * 22) / 26;
        kb_meta_hline(120, 4, 6, 32 - w, 32 + w, 2 + r, (r < 8) ? 10 : 1);
    }
    kb_meta_box(120, 4, 6, 22, 40, 28, 54, 11); kb_meta_box(120, 4, 6, 35, 40, 41, 54, 11);
    kb_meta_box(120, 4, 6, 25, 70, 38, 95, 16); kb_meta_box(120, 4, 6, 27, 72, 36, 95, 11);
    // 6. Дальние холмы 4x2 (144..151) и ночные скалы 4x2 (152..159) ? 1:1
    for (int r = 0; r < 32; r++) {
        int w = 12 + (r * 20) / 32;
        kb_meta_hline(144, 4, 2, 32 - w, 32 + w, r, (r < 8) ? 12 : 4);
        kb_meta_px(144, 4, 2, 32 - w, r, 16); kb_meta_px(144, 4, 2, 32 + w, r, 16);
        int mw = 4 + (r * 28) / 32;
        kb_meta_hline(152, 4, 2, 32 - mw, 32 + mw, r, (r < 9) ? 15 : 1);
        kb_meta_px(152, 4, 2, 32 - mw, r, 16); kb_meta_px(152, 4, 2, 32 + mw, r, 16);
    }
}
static void kb_blit_meta1x(int sx, int sy, int base, int cols, int rows) {
    int total_w = cols * 16, total_h = rows * 16;
    if (sx <= -total_w || sx >= 640 || sy <= 18 - total_h || sy >= 448) return;
    for (int tr = 0; tr < rows; tr++) {
        int py0 = sy + tr * 16;
        if (py0 >= 448 || py0 + 16 <= 18) continue;
        for (int tc = 0; tc < cols; tc++) {
            int px0 = sx + tc * 16;
            if (px0 >= 640 || px0 + 16 <= 0) continue;
            const volatile uint8_t *tp = SPR_PAT + (base + tr * cols + tc) * 256;
            for (int dy = 0; dy < 16; dy++) {
                int y = py0 + dy;
                if (y < 18 || y >= 448) continue;
                uint8_t *dst = vram + y * 640;
                const volatile uint8_t *row = tp + dy * 16;
                for (int dx = 0; dx < 16; dx++) {
                    int x = px0 + dx;
                    if (x >= 0 && x < 640) { uint8_t c = row[dx]; if (c) dst[x] = c; }
                }
            }
        }
    }
}
static void kb_puts(int x, int y, const char *s, uint8_t fg, uint8_t bg) {
    for (int i = 0; s[i] && x + i * 8 < 640; i++) putc_xy(x + i * 8, y, s[i], fg, bg);
}
static void kb_draw_hero_meta(int sx, int sy, int dir, int wf, int blink) {
    uint8_t base = (wf == 99) ? 8 : ((wf == 1 || wf == 3) ? 4 : 0);
    uint8_t tr = (base == 0 && blink) ? 33 : (base + 1);
    if (dir >= 0) {
        kb_spr_set(56, sx, sy, base + 0, 1); kb_spr_set(57, sx + 16, sy, tr, 1);
        kb_spr_set(58, sx, sy + 16, base + 2, 1); kb_spr_set(59, sx + 16, sy + 16, base + 3, 1);
    } else {
        kb_spr_set(56, sx, sy, tr, 5); kb_spr_set(57, sx + 16, sy, base + 0, 5);
        kb_spr_set(58, sx, sy + 16, base + 3, 5); kb_spr_set(59, sx + 16, sy + 16, base + 2, 5);
    }
}
static void kb_dialog(const char *speaker, const char *l1, const char *l2) {
    *(volatile uint32_t *)0xF00000 = 0x110000; vram = (uint8_t *)0x110000;
    kb_spr_clear_all();
    draw_box(70, 140, 570, 260, 1);
    draw_line(70, 140, 570, 140, 14); draw_line(70, 260, 570, 260, 14);
    kb_puts(86, 152, speaker, 14, 1); kb_puts(86, 178, l1, 15, 1); kb_puts(86, 200, l2, 15, 1);
    kb_puts(86, 232, "[Пробел / Enter - продолжить]", 11, 1);
    kb_beep(900, 6, 20);
    for (int c = 0; c < 12; c++) (void)KEY_IN;
    while (1) { uint8_t k = KEY_IN; if (k == 13 || k == 32 || k == 27) break; }
}
typedef struct { int x1, y1, x2, y2; uint8_t col; } KbPlat;
typedef struct { int room, x, y, id, active; } KbObj;
static const char * const room_names[6] = {
    "1. ОПУШКА У ИЗБУШКИ ДЕДА", "2. БЕРЁЗОВАЯ РОЩА ПАСЕЧНИКА", "3. ЛЕСНОЙ РУЧЕЙ И КОЛОДЕЦ",
    "4. СТАРАЯ ВОДЯНАЯ МЕЛЬНИЦА", "5. ЧЁРНЫЙ МОСТ ЧЕРЕЗ ПРОПАСТЬ", "6. ХРУСТАЛЬНАЯ БАШНЯ КАЩЕЯ"
};
static const char * const item_names[7] = {
    "Пусто", "Золотое Яблоко", "Пустое Ведро", "Ведро с Водой", "Горшочек Мёда", "Ключ от Моста", "Солнечный Самовар"
};
static const KbPlat plats[6][6] = {
    { {0,416,639,447,4}, {40,330,180,346,6}, {240,260,380,276,6}, {440,320,580,336,6}, {0,0,0,0,0}, {0,0,0,0,0} },
    { {0,416,639,447,4}, {80,330,220,346,12}, {280,250,420,266,12}, {460,180,600,196,12}, {0,0,0,0,0}, {0,0,0,0,0} },
    { {0,416,250,447,4}, {360,416,639,447,4}, {220,330,390,346,13}, {100,240,230,256,6}, {430,250,570,266,6}, {0,0,0,0,0} },
    { {0,416,639,447,4}, {60,330,210,346,6}, {260,250,410,266,6}, {0,0,0,0,0}, {120,140,240,156,6}, {0,0,0,0,0} },
    { {0,416,180,447,8}, {460,416,639,447,8}, {180,416,460,432,6}, {140,310,270,326,8}, {360,240,490,256,8}, {0,0,0,0,0} },
    { {0,416,639,447,8}, {80,330,220,346,11}, {400,330,540,346,11}, {200,240,420,256,11}, {240,150,380,166,14}, {0,0,0,0,0} }
};
static void kb_blit_tile4x(int sx, int sy, int pat) {
    if (sx <= -64 || sx >= 640) return;
    const volatile uint8_t *tp = SPR_PAT + pat * 256;
    for (int dy = 0; dy < 64; dy++) {
        int y = sy + dy;
        if (y < 18 || y >= 448) continue;
        uint8_t *dst = vram + y * 640;
        const volatile uint8_t *row = tp + (dy >> 2) * 16;
        for (int dx = 0; dx < 64; dx++) {
            int x = sx + dx;
            if (x >= 0 && x < 640) {
                uint8_t c = row[dx >> 2];
                if (c) dst[x] = c;
            }
        }
    }
}
#define PRE_BG 0x200000UL
static void kb_prerender_world(void) {
    uint8_t *old_v = vram;
    vram = (uint8_t *)0x110000;
    for (int r = 0; r < 6; r++) {
        int night = (r >= 4), cam = r * 640;
        kb_dma_fill(0x110000 + 640 * 18, 640 * 430, night ? 0 : 13);
        int h_shift = (cam >> 1) & 63;
        for (int hx = -h_shift - 64; hx < 704; hx += 64) kb_blit_meta1x(hx, 384, night ? 152 : 144, 4, 2);
        int tree_cam = (cam * 3) >> 2;
        for (int tx = (tree_cam / 88) * 88; tx < tree_cam + 700; tx += 88)
            if (tx < 1850) kb_blit_meta1x(tx - tree_cam, 352, (tx >= 480 && tx < 960) ? 72 : 60, 3, 4);
        kb_blit_meta1x(16 - cam, 352, 84, 5, 4);
        kb_blit_meta1x(2320 - cam, 352, 104, 4, 4);
        kb_blit_meta1x(3480 - cam, 320, 120, 4, 6);
        if (r == 2) {
            for (int wx_w = 1530; wx_w < 1640; wx_w += 16)
                for (int wy_w = 416; wy_w < 448; wy_w += 16)
                    for (int dy = 0; dy < 16; dy++) for (int dx = 0; dx < 16; dx++) {
                        int sx = wx_w + dx - cam;
                        if (sx >= 0 && sx < 640) vram[(wy_w + dy) * 640 + sx] = SPR_PAT[46 * 256 + dy * 16 + (dx & 15)];
                    }
        }
        for (int rr = 0; rr < 6; rr++) for (int i = 0; i < 6; i++) {
            if (plats[rr][i].x2 <= 0) continue;
            int wx1 = rr * 640 + plats[rr][i].x1, wx2 = rr * 640 + plats[rr][i].x2;
            int x1 = wx1 - cam, x2 = wx2 - cam;
            if (x2 < 0 || x1 > 639) continue;
            if (x1 < 0) x1 = 0; if (x2 > 639) x2 = 639;
            uint8_t col = plats[rr][i].col;
            int is_g = (plats[rr][i].y2 - plats[rr][i].y1 >= 24);
            int bpat = is_g ? ((col == 8) ? 44 : 30) : ((col == 11 || col == 14) ? 45 : ((col == 8) ? 44 : 31));
            for (int y = plats[rr][i].y1; y <= plats[rr][i].y2 && y < 448; y++) {
                if (!is_g && (y - plats[rr][i].y1) >= 14) break;
                int ty16 = ((y - plats[rr][i].y1) & 15) * 16;
                uint8_t *dst = vram + y * 640;
                const volatile uint8_t *tp_mid = SPR_PAT + bpat * 256 + ty16;
                for (int x = x1; x <= x2; x++) {
                    int rel_x = x + cam - wx1, dist_r = wx2 - (x + cam), tx = rel_x & 15;
                    const volatile uint8_t *tp = tp_mid;
                    if (!is_g && bpat == 31) {
                        if (rel_x < 16) { tp = SPR_PAT + 42 * 256 + ty16; tx = rel_x; }
                        else if (dist_r < 16) { tp = SPR_PAT + 43 * 256 + ty16; tx = 15 - dist_r; }
                    }
                    uint8_t c = tp[tx];
                    if (c) dst[x] = (night && bpat == 30 && c == 12) ? 7 : c;
                }
            }
        }
        for (int y = 18; y < 448; y++) {
            *(volatile uint32_t *)0xF00010 = 0x110000UL + y * 640;
            *(volatile uint32_t *)0xF00014 = PRE_BG + (uint32_t)(y - 18) * WORLD_W + r * 640;
            *(volatile uint32_t *)0xF00018 = 640;
            *(volatile uint8_t  *)0xF0001F = 2;
        }
    }
    vram = old_v;
}
void run_kolobok(void) {
    int saved_fmode = fmode; fmode = 1; mouse_show(0);
    SCROLL_X = 0; SCROLL_Y = 0; FB_STRIDE = 640;
    *(volatile uint32_t *)0xF00000 = 0x110000;
    kb_build_patterns(); kb_build_items_and_props(); kb_build_env_tiles();
        kb_prerender_world();
    {
        static const char *h_face[16] = {
            "................","11111...........","EEEEE111........","EEEEEEEE11......",
            "EEEEEEEEEE1.....","EEEEEEEEEEE1....","..666....6661...",".1FFF1..1FFF11..",
            ".1F111..1F1111..",".1F111..1F1111..",".1FFF1..1FFF11..","..111....11161..",
            "............61..","............61..","...........661..","..........661..."
        };
            static const char *h_face_solid[16] = {
        "................","11111...........","EEEEE111........","EEEEEEEE11......",
        "EEEEEEEEEE1.....","EEEEEEEEEEE1....","EE666EEEE6661...","E1FFF1EE1FFF11..",
        "E1F111EE1F1111..","E1F111EE1F1111..","E1FFF1EE1FFF11..","EE111EEEE11161..",
        "EEEEEEEEEEEE61..","EEEEEEEEEEEE61..","EEEEEEEEEEE661..","EEEEEEEEEE661..."
    };
    static const char *h_face_blink[16] = {
        "................","11111...........","EEEEE111........","EEEEEEEE11......",
        "EEEEEEEEEE1.....","EEEEEEEEEEE1....","EE666EEEE6661...","EEEEEEEEEEEE11..",
        "E11111EE111111..","EEEEEEEEEEEE11..","EEEEEEEEEEEE11..","EEEEEEEEEEEE61..",
        "EEEEEEEEEEEE61..","EEEEEEEEEEEE61..","EEEEEEEEEEE661..","EEEEEEEEEE661..."
    };
    kb_load_tile(1, h_face_solid);
    kb_load_tile(5, h_face_solid);
    kb_load_tile(9, h_face_solid);
    kb_load_tile(33, h_face_blink);
    }
    kb_spr_clear_all();
    kb_dma_fill(0x110000, 640 * 480, 0);
    KbObj objs[20] = {
        {0,120,352,20,1}, {0,490,288,1,1}, {0,290,228,2,1}, {0,80,306,10,1}, {0,540,380,10,1},
        {1,330,358,21,1}, {1,510,156,10,1}, {1,130,306,10,1}, {2,150,216,10,1}, {2,490,226,10,1},
        {3,310,364,22,1}, {3,550,352,23,1}, {3,160,116,10,1}, {3,510,146,10,1},
        {4,520,352,24,1}, {4,190,286,10,1}, {4,410,216,10,1}, {5,298,118,6,1}, {5,130,306,10,1}, {5,460,306,10,1}
    };
    uint32_t page_buf = 0x160000;
    int inv[3] = {0, 0, 0}, wx = 60, py = 384, vy = 0, on_ground = 1, coyote = 0, jbuf = 0, dir = 1, stars = 0, energy = 100, tick = 0, wf = 0, cam = 0;
    kb_dialog("КОЛОБОК 32: ТАЙНА КАМЕННОГО ПОЯСА", "Кащей похитил Солнечный Самовар и запер его в Башне!", "Стрелки - бег/прыжок, Пробел - действие, M - звук, I - сброс");
    while (1) {
        tick++;
        int room = wx / 640; if (room < 0) room = 0; if (room > 5) room = 5;
        int night = (room >= 4);
        cam = wx - 300; if (cam < 0) cam = 0; if (cam > WORLD_W - 640) cam = WORLD_W - 640;
        vram = (uint8_t *)page_buf;
        BORDER_COLOR = night ? 0 : 13;
        for (int y = 18; y < 448; y++) {
            *(volatile uint32_t *)0xF00010 = PRE_BG + (uint32_t)(y - 18) * WORLD_W + cam;
            *(volatile uint32_t *)0xF00014 = page_buf + y * 640;
            *(volatile uint32_t *)0xF00018 = 640;
            *(volatile uint8_t  *)0xF0001F = 2;
        }
        kb_draw_hero_meta(wx - cam, py + 3, dir, (!on_ground) ? 99 : wf, ((tick % 140) > 132));
        for (int i = 0; i < 20; i++) {
            int s1 = 4 + i * 2, s2 = s1 + 1;
            if (!objs[i].active) { kb_spr_set(s1, 700, 0, 0, 0); kb_spr_set(s2, 700, 0, 0, 0); continue; }
            int sx = objs[i].room * 640 + objs[i].x - cam;
            int id = objs[i].id;
            if (id >= 20 && id <= 24) {
                uint8_t top_pat = (uint8_t)(12 + (id - 20) * 2), bot_pat = (uint8_t)(top_pat + 1), attr = 3;
                if (id == 20 && ((tick >> 6) & 1)) { top_pat = 37; bot_pat = 38; }
                else if (id == 21 && ((tick >> 6) & 1)) { top_pat = 39; bot_pat = 40; }
                else if (id == 22 && ((tick >> 4) & 1)) { bot_pat = 36; }
                else if (id == 23 && ((tick >> 3) & 1)) { top_pat = 34; bot_pat = 35; }
                kb_spr_set(s1, sx, objs[i].y, top_pat, attr); kb_spr_set(s2, sx, objs[i].y + 32, bot_pat, attr);
            } else {
                int ph = (tick >> 3) & 3;
                int bob = (ph == 1) ? -2 : ((ph == 2) ? -4 : ((ph == 3) ? -2 : 0));
                kb_spr_set(s1, sx, objs[i].y + bob, (id >= 1 && id <= 6) ? (uint8_t)(21 + id) : 28, 3);
                kb_spr_set(s2, 700, 0, 0, 0);
            }
        }
        for (int c = 0; c < 5; c++) {
            int cx = ((c * 170 - (cam >> 2) - (tick >> 2)) % 760 + 760) % 760 - 60;
            kb_spr_set(44 + c, cx, 36 + (c % 3) * 18, 29, night ? 0 : 3);
        }
        kb_spr_set(49, night ? (110 - ((cam - 2560) >> 4)) : (550 - (cam >> 4)), 34, night ? 48 : 47, 3);
        kb_dma_fill(page_buf, 640 * 18, 1);
        kb_puts(8, 0, room_names[room], 14, 1);
        char sb[16], eb[16]; int_to_buf(stars, sb);
        kb_puts(430, 0, "Зёрна:", 11, 1); kb_puts(486, 0, sb, 14, 1);
        int_to_buf(energy, eb);
        kb_puts(540, 0, "Сила:", 11, 1); kb_puts(588, 0, eb, 12, 1);
        kb_dma_fill(page_buf + 640 * 448, 640 * 32, 1);
        kb_puts(8, 456, "Рюкзак:", 14, 1);
        for (int s = 0; s < 3; s++) kb_puts(76 + s * 185, 456, item_names[inv[s]], inv[s] ? 15 : 8, 1);
        { uint32_t t = *(volatile uint32_t *)0xF00008; while (*(volatile uint32_t *)0xF00008 == t) {} }
        *(volatile uint32_t *)0xF00000 = page_buf;
        page_buf = (page_buf == 0x160000) ? 0x110000 : 0x160000;
        int moving = 0; uint8_t k = KEY_IN, pad = KEY_PAD;
        if (k == 'm' || k == 'M') { kb_muted = !kb_muted; if (kb_muted) kb_snd_off(); }
        if (k == 27) { kb_spr_clear_all(); kb_snd_off(); *(volatile uint32_t *)0xF00000 = 0x110000; vram = (uint8_t *)0x110000; fmode = saved_fmode; mouse_show(1); return; }
        if ((pad & 1) || k == 19 || k == 'a' || k == 'A') { wx -= 10; dir = -1; moving = 1; }
        if ((pad & 2) || k == 20 || k == 'd' || k == 'D') { wx += 10; dir = 1; moving = 1; }
        if (on_ground) coyote = 6; else if (coyote > 0) coyote--;
        if ((pad & 4) || k == 17 || k == 'w' || k == 'W') jbuf = 6; else if (jbuf > 0) jbuf--;
        if (jbuf > 0 && coyote > 0) { vy = -21; on_ground = 0; coyote = 0; jbuf = 0; kb_beep(700, 6, 12); }
        int lx = wx - room * 640;
        if (k == 'i' || k == 'I') {
            if (inv[0] != 0) for (int i = 0; i < 20; i++) if (!objs[i].active) {
                objs[i].active = 1; objs[i].room = room; objs[i].x = lx; objs[i].y = py; objs[i].id = inv[0];
                inv[0] = inv[1]; inv[1] = inv[2]; inv[2] = 0; kb_beep(1100, 6, 10); break;
            }
        } else if (k == 32 || k == 13) {
            int acted = 0;
            if (room == 2 && lx >= 230 && lx <= 370) for (int s = 0; s < 3; s++) if (inv[s] == 2) {
                inv[s] = 3; acted = 1; kb_dialog("ЛЕСНОЙ РУЧЕЙ", "Ты зачерпнул студёной ключевой воды!", "Теперь у тебя есть Ведро с Водой."); break;
            }
            for (int i = 0; i < 20 && !acted; i++) {
                if (!objs[i].active || objs[i].room != room) continue;
                int dx = objs[i].x - lx; if (dx < 0) dx = -dx;
                int oy = (objs[i].id >= 20) ? 384 : objs[i].y;
                int dy = oy - py; if (dy < 0) dy = -dy;
                if (dx < 46 && dy < 46) {
                    if (objs[i].id == 20) {
                        acted = 1; int win = 0; for (int s = 0; s < 3; s++) if (inv[s] == 6) win = 1;
                        if (win) {
                            kb_dialog("ПОБЕДА! СОЛНЕЧНЫЙ САМОВАР ВЕРНУЛСЯ!", "Дед и Бабка благодарят тебя, смелый Колобок!", "Игра пройдена!");
                            kb_spr_clear_all(); kb_snd_off(); *(volatile uint32_t *)0xF00000 = 0x110000; vram = (uint8_t *)0x110000; fmode = saved_fmode; mouse_show(1); return;
                        } else kb_dialog("ДЕД НА ЗАВАЛИНКЕ:", "Унёс Кащей наш Солнечный Самовар!", "Спроси у Медведя в роще - он подскажет дорогу.");
                    } else if (objs[i].id == 21) {
                        acted = 1; int u = 0;
                        for (int s = 0; s < 3; s++) if (inv[s] == 1) { inv[s] = 4; u = 1; kb_dialog("МЕДВЕДЬ-ПАСЕЧНИК:", "Спасибо за Золотое Яблочко!", "Держи Горшочек Мёда - Кот на мельнице его любит."); break; }
                        if (!u) kb_dialog("МЕДВЕДЬ-ПАСЕЧНИК:", "Отведать бы Золотого Яблочка...", "Оно растёт у избушки Деда!");
                    } else if (objs[i].id == 22) {
                        acted = 1; int u = 0;
                        for (int s = 0; s < 3; s++) if (inv[s] == 4) { inv[s] = 5; u = 1; kb_dialog("КОТ-МЕЛЬНИК:", "Мур-р! Душистый Горшочек Мёда!", "Возьми Ключ от Моста. Огонь залей водой из ручья!"); break; }
                        if (!u) kb_dialog("КОТ-МЕЛЬНИК:", "Пропущу к мосту за Горшочек Мёда от Медведя!", "А Огненный Куст боится воды из ручья.");
                    } else if (objs[i].id == 23) {
                        acted = 1; int u = 0;
                        for (int s = 0; s < 3; s++) if (inv[s] == 3) { inv[s] = 0; objs[i].active = 0; u = 1; kb_dialog("ОГНЕННЫЙ КУСТ ПОТУШЕН!", "Ты выплеснул воду на пламя.", "Путь на Чёрный Мост свободен!"); break; }
                        if (!u) kb_dialog("ОГНЕННЫЙ КУСТ:", "Жаркое пламя преграждает проход!", "Нужно набрать воды в ручье.");
                    } else if (objs[i].id == 24) {
                        acted = 1; int u = 0;
                        for (int s = 0; s < 3; s++) if (inv[s] == 5) { inv[s] = 0; objs[i].active = 0; u = 1; kb_dialog("ВОРОТА ОТКРЫТЫ!", "Ключ повернулся в замке.", "Впереди Башня Кащея!"); break; }
                        if (!u) kb_dialog("КОВАНЫЕ ВОРОТА:", "Висит тяжёлый золотой замок.", "Ключ от него хранит Кот-Мельник.");
                    } else if (objs[i].id >= 1 && objs[i].id <= 6) {
                        for (int s = 0; s < 3; s++) if (inv[s] == 0) { inv[s] = objs[i].id; objs[i].active = 0; acted = 1; kb_beep(500, 6, 10); break; }
                    }
                }
            }
        }
        for (int i = 0; i < 20; i++) if (objs[i].active && objs[i].room == room && objs[i].id == 10) {
            int dx = objs[i].x - lx; if (dx < 0) dx = -dx; int dy = objs[i].y - py; if (dy < 0) dy = -dy;
            if (dx < 32 && dy < 32) { objs[i].active = 0; stars++; if (energy < 100) energy += 10; kb_beep(400, 6, 8); }
        }
        for (int i = 0; i < 20; i++) if (objs[i].active && objs[i].room == room && (objs[i].id == 23 || objs[i].id == 24)) {
            int bx = room * 640 + objs[i].x; if (py + 32 > 360 && wx + 28 > bx && wx < bx + 32) wx = bx - 28;
        }
        int old_py = py; py += vy; if (vy < 16) vy += 2; on_ground = 0;
        for (int r = 0; r < 6; r++) for (int i = 0; i < 6; i++) {
            if (plats[r][i].x2 <= 0) continue;
            int px1 = r * 640 + plats[r][i].x1, px2 = r * 640 + plats[r][i].x2;
            if (wx + 26 >= px1 && wx + 6 <= px2 && vy >= 0 && old_py + 32 <= plats[r][i].y1 + 12 && py + 32 >= plats[r][i].y1) {
                py = plats[r][i].y1 - 32; vy = 0; on_ground = 1;
            }
        }
        if (py > 448) { kb_dialog("ОЙ! ОСТУПИЛСЯ!", "Ты угодил в воду или пропасть!", "Возвращаемся на берег..."); wx = room * 640 + 40; py = 384; vy = 0; }
        if (wx < 8) wx = 8; if (wx > WORLD_W - 40) wx = WORLD_W - 40;
        if (moving) { if ((tick & 3) == 0) wf = (wf + 1) & 3; } else wf = ((tick >> 4) & 1);
    }
}
#endif
