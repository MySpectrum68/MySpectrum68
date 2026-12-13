#ifndef KOLOBOK_H
#define KOLOBOK_H
#include <stdint.h>
#include "video.h"
#include "data.h"
#include "mouse.h"
#define SND_TONE_A (*(volatile uint16_t *)0xF00700)
#define SND_VOL_A  (*(volatile uint8_t  *)0xF00708)
static void kb_beep(uint16_t per, uint8_t vol, int dur) {
    SND_TONE_A = per; SND_VOL_A = vol;
    for (volatile int d = 0; d < dur * 1200; d++) {}
    SND_VOL_A = 0;
}
static void kb_puts(int x, int y, const char *s, uint8_t fg, uint8_t bg) {
    for (int i = 0; s[i] && x + i * 8 < 640; i++) putc_xy(x + i * 8, y, s[i], fg, bg);
}
static void kb_draw_hero(int x, int y, int dir, int frame, int blink) {
    for (int dy = -10; dy <= 10; dy++) {
        for (int dx = -10; dx <= 10; dx++) {
            int r2 = dx * dx + dy * dy;
            if (r2 <= 100) {
                uint8_t col = (r2 > 72) ? 6 : ((dx < -2 && dy < -2) ? 15 : 14);
                int px = x + 12 + dx, py = y + 11 + dy;
                if (px >= 0 && px < 640 && py >= 0 && py < 480) vram[py * 640 + px] = col;
            }
        }
    }
    if (frame == 3) {
        draw_box(x + 8, y + 8, x + 10, y + 10, 0);
        draw_box(x + 14, y + 12, x + 16, y + 14, 0);
    } else {
        int ex = (dir >= 0) ? (x + 12) : (x + 5);
        if (!blink) {
            draw_box(ex, y + 6, ex + 2, y + 9, 15);
            draw_box(ex + 5, y + 6, ex + 7, y + 9, 15);
            vram[(y + 8) * 640 + ex + (dir >= 0 ? 2 : 0)] = 0;
            vram[(y + 8) * 640 + ex + 5 + (dir >= 0 ? 2 : 0)] = 0;
        } else {
            draw_line(ex, y + 8, ex + 2, y + 8, 0);
            draw_line(ex + 5, y + 8, ex + 7, y + 8, 0);
        }
        draw_line(ex + 1, y + 14, ex + 6, y + 14, 2);
        vram[(y + 13) * 640 + ex] = 2; vram[(y + 13) * 640 + ex + 7] = 2;
    }
    int l_off = (frame == 1) ? -3 : ((frame == 2) ? 3 : 0);
    draw_box(x + 6 + l_off, y + 20, x + 10 + l_off, y + 23, 2);
    draw_box(x + 14 - l_off, y + 20, x + 18 - l_off, y + 23, 2);
}
static void kb_draw_item_sprite(int x, int y, int id, int anim) {
    if (id == 1) {
        draw_box(x + 6, y + 8, x + 17, y + 19, 10); draw_box(x + 8, y + 10, x + 11, y + 13, 14);
        draw_line(x + 12, y + 4, x + 12, y + 8, 6); draw_box(x + 13, y + 4, x + 17, y + 6, 12);
    } else if (id == 2) {
        draw_box(x + 6, y + 9, x + 17, y + 21, 7); draw_line(x + 6, y + 9, x + 17, y + 9, 15); draw_line(x + 7, y + 5, x + 16, y + 5, 8);
    } else if (id == 3) {
        draw_box(x + 6, y + 9, x + 17, y + 21, 7); draw_box(x + 7, y + 8, x + 16, y + 10, 13); draw_line(x + 7, y + 5, x + 16, y + 5, 8);
    } else if (id == 4) {
        draw_box(x + 5, y + 9, x + 18, y + 21, 6); draw_box(x + 7, y + 7, x + 16, y + 9, 14); draw_box(x + 9, y + 13, x + 14, y + 16, 15);
    } else if (id == 5) {
        draw_box(x + 4, y + 9, x + 9, y + 14, 14); draw_box(x + 6, y + 11, x + 7, y + 12, 0);
        draw_line(x + 10, y + 11, x + 20, y + 11, 14); draw_line(x + 17, y + 12, x + 17, y + 15, 14); draw_line(x + 20, y + 12, x + 20, y + 15, 14);
    } else if (id == 6) {
        draw_box(x + 6, y + 7, x + 17, y + 19, 14); draw_box(x + 9, y + 3, x + 14, y + 7, 14); draw_box(x + 8, y + 19, x + 15, y + 22, 6);
        if (anim & 1) draw_box(x + 10, y + 0, x + 13, y + 2, 15);
    } else if (id == 10) {
        uint8_t c = (anim & 1) ? 14 : 15;
        draw_line(x + 12, y + 6, x + 12, y + 18, c); draw_line(x + 6, y + 12, x + 18, y + 12, c);
        draw_line(x + 8, y + 8, x + 16, y + 16, 6); draw_line(x + 16, y + 8, x + 8, y + 16, 6);
    } else if (id == 20) {
        draw_box(x + 6, y + 10, x + 17, y + 23, 9); draw_box(x + 7, y + 2, x + 16, y + 10, 15); draw_box(x + 8, y + 4, x + 15, y + 7, 14);
    } else if (id == 21) {
        draw_box(x + 4, y + 6, x + 19, y + 23, 6); draw_box(x + 6, y + 1, x + 17, y + 8, 6); draw_box(x + 9, y + 4, x + 14, y + 7, 14);
    } else if (id == 22) {
        draw_box(x + 6, y + 9, x + 17, y + 23, 7); draw_box(x + 7, y + 2, x + 16, y + 9, 7);
        vram[(y + 1) * 640 + x + 7] = 7; vram[(y + 1) * 640 + x + 16] = 7;
        draw_box(x + 9, y + 4, x + 10, y + 5, 12); draw_box(x + 13, y + 4, x + 14, y + 5, 12);
    } else if (id == 23) {
        uint8_t c1 = (anim & 1) ? 10 : 14, c2 = (anim & 1) ? 14 : 10;
        draw_box(x + 2, y + 6, x + 21, y + 23, c1); draw_box(x + 6, y + 2, x + 17, y + 18, c2);
    } else if (id == 24) {
        draw_box(x + 4, y + 0, x + 20, y + 23, 8);
        for (int gx = x + 6; gx <= x + 18; gx += 4) draw_line(gx, y, gx, y + 23, 0);
        draw_box(x + 10, y + 10, x + 14, y + 14, 14);
    }
}
static void kb_dialog(const char *speaker, const char *l1, const char *l2) {
    draw_box(76, 130, 564, 250, 1);
    for (int x = 76; x <= 564; x++) { vram[130 * 640 + x] = 14; vram[250 * 640 + x] = 14; }
    for (int y = 130; y <= 250; y++) { vram[y * 640 + 76] = 14; vram[y * 640 + 564] = 14; }
    kb_puts(92, 142, speaker, 14, 1); kb_puts(92, 170, l1, 15, 1); kb_puts(92, 192, l2, 15, 1);
    kb_puts(92, 224, "[Пробел / Enter - продолжить]", 11, 1);
    kb_beep(900, 12, 25);
    while (KEY_IN) {}
    while (1) { uint8_t k = KEY_IN; if (k == 13 || k == 32 || k == 27) break; }
}
typedef struct { int x1, y1, x2, y2; uint8_t col; } KbPlat;
typedef struct { int room, x, y, id, active; } KbObj;
void run_kolobok(void) {
    int saved_fmode = fmode; fmode = 1; mouse_show(0);
    const char *room_names[6] = {
        "1. ОПУШКА У ИЗБУШКИ ДЕДА", "2. БЕРЁЗОВАЯ РОЩА ПАСЕЧНИКА", "3. ЛЕСНОЙ РУЧЕЙ И КОЛОДЕЦ",
        "4. СТАРАЯ ВОДЯНАЯ МЕЛЬНИЦА", "5. ЧЁРНЫЙ МОСТ ЧЕРЕЗ ПРОПАСТЬ", "6. ХРУСТАЛЬНАЯ БАШНЯ КАЩЕЯ"
    };
    KbPlat plats[6][6] = {
        { {0,416,639,447,4}, {40,330,180,346,6}, {240,260,380,276,6}, {440,320,580,336,6}, {0,0,0,0,0}, {0,0,0,0,0} },
        { {0,416,639,447,4}, {80,330,220,346,12}, {280,250,420,266,12}, {460,180,600,196,12}, {0,0,0,0,0}, {0,0,0,0,0} },
        { {0,416,250,447,4}, {360,416,639,447,4}, {220,330,390,346,13}, {100,240,230,256,6}, {430,250,570,266,6}, {0,0,0,0,0} },
        { {0,416,639,447,4}, {60,330,210,346,6}, {260,250,410,266,6}, {450,170,610,186,6}, {120,140,240,156,6}, {0,0,0,0,0} },
        { {0,416,180,447,8}, {460,416,639,447,8}, {180,416,460,432,6}, {140,310,270,326,8}, {360,240,490,256,8}, {0,0,0,0,0} },
        { {0,416,639,447,8}, {80,330,220,346,11}, {400,330,540,346,11}, {200,240,420,256,11}, {240,150,380,166,14}, {0,0,0,0,0} }
    };
    KbObj objs[20] = {
        {0,120,392,20,1}, {0,490,296,1,1}, {0,290,236,2,1}, {0,80,306,10,1}, {0,540,392,10,1},
        {1,330,392,21,1}, {1,510,156,10,1}, {1,130,306,10,1}, {2,150,216,10,1}, {2,490,226,10,1},
        {3,310,392,22,1}, {3,550,392,23,1}, {3,160,116,10,1}, {3,510,146,10,1},
        {4,520,392,24,1}, {4,190,286,10,1}, {4,410,216,10,1}, {5,298,126,6,1}, {5,130,306,10,1}, {5,460,306,10,1}
    };
    const char *item_names[7] = { "Пусто", "Золотое Яблоко", "Пустое Ведро", "Ведро с Водой", "Горшочек Мёда", "Ключ от Моста", "Солнечный Самовар" };
    int inv[3] = {0, 0, 0}, room = 0, px = 60, py = 392, vy = 0, on_ground = 1, dir = 1, stars = 0, energy = 100, anim_tick = 0, walk_frame = 0, bat_x = 300, bat_dir = 3;
    kb_dialog("КОЛОБОК 32: ТАЙНА КАМЕННОГО ПОЯСА", "Кащей похитил Солнечный Самовар и запер его в Башне!", "Управление: Стрелки - идти/прыжок, Пробел - действие, I - сброс");
    while (1) {
        anim_tick++; int blink = ((anim_tick % 90) > 84);
        uint8_t sky = (room < 4) ? 13 : 0;
        for (int i = 0; i < 640 * 448; i++) vram[i] = sky;
        for (int i = 640 * 448; i < 640 * 480; i++) vram[i] = 1;
        BORDER_COLOR = sky;
        for (int c = 0; c < 80; c++) putc_xy(c * 8, 0, ' ', 15, 1);
        kb_puts(8, 0, room_names[room], 14, 1);
        char sb[16]; int_to_buf(stars, sb); kb_puts(420, 0, "Зёрна:", 11, 1); kb_puts(476, 0, sb, 14, 1); kb_puts(496, 0, "/12", 14, 1);
        char eb[16]; int_to_buf(energy, eb); kb_puts(540, 0, "Сила:", 11, 1); kb_puts(588, 0, eb, (energy > 30) ? 12 : 10, 1);
        if (room < 4) { draw_box(550, 32, 582, 64, 14); if (room == 2) draw_box(251, 424, 359, 447, 9); }
        else draw_box(181, 433, 459, 447, 0);
        for (int i = 0; i < 6; i++) if (plats[room][i].x2 > 0) {
            draw_box(plats[room][i].x1, plats[room][i].y1, plats[room][i].x2, plats[room][i].y2, plats[room][i].col);
            draw_line(plats[room][i].x1, plats[room][i].y1, plats[room][i].x2, plats[room][i].y1, 15);
        }
        for (int i = 0; i < 20; i++) if (objs[i].active && objs[i].room == room) kb_draw_item_sprite(objs[i].x, objs[i].y, objs[i].id, anim_tick >> 3);
        if (room == 4 || room == 5) {
            bat_x += bat_dir; if (bat_x < 120 || bat_x > 500) bat_dir = -bat_dir;
            int by = (room == 4) ? 275 : 205, wing = ((anim_tick >> 2) & 1) ? -4 : 4;
            draw_box(bat_x + 8, by + 6, bat_x + 15, by + 13, 10);
            draw_line(bat_x, by + 8 + wing, bat_x + 8, by + 8, 15); draw_line(bat_x + 15, by + 8, bat_x + 23, by + 8 + wing, 15);
            if (px + 18 > bat_x && px + 4 < bat_x + 22 && py + 20 > by && py + 4 < by + 16) {
                energy -= 2; kb_beep(2200, 10, 5);
                if (energy <= 0) { kb_dialog("КОЛОБОК УСТАЛ!", "Летучие мыши отняли все силы.", "Возвращаемся на опушку к Деду..."); room = 0; px = 60; py = 392; energy = 100; }
            }
        }
        kb_draw_hero(px, py, dir, (!on_ground) ? 3 : walk_frame, blink);
        kb_puts(8, 456, "Рюкзак:", 14, 1);
        for (int s = 0; s < 3; s++) {
            kb_puts(76 + s * 185, 456, "[", 7, 1); kb_puts(84 + s * 185, 456, item_names[inv[s]], inv[s] ? 15 : 8, 1);
            kb_puts(84 + s * 185 + slen(item_names[inv[s]]) * 8, 456, "]", 7, 1);
        }
        for (volatile int d = 0; d < 45000; d++) {}
        int moving = 0; uint8_t k = KEY_IN;
        if (k == 27) { fmode = saved_fmode; return; }
        else if (k == 19 || k == 'a' || k == 'A') { px -= 8; dir = -1; moving = 1; }
        else if (k == 20 || k == 'd' || k == 'D') { px += 8; dir = 1; moving = 1; }
        else if ((k == 17 || k == 'w' || k == 'W') && on_ground) { vy = -17; on_ground = 0; kb_beep(700, 10, 12); }
        else if (k == 'i' || k == 'I') {
            if (inv[0] != 0) for (int i = 0; i < 20; i++) if (!objs[i].active) {
                objs[i].active = 1; objs[i].room = room; objs[i].x = px; objs[i].y = py; objs[i].id = inv[0];
                inv[0] = inv[1]; inv[1] = inv[2]; inv[2] = 0; kb_beep(1100, 10, 10); break;
            }
        } else if (k == 32 || k == 13) {
            int acted = 0;
            if (room == 2 && px >= 230 && px <= 370) for (int s = 0; s < 3; s++) if (inv[s] == 2) {
                inv[s] = 3; acted = 1; kb_dialog("ЛЕСНОЙ РУЧЕЙ", "Ты зачерпнул студёной ключевой воды!", "Теперь у тебя есть Ведро с Водой."); break;
            }
            for (int i = 0; i < 20 && !acted; i++) {
                if (!objs[i].active || objs[i].room != room) continue;
                int dx = objs[i].x - px; if (dx < 0) dx = -dx; int dy = objs[i].y - py; if (dy < 0) dy = -dy;
                if (dx < 36 && dy < 36) {
                    if (objs[i].id == 20) {
                        acted = 1; int win = 0; for (int s = 0; s < 3; s++) if (inv[s] == 6) win = 1;
                        if (win) { kb_dialog("ПОБЕДА! СОЛНЕЧНЫЙ САМОВАР ВЕРНУЛСЯ!", "Дед и Бабка благодарят тебя, смелый Колобок!", "В лесу снова тепло и светло. Игра пройдена!"); fmode = saved_fmode; return; }
                        else kb_dialog("ДЕД НА ЗАВАЛИНКЕ:", "Ох, Колобок, унёс Кащей наш Солнечный Самовар!", "Спроси у Медведя в роще - он подскажет дорогу.");
                    } else if (objs[i].id == 21) {
                        acted = 1; int u = 0;
                        for (int s = 0; s < 3; s++) if (inv[s] == 1) { inv[s] = 4; u = 1; kb_dialog("МЕДВЕДЬ-ПАСЕЧНИК:", "Вот спасибо за наливное Золотое Яблочко!", "Держи взамен Горшочек Мёда - Кот на мельнице его любит."); break; }
                        if (!u) kb_dialog("МЕДВЕДЬ-ПАСЕЧНИК:", "Эх, отведать бы спелого Золотого Яблочка...", "Оно растёт на ветке у избушки Деда!");
                    } else if (objs[i].id == 22) {
                        acted = 1; int u = 0;
                        for (int s = 0; s < 3; s++) if (inv[s] == 4) { inv[s] = 5; u = 1; kb_dialog("КОТ-МЕЛЬНИК:", "Мур-р! Какой душистый Горшочек Мёда!", "Возьми Ключ от Чёрного Моста. Огонь залей водой из ручья!"); break; }
                        if (!u) kb_dialog("КОТ-МЕЛЬНИК:", "Пропущу к мосту за Горшочек Мёда от Медведя!", "А Огненный Куст у двери боится студёной воды.");
                    } else if (objs[i].id == 23) {
                        acted = 1; int u = 0;
                        for (int s = 0; s < 3; s++) if (inv[s] == 3) { inv[s] = 0; objs[i].active = 0; u = 1; kb_dialog("ОГНЕННЫЙ КУСТ ПОТУШЕН!", "Ты выплеснул Ведро с Водой на пламя.", "Путь на Чёрный Мост свободен!"); break; }
                        if (!u) kb_dialog("ОГНЕННЫЙ КУСТ:", "Жаркое пламя преграждает проход!", "Нужно набрать воды в ручье.");
                    } else if (objs[i].id == 24) {
                        acted = 1; int u = 0;
                        for (int s = 0; s < 3; s++) if (inv[s] == 5) { inv[s] = 0; objs[i].active = 0; u = 1; kb_dialog("ВОРОТА ОТКРЫТЫ!", "Тяжёлый Ключ повернулся в замке.", "Впереди Башня Кащея!"); break; }
                        if (!u) kb_dialog("ВОРОТА ЧЁРНОГО МОСТА:", "Заперто на огромный кованый замок.", "Ключ хранится у Кота-Мельника.");
                    }
                }
            }
            for (int i = 0; i < 20 && !acted; i++) {
                if (!objs[i].active || objs[i].room != room || objs[i].id < 1 || objs[i].id > 6) continue;
                int dx = objs[i].x - px; if (dx < 0) dx = -dx; int dy = objs[i].y - py; if (dy < 0) dy = -dy;
                if (dx < 30 && dy < 30) for (int s = 0; s < 3; s++) if (inv[s] == 0) { inv[s] = objs[i].id; objs[i].active = 0; acted = 1; kb_beep(500, 12, 15); break; }
            }
        }
        walk_frame = moving ? ((walk_frame == 1) ? 2 : 1) : 0;
        for (int i = 0; i < 20; i++) if (objs[i].active && objs[i].room == room && objs[i].id == 10) {
            int dx = objs[i].x - px; if (dx < 0) dx = -dx; int dy = objs[i].y - py; if (dy < 0) dy = -dy;
            if (dx < 24 && dy < 24) { objs[i].active = 0; stars++; kb_beep(420, 12, 12); }
        }
        for (int i = 0; i < 20; i++) if (objs[i].active && objs[i].room == room && (objs[i].id == 23 || objs[i].id == 24)) if (px + 20 > objs[i].x) px = objs[i].x - 20;
        py += vy; vy += 2; if (vy > 14) vy = 14; on_ground = 0;
        for (int i = 0; i < 6; i++) if (plats[room][i].x2 > 0 && vy >= 0) if (px + 18 >= plats[room][i].x1 && px + 6 <= plats[room][i].x2) if (py + 24 >= plats[room][i].y1 && py + 24 - vy <= plats[room][i].y1 + 8) { py = plats[room][i].y1 - 24; vy = 0; on_ground = 1; }
        if (py > 430) {
            energy -= 20; kb_beep(2500, 12, 20); px = 40; py = 360; vy = 0;
            if (energy <= 0) { kb_dialog("ОЙ-ОЙ!", "Колобок упал в воду и потерял силы.", "Начинаем снова у избушки Деда!"); room = 0; px = 60; py = 392; energy = 100; }
        }
if (px > 616) { if (room < 5) { room++; px = 12; } else px = 616; }
else if (px < 4) { if (room > 0) { room--; px = 608; } else px = 4; }
}
}
#endif
