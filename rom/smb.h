#ifndef ROM_SMB_H
#define ROM_SMB_H

#include <stdint.h>
#include "../mario/smb_colors.h"
#include "../mario/smb_anim.h"
#include "../mario/smb_physics.h"
#include "../mario/smb_level_parser.h"
#include "../mario/smb_music_lib.h"

#define SMB_VRAM         ((volatile uint8_t *)0x120000)
#define SMB_OAM_PAT      ((volatile uint8_t *)0x1E0000)
#define SMB_OAM_REG      ((volatile uint16_t *)0xF00500)
#define SMB_PAL_REG      ((volatile uint32_t *)0xF00100)
#define SMB_SCROLL_X     (*(volatile uint16_t *)0xF00008)
#define SMB_TEXT_MODE    (*(volatile uint16_t *)0xF00006)
#define SMB_TEXT_RAM     ((volatile uint16_t *)0xF10000)
#define SMB_FRAME_CNT    (*(volatile uint32_t *)0xF0000C)
#define SMB_JOY1         (*(volatile uint16_t *)0xF00930)
#define SMB_PAD_HOLD     (*(volatile uint8_t *)0xF00902)
#define SMB_KBD_LAST     (*(volatile uint8_t *)0xF00900)

#define SMB_MAX_ENT      28
#define SMB_ENT_FIREBALL 20
#define SMB_ENT_POPCOIN  21

typedef struct {
    uint8_t active;
    uint8_t type;
    uint8_t state;
    uint8_t dir;
    int32_t x;
    int32_t y;
    int32_t vx;
    int32_t vy;
    uint16_t timer;
} SMBEntity;

static SMBEntity smb_ents[SMB_MAX_ENT];
static uint32_t smb_score = 0;
static uint32_t smb_top_score = 0;
static uint8_t smb_coins = 0;
static uint8_t smb_lives = 3;
static uint8_t smb_stage = 0;
static uint16_t smb_time_left = 400;

static void smb_wait_vblank(void) {
    uint32_t t = SMB_FRAME_CNT;
    volatile uint32_t guard = 0;
    while (SMB_FRAME_CNT == t && guard < 150000UL) guard++;
}

static void smb_sfx(uint16_t div, uint16_t ms) {
    if (!smb_sound_on) return;
    SMB_SND_FREQ = div;
    SMB_SND_CTRL = 1;
    for (volatile uint32_t i = 0; i < (uint32_t)ms * 800UL; i++) {}
    SMB_SND_CTRL = 0;
}

static void smb_load_palette(uint8_t theme, uint8_t fire_power) {
    if (theme > 3) theme = 1;
    for (uint8_t i = 0; i < 16; i++) SMB_PAL_REG[i] = smb_world_palettes[theme][i];
    if (fire_power) {
        SMB_PAL_REG[3] = smb_fire_mario_colors[0];
        SMB_PAL_REG[5] = smb_fire_mario_colors[1];
    }
}

static void smb_upload_patterns(void) {
    volatile uint16_t *dst16 = (volatile uint16_t *)0x1E0000;
    for (uint16_t p = 0; p < SMB_OAM_PAT_COUNT; p++) {
        uint32_t base = (uint32_t)p * 128U;
        for (uint16_t w = 0; w < 128; w++) {
            uint8_t hi = smb_oam_patterns[p][w * 2];
            uint8_t lo = smb_oam_patterns[p][w * 2 + 1];
            if (p == SMB_SPR_GOOMBA_1 || p == SMB_SPR_GOOMBA_FLAT) {
                hi = (hi == 1) ? 5 : ((hi == 5) ? 1 : hi);
                lo = (lo == 1) ? 5 : ((lo == 5) ? 1 : lo);
            }
            dst16[base + w] = ((uint16_t)hi << 8) | lo;
        }
    }
}

static void smb_clear_oam(void) {
    for (uint16_t i = 0; i < 63; i++) {
        SMB_OAM_REG[i * 4 + 0] = 0;
        SMB_OAM_REG[i * 4 + 1] = 0;
        SMB_OAM_REG[i * 4 + 2] = 0;
        SMB_OAM_REG[i * 4 + 3] = 0;
    }
}

static void smb_set_oam(uint8_t slot, int16_t x, int16_t y, uint8_t pat, uint8_t flip_x, uint8_t scale2x) {
    if (slot >= 63) return;
    if (x < -32 || x > 640 || y < -32 || y > 480) {
        SMB_OAM_REG[slot * 4 + 2] = 0;
        return;
    }
    uint8_t attr = 1 | (scale2x ? 2 : 0) | (flip_x ? 4 : 0);
    SMB_OAM_REG[slot * 4 + 0] = (uint16_t)x;
    SMB_OAM_REG[slot * 4 + 1] = (uint16_t)y;
    SMB_OAM_REG[slot * 4 + 2] = ((uint16_t)pat << 8) | attr;
    SMB_OAM_REG[slot * 4 + 3] = 0;
}

static void smb_clear_text(void) {
    for (uint16_t i = 0; i < 40 * 30; i++) SMB_TEXT_RAM[i] = (0x02 << 8) | ' ';
}

static void smb_print_text(uint8_t col, uint8_t row, uint8_t fg, const char *s) {
    if (row >= 30) return;
    uint16_t idx = (uint16_t)row * 40 + col;
    while (*s && col < 40) {
        SMB_TEXT_RAM[idx++] = ((uint16_t)(fg & 0x0F) << 8) | (uint8_t)(*s++);
        col++;
    }
}

static void smb_print_num(uint8_t col, uint8_t row, uint8_t fg, uint32_t val, uint8_t digits) {
    char buf[12];
    buf[digits] = 0;
    for (int i = digits - 1; i >= 0; i--) {
        buf[i] = '0' + (val % 10U);
        val /= 10U;
    }
    smb_print_text(col, row, fg, buf);
}

static uint8_t smb_tile_to_pat(uint8_t t, uint8_t anim_phase) {
    switch (t) {
        case SMB_T_GROUND:    return SMB_BG_GROUND;
        case SMB_T_BRICK:     return SMB_BG_BRICK;
        case SMB_T_QBLOCK:
        case SMB_T_QBLOCK_PU: return smb_anim_qblock_pulse[anim_phase & 3];
        case SMB_T_USED:      return SMB_BG_USED;
        case SMB_T_HARD:      return SMB_BG_HARD;
        case SMB_T_PIPE_TL:   return SMB_BG_PIPE_TL;
        case SMB_T_PIPE_TR:   return SMB_BG_PIPE_TR;
        case SMB_T_PIPE_BL:   return SMB_BG_PIPE_BL;
        case SMB_T_PIPE_BR:   return SMB_BG_PIPE_BR;
        case SMB_T_FLAG_POLE: return SMB_BG_FLAG_POLE;
        case SMB_T_FLAG_TOP:  return SMB_BG_FLAG_TOP;
        case SMB_T_COIN:      return SMB_BG_COIN;
        case SMB_T_CASTLE:    return SMB_BG_CASTLE;
        case SMB_T_CLOUD_L:   return SMB_BG_CLOUD_L;
        case SMB_T_CLOUD_M:   return SMB_BG_CLOUD_M;
        case SMB_T_CLOUD_R:   return SMB_BG_CLOUD_R;
        case SMB_T_BUSH_L:    return SMB_BG_BUSH_L;
        case SMB_T_BUSH_M:    return SMB_BG_BUSH_M;
        case SMB_T_BUSH_R:    return SMB_BG_BUSH_R;
        case SMB_T_HILL:      return SMB_BG_HILL;
        default:              return SMB_BG_EMPTY;
    }
}

static void smb_draw_scenery32(uint16_t vram_x, uint16_t base_y, uint8_t t) {
    uint8_t c_main = (t >= SMB_T_BUSH_L && t <= SMB_T_BUSH_R) ? 9 : 2;
    uint8_t c_shad = (t >= SMB_T_BUSH_L && t <= SMB_T_BUSH_R) ? 8 : 12;
    uint8_t part   = (t == SMB_T_CLOUD_L || t == SMB_T_BUSH_L) ? 0 :
                     ((t == SMB_T_CLOUD_R || t == SMB_T_BUSH_R) ? 2 : 1);

    for (uint8_t py = 0; py < 32; py++) {
        volatile uint8_t *dst = SMB_VRAM + (uint32_t)(base_y + py) * 640U + vram_x;
        for (uint8_t px = 0; px < 32; px++) {
            uint8_t col = 0;
            if (t == SMB_T_HILL) {
                int16_t dx = (px < 16) ? (15 - px) : (px - 16);
                if (py >= dx * 2) {
                    col = (py <= dx * 2 + 2) ? 1 : 8;
                    if (py > dx * 2 + 5 && ((px + py) & 7) == 0) col = 9;
                }
            } else if (py >= 8 && py < 30) {
                int16_t lx = 0, rx = 31;
                int16_t dy = (py < 18) ? (18 - py) : (py - 22);
                if (dy < 0) dy = 0;
                if (part == 0) lx = 6 + dy;
                if (part == 2) rx = 25 - dy;
                if (px >= lx && px <= rx) {
                    if (py <= 9 || py >= 28 || (part == 0 && px <= lx + 1) || (part == 2 && px >= rx - 1)) col = 1;
                    else if (py >= 24) col = c_shad;
                    else col = c_main;
                }
            }
            dst[px] = col;
        }
    }
}

static void smb_draw_col32(uint16_t world_col, uint8_t anim_phase) {
    if (world_col >= smb_level_cols) return;
    uint16_t vram_x = (uint16_t)((world_col * 32U) % 640U);
    for (uint8_t row = 0; row < SMB_ROWS; row++) {
        uint8_t t = smb_grid[world_col][row];
        uint16_t base_y = (uint16_t)row * 32U;
        if (t >= SMB_T_CLOUD_L && t <= SMB_T_HILL) {
            smb_draw_scenery32(vram_x, base_y, t);
            continue;
        }
        uint8_t pat = smb_tile_to_pat(t, anim_phase);
        const uint8_t *src = smb_bg_tiles32[pat];
        for (uint8_t py = 0; py < 32; py++) {
            volatile uint8_t *dst = SMB_VRAM + (uint32_t)(base_y + py) * 640U + vram_x;
            const uint8_t *srow = src + (uint16_t)py * 32U;
            for (uint8_t px = 0; px < 32; px++) dst[px] = srow[px];
        }
    }
}

static void smb_draw_hud(void) {
    smb_print_text(3,  1, 2, "MARIO");
    smb_print_num (3,  2, 2, smb_score, 6);
    smb_print_text(13, 2, 10, "o");
    smb_print_text(14, 2, 2, "x");
    smb_print_num (15, 2, 2, smb_coins, 2);
    smb_print_text(22, 1, 2, "WORLD");
    char wbuf[4] = { (char)('1' + (smb_stage >> 2)), '-', (char)('1' + (smb_stage & 3)), 0 };
    smb_print_text(23, 2, 2, wbuf);
    smb_print_text(32, 1, 2, "TIME");
    smb_print_num (33, 2, 2, smb_time_left, 3);
}

static uint8_t smb_is_solid(int32_t wx, int32_t wy) {
    if (wy < 0 || wy >= 480) return 0;
    if (wx < 0) return 1;
    uint16_t col = (uint16_t)(wx >> 5);
    uint8_t row = (uint8_t)(wy >> 5);
    if (col >= smb_level_cols || row >= SMB_ROWS) return 0;
    uint8_t t = smb_grid[col][row];
    return (t != SMB_T_EMPTY && t < SMB_T_CASTLE && t != SMB_T_FLAG_POLE && t != SMB_T_FLAG_TOP);
}

static void smb_spawn_bonus(uint8_t type, int32_t wx, int32_t wy, int32_t vx, int32_t vy, uint8_t state) {
    for (uint8_t i = 0; i < SMB_MAX_ENT; i++) {
        if (!smb_ents[i].active) {
            smb_ents[i].active = 1;
            smb_ents[i].type = type;
            smb_ents[i].state = state;
            smb_ents[i].dir = (vx < 0) ? 1 : 0;
            smb_ents[i].x = wx;
            smb_ents[i].y = wy;
            smb_ents[i].vx = vx;
            smb_ents[i].vy = vy;
            smb_ents[i].timer = 0;
            return;
        }
    }
}

static uint8_t smb_title_menu(void) {
    uint8_t sel = 0;
    smb_parse_level(0);
    smb_load_palette(SMB_THEME_OVERWORLD, 0);
    SMB_SCROLL_X = 0;
    for (uint16_t c = 0; c < 20; c++) smb_draw_col32(c, 0);

    /* Рисуем оригинальную кирпичную вывеску SUPER MARIO BROS. в VRAM (X=112..527, Y=64..175) */
    for (uint16_t y = 64; y < 176; y++) {
        for (uint16_t x = 112; x < 528; x++) {
            uint8_t col = 6; /* Терракотово-коричневый фон вывески */
            if (y < 68 || x < 116) col = 7; /* Светлая верхняя/левая фаска */
            else if (y >= 170 || x >= 522) col = 1; /* Чёрная тень */
            SMB_VRAM[(uint32_t)y * 640U + x] = col;
        }
    }
    /* Угловые заклёпки рамки вывески */
    for (uint8_t dy = 0; dy < 6; dy++) {
        for (uint8_t dx = 0; dx < 6; dx++) {
            SMB_VRAM[(uint32_t)(72 + dy) * 640U + 120 + dx] = 1;
            SMB_VRAM[(uint32_t)(72 + dy) * 640U + 512 + dx] = 1;
            SMB_VRAM[(uint32_t)(160 + dy) * 640U + 120 + dx] = 1;
            SMB_VRAM[(uint32_t)(160 + dy) * 640U + 512 + dx] = 1;
        }
    }

    smb_clear_oam();
    smb_set_oam(0, 96, 384, SMB_SPR_MARIO_STAND, 0, 1);

    SMB_TEXT_MODE = 7;
    while (1) {
        smb_clear_text();
        smb_draw_hud();

        /* Текст внутри вывески и ©1985 NINTENDO */
        smb_print_text(13, 5, 7, "SUPER");
        smb_print_text(13, 7, 7, "MARIO BROS.");
        smb_print_text(17, 11, 7, "(C)1985 NINTENDO");

        /* Классические пункты выбора с иконкой гриба OAM вместо '>' */
        smb_print_text(13, 14, 2, "1 PLAYER GAME");
        char st_line[24] = "WORLD SELECT <1-1>";
        st_line[14] = '1' + (smb_stage >> 2);
        st_line[16] = '1' + (smb_stage & 3);
        smb_print_text(13, 16, 2, st_line);

        smb_print_text(13, 19, 2, "TOP- ");
        smb_print_num (18, 19, 2, smb_top_score, 6);

        /* Позиция гриба-курсора напротив выбранной строки (row 14 -> Y=216, row 16 -> Y=248) */
        smb_set_oam(1, 128, (sel == 0) ? 216 : 248, SMB_SPR_MUSHROOM, 0, 1);

        /* Компактная строка статуса звука внизу */
        smb_print_text(7, 22, 2, smb_sound_on ? "[M] SOUND:ON  [ESC] EXIT" : "[M] SOUND:OFF [ESC] EXIT");

        uint8_t k = SMB_KBD_LAST;
        if (k) SMB_KBD_LAST = 0;
        uint16_t joy = SMB_JOY1;

        if (k == 17 || k == 18 || (joy & 0x0C)) { sel ^= 1; smb_sfx(1800, 12); }
        else if (sel == 1 && (k == 19 || (joy & 0x02))) { smb_stage = (smb_stage == 0) ? 31 : (smb_stage - 1); smb_sfx(2200, 10); }
        else if (sel == 1 && (k == 20 || (joy & 0x01))) { smb_stage = (smb_stage + 1) & 31; smb_sfx(2200, 10); }
        else if (k == 'm' || k == 'M') {
            smb_sound_on = !smb_sound_on;
            if (!smb_sound_on) SMB_SND_CTRL = 0;
            else smb_sfx(1200, 15);
        }
        else if (k == 27) return 0;
        else if (k == 13 || k == ' ' || (joy & 0x30)) {
            if (sel == 0) smb_stage = 0;
            smb_sfx(1100, 30);
            return 1;
        }
        smb_wait_vblank();
    }
}

static void smb_stage_intro(void) {
    smb_clear_oam();
    for (uint32_t i = 0; i < 640UL * 480UL; i++) SMB_VRAM[i] = 1;
    SMB_SCROLL_X = 0;
    SMB_TEXT_MODE = 7;
    smb_clear_text();
    smb_draw_hud();
    char wbuf[12] = "WORLD 1-1";
    wbuf[6] = '1' + (smb_stage >> 2);
    wbuf[8] = '1' + (smb_stage & 3);
    smb_print_text(15, 11, 2, wbuf);
    smb_set_oam(0, 272, 224, SMB_SPR_MARIO_STAND, 0, 1);
    smb_print_text(19, 15, 2, "x");
    smb_print_num (21, 15, 2, smb_lives, 2);
    for (uint8_t f = 0; f < 80; f++) smb_wait_vblank();
    smb_clear_text();
}

static void smb_spawn_stage_entities(void) {
    for (uint8_t i = 0; i < SMB_MAX_ENT; i++) smb_ents[i].active = 0;
    for (uint16_t i = 0; i < smb_spawn_count; i++) smb_spawns[i].active = 0;
}

static void smb_check_camera_spawns(int32_t cam_x) {
    for (uint16_t i = 0; i < smb_spawn_count; i++) {
        if (smb_spawns[i].active) continue;
        int32_t sx = (int32_t)smb_spawns[i].x;
        if (sx >= cam_x + 560 && sx <= cam_x + 672) {
            smb_spawns[i].active = 1;
            uint16_t col = (uint16_t)(sx >> 5);
            uint8_t row = (uint8_t)(smb_spawns[i].y >> 5);
            if (row < 4) row = 12;
            while (row < 12 && col < smb_level_cols && smb_grid[col][row + 1] == SMB_T_EMPTY) row++;
            smb_spawn_bonus(smb_spawns[i].type, sx << 16, (int32_t)(row * 32U) << 16, -SMB_GOOMBA_VX, 0, 0);
        }
    }
}

static void run_smb(void) {
    uint16_t saved_tmode = SMB_TEXT_MODE;
    uint32_t saved_vbase = *(volatile uint32_t *)0xF00000;
    *(volatile uint32_t *)0xF00000 = 0x120000UL;
    *(volatile uint8_t *)0xF00004 = 0;
    smb_upload_patterns();
    smb_score = 0;
    smb_coins = 0;
    smb_lives = 3;
    smb_stage = 0;

    while (1) {
        if (!smb_title_menu()) break;

        uint8_t game_over = 0;
        uint8_t power_state = 0;
        while (!game_over) {
            smb_parse_level(smb_stage);
            smb_load_palette(smb_area_theme, power_state == 2);
            smb_music_select(0);
            smb_stage_intro();

            int32_t mx = 96L << 16, my = 384L << 16;
            int32_t mvx = 0, mvy = 0;
            uint8_t on_ground = 1, facing_left = 0;
            uint8_t jump_idx = 0, run_timer = 0, prev_jump = 0, prev_fire = 0, invuln = 0;
            int32_t cam_x = 0;
            uint16_t drawn_col = 20, frame = 0;
            smb_time_left = 400;

            SMB_SCROLL_X = 0;
            for (uint16_t c = 0; c < 20; c++) smb_draw_col32(c, 0);
            smb_spawn_stage_entities();
            smb_check_camera_spawns(0);

            uint8_t stage_done = 0, died = 0;
            while (!stage_done && !died) {
                frame++;
                smb_music_tick();
                if ((frame & 31) == 0 && smb_time_left > 0) smb_time_left--;
                if (invuln > 0) invuln--;

                uint8_t k = SMB_KBD_LAST;
                if (k) SMB_KBD_LAST = 0;
                if (k == 27) { game_over = 1; break; }

                uint16_t joy = SMB_JOY1;
                uint8_t pad = SMB_PAD_HOLD;
                uint8_t btn_left  = (pad & 1) || (joy & 0x02) || (k == 19);
                uint8_t btn_right = (pad & 2) || (joy & 0x01) || (k == 20);
                uint8_t btn_jump  = (pad & 16) || (joy & 0x10) || (k == 'z') || (k == 'Z') || (k == ' ');
                uint8_t btn_run   = (pad & 4) || (joy & 0x20) || (k == 'x') || (k == 'X');

                if (btn_run && !prev_fire && power_state == 2) {
                    int32_t fvx = facing_left ? -SMB_FIREBALL_VX : SMB_FIREBALL_VX;
                    int32_t fx = mx + (facing_left ? -(8L << 16) : (24L << 16));
                    smb_spawn_bonus(SMB_ENT_FIREBALL, fx, my, fvx, NES_Y_TO_16_16(0x0180), 0);
                    smb_sfx(500, 8);
                }
                prev_fire = btn_run;

                if (btn_run) run_timer = SMB_RUN_TIMER_FRAMES;
                else if (run_timer > 0) run_timer--;

                int32_t max_vx = (run_timer > 0) ? SMB_RUN_MAX_VX : SMB_WALK_MAX_VX;
                int32_t accel = ((mvx > SMB_WALK_MAX_VX || mvx < -SMB_WALK_MAX_VX) ? SMB_ACCEL_RUN : SMB_ACCEL_WALK) << 8;

                if (btn_right) {
                    if (mvx < 0 && on_ground) mvx += (SMB_SKID_DECEL << 8);
                    else mvx += accel;
                    if (mvx > max_vx) mvx = max_vx;
                    if (on_ground) facing_left = 0;
                } else if (btn_left) {
                    if (mvx > 0 && on_ground) mvx -= (SMB_SKID_DECEL << 8);
                    else mvx -= accel;
                    if (mvx < -max_vx) mvx = -max_vx;
                    if (on_ground) facing_left = 1;
                } else if (on_ground) {
                    if (mvx > accel) mvx -= accel;
                    else if (mvx < -accel) mvx += accel;
                    else mvx = 0;
                }

                if (btn_jump && !prev_jump && on_ground) {
                    int32_t avx = (mvx < 0) ? -mvx : mvx;
                    if (avx < NES_X_TO_16_16(0x09)) jump_idx = 0;
                    else if (avx < NES_X_TO_16_16(0x10)) jump_idx = 1;
                    else if (avx < NES_X_TO_16_16(0x19)) jump_idx = 2;
                    else if (avx < NES_X_TO_16_16(0x1C)) jump_idx = 3;
                    else jump_idx = 4;
                    mvy = smb_jump_vy[jump_idx];
                    on_ground = 0;
                    smb_sfx(900, 10);
                }
                prev_jump = btn_jump;

                if (!on_ground) {
                    if (mvy < 0 && btn_jump) mvy += smb_grav_hold_a[jump_idx];
                    else mvy += smb_grav_fall[jump_idx];
                    if (mvy > SMB_MAX_FALL_VY) mvy = SMB_MAX_FALL_VY;
                }

                uint8_t is_big = (power_state > 0);
                int32_t next_x = mx + mvx;
                int32_t px = next_x >> 16, py = my >> 16;
                if (px < cam_x) { px = cam_x; next_x = px << 16; mvx = 0; }
                int32_t h_top = is_big ? (py - 28) : (py + 4);
                if (mvx > 0 && (smb_is_solid(px + 28, h_top) || smb_is_solid(px + 28, py + 28))) {
                    px = ((px + 28) & ~31) - 29; next_x = px << 16; mvx = 0;
                } else if (mvx < 0 && (smb_is_solid(px + 3, h_top) || smb_is_solid(px + 3, py + 28))) {
                    px = ((px + 3) & ~31) + 29; next_x = px << 16; mvx = 0;
                }
                mx = next_x;

                int32_t next_y = my + mvy;
                py = next_y >> 16; px = mx >> 16;
                if (mvy >= 0) {
                    if (smb_is_solid(px + 6, py + 32) || smb_is_solid(px + 25, py + 32)) {
                        py = ((py + 32) & ~31) - 32; next_y = py << 16; mvy = 0; on_ground = 1;
                    } else on_ground = 0;
                } else {
                    int32_t head_y = is_big ? (py - 32) : py;
                    if (smb_is_solid(px + 8, head_y) || smb_is_solid(px + 23, head_y)) {
                        uint16_t bcol = (uint16_t)((px + 16) >> 5);
                        uint8_t brow = (uint8_t)(head_y >> 5);
                        if (bcol < smb_level_cols && brow < SMB_ROWS) {
                            uint8_t bt = smb_grid[bcol][brow];
                            if (bt == SMB_T_QBLOCK_PU) {
                                smb_grid[bcol][brow] = SMB_T_USED;
                                if (bcol >= (uint16_t)(cam_x >> 5) && bcol < drawn_col) smb_draw_col32(bcol, frame >> 3);
                                uint8_t btype = is_big ? SMB_E_FLOWER : SMB_E_MUSHROOM;
                                smb_spawn_bonus(btype, (int32_t)(bcol * 32U) << 16, (int32_t)(brow * 32U) << 16, SMB_MUSHROOM_VX, 0, 3);
                                smb_sfx(750, 15);
                            } else if (bt == SMB_T_QBLOCK) {
                                smb_grid[bcol][brow] = SMB_T_USED;
                                if (bcol >= (uint16_t)(cam_x >> 5) && bcol < drawn_col) smb_draw_col32(bcol, frame >> 3);
                                smb_spawn_bonus(SMB_ENT_POPCOIN, (int32_t)(bcol * 32U) << 16, (int32_t)((brow - 1) * 32U) << 16, 0, -NES_Y_TO_16_16(0x0400), 0);
                                smb_coins++; smb_score += 200; smb_sfx(600, 12);
                            } else if (bt == SMB_T_BRICK && is_big) {
                                smb_grid[bcol][brow] = SMB_T_EMPTY;
                                if (bcol >= (uint16_t)(cam_x >> 5) && bcol < drawn_col) smb_draw_col32(bcol, frame >> 3);
                                smb_score += 50; smb_sfx(1400, 12);
                            }
                        }
                        py = ((head_y & ~31) + 32) + (is_big ? 32 : 0);
                        next_y = py << 16; mvy = 0;
                    }
                }
                my = next_y;

                if ((my >> 16) > 480) died = 1;
                uint16_t mcol = (uint16_t)(((mx >> 16) + 16) >> 5);
                uint8_t mrow = (uint8_t)(((my >> 16) + 16) >> 5);
                if (mcol < smb_level_cols && mrow < SMB_ROWS) {
                    uint8_t ct = smb_grid[mcol][mrow];
                    if (ct == SMB_T_COIN) {
                        smb_grid[mcol][mrow] = SMB_T_EMPTY;
                        if (mcol >= (uint16_t)(cam_x >> 5) && mcol < drawn_col) smb_draw_col32(mcol, frame >> 3);
                        smb_coins++; smb_score += 200; smb_sfx(550, 10);
                    } else if (ct == SMB_T_FLAG_POLE || ct == SMB_T_FLAG_TOP) {
                        smb_score += 1000;
                        smb_stage = (smb_stage + 1) & 31;
                        stage_done = 1; smb_sfx(450, 60);
                    }
                }

                int32_t target_cam = (mx >> 16) - 240;
                int32_t max_cam = ((int32_t)smb_level_cols * 32) - 640;
                if (max_cam < 0) max_cam = 0;
                if (target_cam > cam_x) {
                    cam_x = (target_cam > max_cam) ? max_cam : target_cam;
                    SMB_SCROLL_X = (uint16_t)((uint32_t)cam_x % 640U);
                    uint16_t first_vis = (uint16_t)(cam_x >> 5);
                    uint16_t need_col = first_vis + 19U;
                    while (drawn_col <= need_col && drawn_col < smb_level_cols) {
                        smb_draw_col32(drawn_col, frame >> 3);
                        drawn_col++;
                    }
                }

                smb_check_camera_spawns(cam_x);
                uint8_t oam_slot = 2;
                for (uint8_t i = 0; i < SMB_MAX_ENT; i++) {
                    SMBEntity *e = &smb_ents[i];
                    if (!e->active) continue;
                    int32_t ex = e->x >> 16;
                    if (ex > cam_x + 672) continue;
                    if (ex < cam_x - 64 || (e->y >> 16) > 480) { e->active = 0; continue; }

                    if (e->type == SMB_ENT_POPCOIN) {
                        e->y += e->vy;
                        e->vy += SMB_ENTITY_GRAVITY;
                        if (++e->timer > 18) { e->active = 0; continue; }
                        smb_set_oam(oam_slot++, (int16_t)(ex - cam_x), (int16_t)(e->y >> 16), SMB_SPR_COIN_SPIN1, 0, 1);
                        continue;
                    }

                    if (e->state == 3) {
                        e->y -= (1L << 16);
                        if (++e->timer >= 32) {
                            e->state = 0;
                            if (e->type == SMB_E_FLOWER) e->vx = 0;
                        }
                        uint8_t bpat = (e->type == SMB_E_FLOWER) ? SMB_SPR_FLOWER : SMB_SPR_MUSHROOM;
                        smb_set_oam(oam_slot++, (int16_t)(ex - cam_x), (int16_t)(e->y >> 16), bpat, 0, 1);
                        continue;
                    }

                    if (e->type == SMB_E_GOOMBA && e->state == 1) {
                        if (++e->timer > 25) { e->active = 0; continue; }
                        smb_set_oam(oam_slot++, (int16_t)(ex - cam_x), (int16_t)(e->y >> 16), SMB_SPR_GOOMBA_FLAT, 0, 1);
                        continue;
                    }

                    if (e->type != SMB_E_FLOWER) {
                        e->vy += SMB_ENTITY_GRAVITY;
                        if (e->vy > SMB_MAX_FALL_VY) e->vy = SMB_MAX_FALL_VY;
                        int32_t nex = e->x + e->vx, ney = e->y + e->vy;
                        int32_t epx = nex >> 16, epy = ney >> 16;

                        if (smb_is_solid(epx + 4, epy + 32) || smb_is_solid(epx + 27, epy + 32)) {
                            epy = ((epy + 32) & ~31) - 32;
                            ney = epy << 16;
                            e->vy = (e->type == SMB_ENT_FIREBALL) ? SMB_FIREBALL_BOUNCE_VY : 0;
                        }
                        if ((e->vx < 0 && smb_is_solid(epx, epy + 16)) || (e->vx > 0 && smb_is_solid(epx + 31, epy + 16))) {
                            if (e->type == SMB_ENT_FIREBALL) { e->active = 0; continue; }
                            e->vx = -e->vx;
                            e->dir = (e->vx < 0) ? 1 : 0;
                        } else {
                            e->x = nex;
                        }
                        e->y = ney;
                    }

                    if (e->type == SMB_ENT_FIREBALL || ((e->type == SMB_E_KOOPA_GREEN || e->type == SMB_E_KOOPA_RED) && e->state == 2)) {
                        for (uint8_t j = 0; j < SMB_MAX_ENT; j++) {
                            if (i == j || !smb_ents[j].active) continue;
                            uint8_t jt = smb_ents[j].type;
                            if (jt == SMB_E_GOOMBA || jt == SMB_E_KOOPA_GREEN || jt == SMB_E_KOOPA_RED) {
                                int32_t hdx = (e->x >> 16) - (smb_ents[j].x >> 16);
                                int32_t hdy = (e->y >> 16) - (smb_ents[j].y >> 16);
                                if (hdx > -24 && hdx < 24 && hdy > -24 && hdy < 24) {
                                    smb_ents[j].active = 0;
                                    smb_score += 200;
                                    if (e->type == SMB_ENT_FIREBALL) { e->active = 0; break; }
                                }
                            }
                        }
                        if (!e->active) continue;
                    }

                    if (e->type != SMB_ENT_FIREBALL) {
                        int32_t dx = (mx >> 16) - (e->x >> 16);
                        int32_t dy = (my >> 16) - (e->y >> 16);
                        if (dx > -26 && dx < 26 && dy > -28 && dy < 28) {
                            if (e->type == SMB_E_MUSHROOM || e->type == SMB_E_FLOWER) {
                                e->active = 0;
                                if (e->type == SMB_E_MUSHROOM && power_state == 0) power_state = 1;
                                else if (e->type == SMB_E_FLOWER) { power_state = 2; smb_load_palette(smb_area_theme, 1); }
                                smb_score += 1000;
                                smb_sfx(650, 20);
                                continue;
                            }
                            uint8_t is_koopa = (e->type == SMB_E_KOOPA_GREEN || e->type == SMB_E_KOOPA_RED);
                            if (is_koopa && e->state == 1) {
                                e->state = 2;
                                e->vx = (dx <= 0) ? SMB_SHELL_VX : -SMB_SHELL_VX;
                                smb_score += 400;
                                smb_sfx(700, 12);
                            } else if (mvy > 0 && dy < -8) {
                                mvy = SMB_STOMP_BOUNCE_VY;
                                smb_score += 100;
                                smb_sfx(700, 12);
                                if (is_koopa) { e->state = 1; e->vx = 0; }
                                else { e->state = 1; e->timer = 0; }
                            } else if (invuln == 0) {
                                if (power_state > 0) {
                                    power_state = 0;
                                    smb_load_palette(smb_area_theme, 0);
                                    invuln = 90;
                                    smb_sfx(1500, 25);
                                } else died = 1;
                            }
                        }
                    }

                    uint8_t epat = SMB_SPR_GOOMBA_1;
                    if (e->type == SMB_E_MUSHROOM) epat = SMB_SPR_MUSHROOM;
                    else if (e->type == SMB_E_FLOWER) epat = SMB_SPR_FLOWER;
                    else if (e->type == SMB_ENT_FIREBALL) epat = SMB_SPR_FIREBALL;
                    else if (e->type == SMB_E_KOOPA_GREEN || e->type == SMB_E_KOOPA_RED) {
                        epat = (e->state >= 1) ? SMB_SPR_SHELL : smb_anim_koopa_walk[(frame >> 3) & 1];
                    }
                    smb_set_oam(oam_slot++, (int16_t)((e->x >> 16) - cam_x), (int16_t)(e->y >> 16), epat, !e->dir, 1);
                }
                while (oam_slot < 63) smb_set_oam(oam_slot++, 700, 520, 0, 0, 0);

                if ((invuln & 2) == 0) {
                    int16_t sx = (int16_t)((mx >> 16) - cam_x);
                    int16_t sy = (int16_t)(my >> 16);
                    if (power_state == 0) {
                        uint8_t mpat = !on_ground ? SMB_SPR_MARIO_JUMP : (mvx != 0 ? smb_anim_mario_walk[(frame >> 2) & 3] : SMB_SPR_MARIO_STAND);
                        smb_set_oam(0, sx, sy, mpat, facing_left, 1);
                        smb_set_oam(1, 700, 520, 0, 0, 0);
                    } else {
                        uint8_t bpat = !on_ground ? SMB_SPR_BIG_BODY_JMP : (mvx != 0 ? smb_anim_big_mario_walk[(frame >> 2) & 3] : SMB_SPR_BIG_BODY_STD);
                        smb_set_oam(0, sx, sy - 32, SMB_SPR_BIG_HEAD_STD, facing_left, 1);
                        smb_set_oam(1, sx, sy, bpat, facing_left, 1);
                    }
                } else {
                    smb_set_oam(0, 700, 520, 0, 0, 0);
                    smb_set_oam(1, 700, 520, 0, 0, 0);
                }

                if (smb_score > smb_top_score) smb_top_score = smb_score;
                smb_draw_hud();
                smb_wait_vblank();
            }

            if (died) {
                power_state = 0;
                smb_sfx(2000, 50);
                if (smb_lives > 1) smb_lives--;
                else game_over = 1;
            }
        }
    }

    SMB_SND_CTRL = 0;
    smb_clear_oam();
    SMB_SCROLL_X = 0;
    *(volatile uint32_t *)0xF00000 = saved_vbase;
    *(volatile uint32_t *)0xF00000 = saved_vbase;
    SMB_TEXT_MODE = saved_tmode;
}

#endif
