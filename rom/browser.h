#ifndef BROWSER_H
#define BROWSER_H

#include <stdint.h>
#include "video.h"
#include "data.h"
#include "mouse.h"


typedef struct {
    char text[78];
    uint8_t link_id[78]; // 0 = обычный текст, 1..250 = номер гиперссылки
} WebRow;

#define WEB_ROWS_MAX 1188
/* 1188 * 156 = 185328 bytes: 0x2A0000..0x2CD3EF, below IRC at 0x2E0000. */
static WebRow *web_rows = (WebRow *)0x2A0000; // До 1200 строк в RAM
static int web_row_cnt = 0;
static int web_link_cnt = 0;

static void web_puts(int col, int row, const char *s, uint8_t fg, uint8_t bg) {
    for (int i = 0; s[i] && (col + i) < 80; i++)
        putc_xy((col + i) * 8, row * 16, s[i], fg, bg);
}

static void web_layout_document(const char *src) {
    web_row_cnt = 0;
    int col = 0;
    uint8_t cur_link = 0;
    for (int c = 0; c < 78; c++) { web_rows[0].text[c] = 0; web_rows[0].link_id[c] = 0; }

    for (int i = 0; src[i] && web_row_cnt < WEB_ROWS_MAX; i++) {
        uint8_t ch = (uint8_t)src[i];
        if (ch == 0x01 && src[i + 1]) {
            cur_link = (uint8_t)src[++i];
            continue;
        }
        if (ch == 0x02) {
            cur_link = 0;
            continue;
        }
        if (ch == '\n') {
            if (col == 0 && web_row_cnt > 0 && web_rows[web_row_cnt - 1].text[0] == 0) continue;
            web_rows[web_row_cnt].text[col] = 0;
            web_row_cnt++;
            col = 0;
            if (web_row_cnt >= WEB_ROWS_MAX) break;
            for (int c = 0; c < 78; c++) { web_rows[web_row_cnt].text[c] = 0; web_rows[web_row_cnt].link_id[c] = 0; }
            continue;
        }
        if (col >= 76) {
            web_rows[web_row_cnt].text[col] = 0;
            web_row_cnt++;
            col = 0;
            if (web_row_cnt >= WEB_ROWS_MAX) break;
            for (int c = 0; c < 78; c++) { web_rows[web_row_cnt].text[c] = 0; web_rows[web_row_cnt].link_id[c] = 0; }
        }
        web_rows[web_row_cnt].text[col] = (char)ch;
        web_rows[web_row_cnt].link_id[col] = cur_link;
        col++;
    }
    if (web_row_cnt < WEB_ROWS_MAX) {
        web_rows[web_row_cnt].text[col] = 0;
        web_row_cnt++;
    }
}

static int web_edit_url(char *url_buf) {
    char tmp[128];
    scpy(tmp, url_buf, 128);
    int len = slen(tmp);
    while (1) {
        for (int c = 5; c < 79; c++) putc_xy(c * 8, 16, ' ', 15, 4);
        int off = (len > 70) ? (len - 70) : 0;
        web_puts(5, 1, &tmp[off], 15, 4);
        putc_xy((5 + len - off) * 8, 16, '_', 14, 4);
        uint8_t k = 0;
        while (!(k = KEY_IN)) {}
        if (k == 13 && len > 0) {
            scpy(url_buf, tmp, 128);
            return 1;
        } else if (k == 27) {
            return 0;
        } else if (k == 8 && len > 0) {
            tmp[--len] = 0;
        } else if (k >= 32 && k != 127 && len < 120) {
            tmp[len++] = (char)k;
            tmp[len] = 0;
        }
    }
}

static void sync_visible_link(int top_row, int *sel_link, int force_first) {
    int vis_first = 0, cur_vis = 0;
    for (int r = top_row; r < top_row + 27 && r < web_row_cnt; r++) {
        for (int c = 0; web_rows[r].text[c]; c++) {
            uint8_t lid = web_rows[r].link_id[c];
            if (lid > 0) {
                if (!vis_first) vis_first = lid;
                if (lid == *sel_link) cur_vis = 1;
            }
        }
    }
    if ((force_first || !cur_vis) && vis_first > 0) *sel_link = vis_first;
}

void run_browser(const char *start_url) {
    uint16_t saved_tmode = TEXT_MODE;
    int saved_fmode = fmode, saved_ink = ink, saved_paper = paper;
    uint8_t saved_border = BORDER_COLOR;
    TEXT_MODE = 1; fmode = 1; ink = 15; paper = 1; cls();
    mouse_show(1);

    char cur_url[128];
    char history[16][128];
    int hist_top = 0;

    if (start_url && start_url[0]) scpy(cur_url, start_url, 128);
    else scpy(cur_url, "http://example.com", 128);

    int top_row = 0;
    int sel_link = 1;
    int need_load = 1;
    uint16_t enc_mode = 0;
    const char *enc_names[4] = {"AUTO", "UTF8", "1251", "KOI8"};
    int redraw = 1;
    int initial_edit = 1;
    char status_bar[80] = "Enter URL and press ENTER";

    while (1) {
        if (initial_edit) {
            initial_edit = 0;
            for (int i = 160; i < 2320; i++) TEXT_RAM[i] = 0xF020;
            BORDER_COLOR = 1;
            for (int c = 0; c < 80; c++) { putc_xy(c * 8, 0, ' ', 15, 1); putc_xy(c * 8, 16, ' ', 0, 7); putc_xy(c * 8, 464, ' ', 15, 1); }
            web_puts(1, 0, "CATEYE-68 WEB BROWSER  |  MySpectrum68", 14, 1);
            web_puts(1, 1, "URL:", 0, 7);
            web_puts(5, 1, cur_url, 1, 7);
            web_puts(1, 29, status_bar, 15, 1);
            web_edit_url(cur_url);
            need_load = 1;
        }
        if (need_load) {
            need_load = 0;
            for (int c = 0; c < 80; c++) putc_xy(c * 8, 464, ' ', 15, 1);
            web_puts(1, 29, "Loading page... Please wait...", 14, 1);

            char *ubuf = (char *)0x1A0000;
            scpy(ubuf, cur_url, 128);
            NET_HOST_PTR = 0x1A0000;
            NET_PORT     = enc_mode;
            NET_CMD      = 8;
            for (volatile uint32_t w = 0; w < 3000000UL && NET_CMD == 8; w++) {}

            if (NET_STATUS == 1) {
                web_link_cnt = (int)NET_PORT;
                web_layout_document((const char *)0x200000);
                top_row = 0;
                sel_link = (web_link_cnt > 0) ? 1 : 0;
                scpy(status_bar, "OK | Links: ", 80);
                char lb[12]; int_to_buf(web_link_cnt, lb);
                scat(status_bar, lb, 80);
                scat(status_bar, " | [E] Enc:", 80); scat(status_bar, enc_names[enc_mode], 80); scat(status_bar, " [G] URL [Tab/Click] Go [B] Back", 80);
            } else {
                web_row_cnt = 2;
                web_link_cnt = 0;
                sel_link = 0;
                top_row = 0;
                scpy(web_rows[0].text, "Error: Could not load URL!", 78);
                scpy(web_rows[1].text, cur_url, 78);
                for (int c = 0; c < 78; c++) { web_rows[0].link_id[c] = 0; web_rows[1].link_id[c] = 0; }
                scpy(status_bar, "Connection failed. Press [G] to enter another URL.", 80);
            }
            redraw = 1;
        }

        if (redraw) {
            redraw = 0;
            for (int i = 160; i < 2320; i++) TEXT_RAM[i] = 0xF020; // Белый фон страницы
            BORDER_COLOR = 1;

            // Шапка браузера
            for (int c = 0; c < 80; c++) {
                putc_xy(c * 8, 0, ' ', 15, 1);
                putc_xy(c * 8, 16, ' ', 0, 7);
            }
            web_puts(1, 0, "CATEYE-68 WEB BROWSER  |  MySpectrum68", 14, 1);
            web_puts(1, 1, "URL:", 0, 7);
            web_puts(5, 1, cur_url, 1, 7);

            // Текст страницы (строки 2..28 = 27 строк)
            for (int r = 0; r < 27; r++) {
                int ri = top_row + r;
                int c = 0;
                if (ri < web_row_cnt) {
                    for (; web_rows[ri].text[c] && c < 78; c++) {
                        uint8_t lid = web_rows[ri].link_id[c];
                        uint8_t fg = 0, bg = 15;
                        if (lid > 0) {
                            if (lid == sel_link) { fg = 15; bg = 1; }
                            else { fg = 1; bg = 15; }
                        }
                        putc_xy((1 + c) * 8, (2 + r) * 16, web_rows[ri].text[c], fg, bg);
                    }
                }
                for (; c < 78; c++) putc_xy((1 + c) * 8, (2 + r) * 16, ' ', 0, 15);
                putc_xy(0, (2 + r) * 16, ' ', 0, 15);
            }

            for (int r = 0; r < 27; r++) putc_xy(79 * 8, (2 + r) * 16, (char)176, 8, 7);
            if (web_row_cnt > 27) {
                int thumb = (top_row * 26) / (web_row_cnt - 27);
                if (thumb > 26) thumb = 26;
                putc_xy(79 * 8, (2 + thumb) * 16, (char)219, 1, 7);
            }

            // Нижняя строка статуса
            for (int c = 0; c < 80; c++) putc_xy(c * 8, 464, ' ', 15, 1);
            web_puts(1, 29, status_bar, 15, 1);
        }

        // Обработка кликов мыши
        uint8_t mc = mouse_click();
        if (mc & 2) { // Правый клик = Back
            if (hist_top > 0) {
                scpy(cur_url, history[--hist_top], 128);
                need_load = 1;
            }
        } else if (mc & 1) {
            int mx = MOUSE_X, my = MOUSE_Y;
            if (my >= 16 && my < 32) { // Клик по адресной строке
                if (web_edit_url(cur_url)) {
                    if (hist_top < 15) scpy(history[hist_top++], (char *)0x1A0000, 128);
                    need_load = 1;
                } else redraw = 1;
            } else if (mx >= 632 && my >= 32 && my < 464 && web_row_cnt > 27) { // Клик по скроллбару
                int rel = (my - 32) * (web_row_cnt - 27) / 432;
                top_row = rel;
                redraw = 1;
            } else if (my >= 32 && my < 464) { // Клик по ссылке на странице
                int r = (my - 32) / 16;
                int c = (mx / 8) - 1;
                int ri = top_row + r;
                if (ri < web_row_cnt && c >= 0 && c < 78) {
                    uint8_t lid = web_rows[ri].link_id[c];
                    if (lid > 0 && lid <= web_link_cnt) {
                        sel_link = lid;
                        if (hist_top < 15) scpy(history[hist_top++], cur_url, 128);
                        const char *links_tbl = (const char *)0x280000;
                        scpy(cur_url, &links_tbl[(lid - 1) * 256], 128);
                        need_load = 1;
                    }
                }
            } else if (my >= 464) {
                if (mx >= 120 && mx < 216) { enc_mode = (enc_mode + 1) & 3; need_load = 1; }
                else if (mx >= 216 && mx < 304) {
                    char prev_u[128]; scpy(prev_u, cur_url, 128);
                    if (web_edit_url(cur_url)) { if (hist_top < 15) scpy(history[hist_top++], prev_u, 128); need_load = 1; } else redraw = 1;
                } else if (mx >= 432 && mx < 520 && hist_top > 0) {
                    scpy(cur_url, history[--hist_top], 128); need_load = 1;
                }
            }
        }

        uint8_t k = KEY_IN;
        if (!k) continue;

        if (k == 27) {
            TEXT_MODE = saved_tmode;
            fmode = saved_fmode; ink = saved_ink; paper = saved_paper;
            BORDER_COLOR = saved_border;
            return;
        } else if (k == 'e' || k == 'E' || k == 0x93 || k == 0xE3) { enc_mode = (enc_mode + 1) & 3; need_load = 1; }
        else if (k == 'g' || k == 'G' || k == 0x8F || k == 0xAF) {
            char prev_u[128]; scpy(prev_u, cur_url, 128);
            if (web_edit_url(cur_url)) {
                if (hist_top < 15) scpy(history[hist_top++], prev_u, 128);
                need_load = 1;
            } else redraw = 1;
        } else if (k == 'b' || k == 'B' || k == 0x88 || k == 0xA8 || k == 8 || k == 19) {
            if (hist_top > 0) {
                scpy(cur_url, history[--hist_top], 128);
                need_load = 1;
            }
        } else if (k == 17 && top_row > 0) { // Вверх
            top_row--; sync_visible_link(top_row, &sel_link, 0); redraw = 1;
        } else if (k == 18 && top_row + 27 < web_row_cnt) { // Вниз
            top_row++; sync_visible_link(top_row, &sel_link, 0); redraw = 1;
        } else if (k == 21) { // F2 / PgUp
            top_row -= 27; if (top_row < 0) top_row = 0; sync_visible_link(top_row, &sel_link, 1); redraw = 1;
        } else if (k == 22) { // F3 / PgDn
            top_row += 27; if (top_row + 27 > web_row_cnt) top_row = (web_row_cnt > 27) ? (web_row_cnt - 27) : 0; sync_visible_link(top_row, &sel_link, 1); redraw = 1;
        } else if (k == 9 && web_link_cnt > 0) { // Tab -> следующая ссылка
            sel_link++;
            if (sel_link > web_link_cnt) sel_link = 1;
            // Автопрокрутка к выбранной ссылке
            for (int r = 0; r < web_row_cnt; r++) {
                int found = 0;
                for (int c = 0; web_rows[r].text[c]; c++) if (web_rows[r].link_id[c] == sel_link) { found = 1; break; }
                if (found) {
                    if (r < top_row || r >= top_row + 27) top_row = (r > 3) ? (r - 3) : 0;
                    break;
                }
            }
            redraw = 1;
            while (KEY_IN == 9) {}
        } else if (k == 25 && web_link_cnt > 0) { // Shift+Tab -> �।���� ��뫪� (��� � Lynx)
            sel_link--;
            if (sel_link < 1) sel_link = web_link_cnt;
            for (int r = 0; r < web_row_cnt; r++) {
                int found = 0;
                for (int c = 0; web_rows[r].text[c]; c++) if (web_rows[r].link_id[c] == sel_link) { found = 1; break; }
                if (found) {
                    if (r < top_row || r >= top_row + 27) top_row = (r > 3) ? (r - 3) : 0;
                    break;
                }
            }
            redraw = 1;
            while (KEY_IN == 25) {}
        } else if ((k == 13 || k == 20) && sel_link > 0 && sel_link <= web_link_cnt) { // Enter -> перейти по ссылке
            if (hist_top < 15) scpy(history[hist_top++], cur_url, 128);
            const char *links_tbl = (const char *)0x280000;
            scpy(cur_url, &links_tbl[(sel_link - 1) * 256], 128);
            need_load = 1;
        }
    }
}

#endif
