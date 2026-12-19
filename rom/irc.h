#ifndef IRC_H
#define IRC_H

#include <stdint.h>
#include "video.h"
#include "data.h"
#include "bios.h"

#define NET_HOST_PTR (*(volatile uint32_t *)0xF00920)
#define NET_PORT     (*(volatile uint16_t *)0xF00924)
#define NET_BUF_PTR  (*(volatile uint32_t *)0xF00926)
#define NET_LEN      (*(volatile uint32_t *)0xF0092A)
#define NET_STATUS   (*(volatile uint8_t  *)0xF0092E)
#define NET_CMD      (*(volatile uint8_t  *)0xF0092F)

static char irc_server[64]  = "irc.rusnet.org.ru";
static uint16_t irc_port    = 6667;
static char irc_channel[32] = "#rusnet";
static char irc_nick[20]    = "MySpec68";
static uint8_t irc_srv_enc  = 0; // 0=AUTO, 1=UTF8, 2=CP1251
static char irc_line_buf[1024];
static int  irc_line_len    = 0;

typedef struct {
    char name[28];
    int  users;
    char topic[42];
} IrcChanEntry;

static IrcChanEntry *irc_clist = (IrcChanEntry *)0x2E0000;
static int irc_clist_cnt = 0;
static int irc_list_mode = 0;
static int irc_list_sel  = 0;
static int irc_list_top  = 0;

static void irc_puts(int col, int row, const char *s, uint8_t fg, uint8_t bg) {
    for (int i = 0; s[i] && (col + i) < 80; i++)
        putc_xy((col + i) * 8, row * 16, s[i], fg, bg);
}

static void irc_to_cp866(const char *src, char *dst, int max_out) {
    // Автоопределение UTF-8 vs Windows-1251
    int utf_pairs = 0, non_utf = 0;
    for (int k = 0; src[k]; k++) {
        uint8_t b1 = (uint8_t)src[k], b2 = (uint8_t)src[k + 1];
        if ((b1 == 0xD0 || b1 == 0xD1) && (b2 >= 0x80 && b2 <= 0xBF)) { utf_pairs++; k++; }
        else if (b1 >= 0xC0) non_utf++;
    }
    int use_1251 = (irc_srv_enc == 2) || (irc_srv_enc == 0 && non_utf > utf_pairs);

    int i = 0, o = 0;
    while (src[i] && o < max_out - 1) {
        uint8_t c = (uint8_t)src[i];
        if (c >= 32 && c < 127) { dst[o++] = (char)c; i++; }
        else if (use_1251 && c >= 128) {
            if (c >= 0xC0 && c <= 0xEF) dst[o++] = (char)(128 + (c - 0xC0));
            else if (c >= 0xF0) dst[o++] = (char)(224 + (c - 0xF0));
            else if (c == 0xA8) dst[o++] = (char)240;
            else if (c == 0xB8) dst[o++] = (char)241;
            else dst[o++] = ' ';
            i++;
        } else if (c == 0xD0 && src[i + 1]) {
            uint8_t c2 = (uint8_t)src[i + 1];
            if (c2 == 0x81) dst[o++] = (char)240;
            else if (c2 >= 0x90 && c2 <= 0xBF) dst[o++] = (char)(128 + (c2 - 0x90));
            i += 2;
        } else if (c == 0xD1 && src[i + 1]) {
            uint8_t c2 = (uint8_t)src[i + 1];
            if (c2 == 0x91) dst[o++] = (char)241;
            else if (c2 >= 0x80 && c2 <= 0x8F) dst[o++] = (char)(224 + (c2 - 0x80));
            i += 2;
        } else if ((c & 0xE0) == 0xC0 && src[i + 1]) i += 2;
        else if ((c & 0xF0) == 0xE0 && src[i + 1] && src[i + 2]) i += 3;
        else i++;
    }
    dst[o] = 0;
}

static int irc_cp866_to_out(const char *src, char *dst, int max_out) {
    int i = 0, o = 0;
    while (src[i] && o < max_out - 2) {
        uint8_t c = (uint8_t)src[i++];
        if (c < 128) dst[o++] = (char)c;
        else if (irc_srv_enc == 2) { // Windows-1251 для старых русских IRC
            if (c >= 128 && c <= 175) dst[o++] = (char)(0xC0 + (c - 128));
            else if (c >= 224 && c <= 239) dst[o++] = (char)(0xF0 + (c - 224));
            else if (c == 240) dst[o++] = (char)0xA8;
            else if (c == 241) dst[o++] = (char)0xB8;
        } else { // UTF-8
            if (c >= 128 && c <= 175) { dst[o++] = (char)0xD0; dst[o++] = (char)(0x90 + (c - 128)); }
            else if (c >= 224 && c <= 239) { dst[o++] = (char)0xD1; dst[o++] = (char)(0x80 + (c - 224)); }
            else if (c == 240) { dst[o++] = (char)0xD0; dst[o++] = (char)0x81; }
            else if (c == 241) { dst[o++] = (char)0xD1; dst[o++] = (char)0x91; }
        }
    }
    dst[o] = 0;
    return o;
}

static int irc_send_raw(const char *s) {
    char *tx = (char *)0x19E000;
    int len = slen(s);
    for (int i = 0; i < len; i++) tx[i] = s[i];
    NET_BUF_PTR = 0x19E000;
    NET_LEN     = (uint32_t)len;
    net_exec(3);
    return (NET_STATUS == 1);
}

static int irc_send_line(const char *cp_line) {
    char out[512];
    irc_cp866_to_out(cp_line, out, 508);
    scat(out, "\r\n", 512);
    return irc_send_raw(out);
}

static void irc_edit_field(int col, int row, char *buf, int max_len) {
    char tmp[64];
    scpy(tmp, buf, max_len);
    int len = slen(tmp);
    while (1) {
        for (int i = 0; i < max_len; i++) putc_xy((col + i) * 8, row * 16, ' ', 15, 4);
        irc_puts(col, row, tmp, 15, 4);
        putc_xy((col + len) * 8, row * 16, '_', 14, 4);
        uint8_t k = 0;
        while (!(k = KEY_IN)) {}
        if (k == 13 && len > 0) { scpy(buf, tmp, max_len); return; }
        else if (k == 27) return;
        else if (k == 8 && len > 0) tmp[--len] = 0;
        else if (k >= 32 && k < 127 && len < max_len - 1) { tmp[len++] = (char)k; tmp[len] = 0; }
    }
}

static int irc_select_server_modal(void) {
    const char *hosts[7] = {
        "irc.rusnet.org.ru",
        "irc.wenet.ru",
        "irc.dal.net.ru",
        "irc.forestnet.org",
        "irc.libera.chat",
        "irc.efnet.org",
        "Custom Server..."
    };
    const char *chans[7] = {
        "#rusnet", "#chat", "#dalnet", "#forest", "#zx", "#zxspectrum", "#chat"
    };
    const char *desc[7] = {
        "RusNet (RU) - Главная русская сеть",
        "WeNet (RU)  - Русский чат и города",
        "DALnet (RU) - Русскоязычная сеть",
        "ForestNet   - Русские каналы",
        "Libera.Chat - ZX Spectrum / Linux",
        "EFnet       - Классика 90-х",
        "Ввести свой адрес сервера вручную"
    };
    const uint8_t encs[7] = { 0, 2, 2, 0, 1, 1, 0 };
    int sel = 0;

    while (1) {
        for (int i = 0; i < 640 * 480; i++) vram[i] = 1;
        BORDER_COLOR = 1;
        for (int c = 0; c < 80; c++) putc_xy(c * 8, 0, ' ', 15, 3);
        irc_puts(2, 0, "IRC-68 SERVER DIRECTORY  |  Выбор IRC-сети", 0, 3);

        putc_xy(40, 64, (char)201, 15, 1); putc_xy(592, 64, (char)187, 15, 1);
        putc_xy(40, 336, (char)200, 15, 1); putc_xy(592, 336, (char)188, 15, 1);
        for (int c = 6; c < 74; c++) { putc_xy(c * 8, 64, (char)205, 15, 1); putc_xy(c * 8, 336, (char)205, 15, 1); }
        for (int r = 5; r < 21; r++) { putc_xy(40, r * 16, (char)186, 15, 1); putc_xy(592, r * 16, (char)186, 15, 1); }

        irc_puts(7, 5, "Выберите сервер из списка (Вверх/Вниз + Enter):", 14, 1);
        for (int i = 0; i < 7; i++) {
            int act = (i == sel);
            uint8_t fg = act ? 0 : 15, bg = act ? 13 : 1;
            for (int c = 7; c < 73; c++) putc_xy(c * 8, (7 + i * 2) * 16, ' ', fg, bg);
            irc_puts(8, 7 + i * 2, hosts[i], act ? 0 : 14, bg);
            irc_puts(28, 7 + i * 2, desc[i], fg, bg);
        }
        irc_puts(7, 23, "Текущий ник:", 11, 1); irc_puts(20, 23, irc_nick, 15, 1);
        irc_puts(7, 25, "[Enter] Подключиться   [N] Сменить ник   [Esc] Выход", 7, 1);

        uint8_t k = 0;
        while (!(k = KEY_IN)) {}
        if (k == 27) return 0;
        else if (k == 17 && sel > 0) sel--;
        else if (k == 18 && sel < 6) sel++;
        else if (k == 'n' || k == 'N') irc_edit_field(20, 23, irc_nick, 15);
        else if (k == 13) {
            if (sel == 6) {
                irc_puts(7, 22, "Адрес сервера:", 14, 1);
                irc_edit_field(22, 22, irc_server, 36);
                irc_srv_enc = 0;
            } else {
                scpy(irc_server, hosts[sel], 64);
                scpy(irc_channel, chans[sel], 32);
                irc_srv_enc = encs[sel];
            }
            return 1;
        }
    }
}

static void irc_add_line(char chat_lines[][78], int *chat_cnt, const char *s) {
    if (*chat_cnt < 20) scpy(chat_lines[(*chat_cnt)++], s, 78);
    else {
        for (int i = 0; i < 19; i++) scpy(chat_lines[i], chat_lines[i + 1], 78);
        scpy(chat_lines[19], s, 78);
    }
}

void run_irc(void) {
    uint16_t saved_tmode = TEXT_MODE; TEXT_MODE = 0;
    int saved_fmode = fmode;
    fmode = 1;
    if (!irc_select_server_modal()) { TEXT_MODE = saved_tmode; fmode = saved_fmode; return; }

    int connected = 0;
    int auto_conn = 1;
    int irc_users = 0;
    char status_msg[24] = "OFFLINE";
    char chat_lines[20][78];
    int chat_cnt = 0;
    char input_buf[72];
    int in_len = 0;
    input_buf[0] = 0;
    irc_line_len = 0;

    #define add_irc(str_arg) irc_add_line(chat_lines, &chat_cnt, (str_arg))

    int redraw = 1;
    uint32_t poll_div = 0;

    while (1) {
        if (redraw) {
            redraw = 0;
            for (int i = 0; i < 640 * 480; i++) vram[i] = 0;
            BORDER_COLOR = 1;

            for (int c = 0; c < 80; c++) { putc_xy(c * 8, 0, ' ', 15, 1); putc_xy(c * 8, 16, ' ', 15, 1); }
            irc_puts(1, 0, "IRC-68 CLIENT  |  MySpectrum68", 14, 1);
            irc_puts(42, 0, "Nick:", 11, 1); irc_puts(47, 0, irc_nick, 15, 1);
            irc_puts(63, 0, "St:", 11, 1);   irc_puts(66, 0, status_msg, connected ? 12 : 10, 1);

            irc_puts(1, 1, "Srv:", 11, 1); irc_puts(5, 1, irc_server, 15, 1);
            irc_puts(38, 1, "Chan:", 11, 1); irc_puts(43, 1, irc_channel, 14, 1);
            if (connected) { char ub[12]; int_to_buf(irc_users, ub); irc_puts(63, 1, "Users:", 11, 1); irc_puts(69, 1, ub, 12, 1); }

            if (irc_list_mode) {
                for (int c = 0; c < 80; c++) putc_xy(c * 8, 2 * 16, ' ', 0, 7);
                irc_puts(1, 2, "CHANNEL NAME", 0, 7);
                irc_puts(26, 2, "USERS", 0, 7);
                irc_puts(34, 2, "TOPIC", 0, 7);
                if (irc_clist_cnt == 0) {
                    irc_puts(2, 5, "Загрузка списка каналов с сервера...", 14, 0);
                } else {
                    if (irc_list_sel < irc_list_top) irc_list_top = irc_list_sel;
                    if (irc_list_sel >= irc_list_top + 20) irc_list_top = irc_list_sel - 19;
                    for (int r = 0; r < 20 && (irc_list_top + r) < irc_clist_cnt; r++) {
                        int idx = irc_list_top + r;
                        int act = (idx == irc_list_sel);
                        uint8_t fg = act ? 0 : 15, bg = act ? 13 : 0;
                        if (act) for (int c = 0; c < 80; c++) putc_xy(c * 8, (3 + r) * 16, ' ', fg, bg);
                        irc_puts(1, 3 + r, irc_clist[idx].name, act ? 0 : 14, bg);
                        char ub[12]; int_to_buf(irc_clist[idx].users, ub);
                        irc_puts(26, 3 + r, ub, act ? 0 : 12, bg);
                        irc_puts(34, 3 + r, irc_clist[idx].topic, fg, bg);
                    }
                }
                for (int c = 0; c < 80; c++) putc_xy(c * 8, 24 * 16, (char)196, 7, 0);
                char cnt_s[16]; int_to_buf(irc_clist_cnt, cnt_s);
                irc_puts(1, 25, "Найдено каналов:", 11, 0); irc_puts(18, 25, cnt_s, 14, 0);
                irc_puts(1, 28, "[Вверх/Вниз] Выбор   [Enter] Войти в канал   [Esc/L] Назад в чат", 7, 0);
            } else {
                for (int i = 0; i < chat_cnt; i++) {
                    uint8_t col = (chat_lines[i][0] == '*') ? 14 : ((chat_lines[i][0] == '<') ? 15 : 13);
                    irc_puts(1, 3 + i, chat_lines[i], col, 0);
                }
                for (int c = 0; c < 80; c++) putc_xy(c * 8, 24 * 16, (char)196, 7, 0);
                irc_puts(1, 25, "IRC>", 12, 0);
                irc_puts(6, 25, input_buf, 15, 0);
                putc_xy((6 + in_len) * 8, 25 * 16, '_', 14, 0);
                irc_puts(1, 28, "[L] Каналы [S] Сервер [J] Канал [N] Ник | /msg NickServ ... /join #ch", 7, 0);
            }
        }

        if (auto_conn && !connected) {
            auto_conn = 0;
            irc_puts(66, 0, "CONNECT...", 14, 1);
            char *hbuf = (char *)0x1A0000;
            scpy(hbuf, irc_server, 64);
            NET_HOST_PTR = 0x1A0000;
            NET_PORT     = irc_port;
            net_exec(2);
            if (NET_STATUS == 1) {
                connected = 1; irc_line_len = 0; irc_users = 0;
                scpy(status_msg, "ONLINE", 24);
                char ncmd[64]; scpy(ncmd, "NICK ", 64); scat(ncmd, irc_nick, 64);
                irc_send_line(ncmd);
                char ucmd[96]; scpy(ucmd, "USER ", 96); scat(ucmd, irc_nick, 96); scat(ucmd, " 0 * :MySpectrum68", 96);
                irc_send_line(ucmd);
                add_irc("* Подключено! Регистрация сессии...");
            } else {
                scpy(status_msg, "FAILED", 24);
                add_irc("* Ошибка подключения! Нажмите [S] для выбора другого сервера.");
            }
            redraw = 1;
        }

        if (connected && (++poll_div >= 400)) {
            poll_div = 0;
            while (1) {
                NET_BUF_PTR = 0x19F000;
                NET_LEN     = 2048;
                net_exec(4);
                if (NET_STATUS == 0xFF) {
                    connected = 0; scpy(status_msg, "OFFLINE", 24);
                    add_irc("* Сервер разорвал соединение. Нажмите [C] или [S].");
                    redraw = 1; break;
                }
                if (NET_STATUS != 1 || NET_LEN == 0) break;
                uint8_t *rx = (uint8_t *)0x19F000;
                int n = (int)NET_LEN;
                for (int i = 0; i < n; i++) {
                    char ch = (char)rx[i];
                    if (ch == '\r') continue;
                    if (ch == '\n') {
                        irc_line_buf[irc_line_len] = 0;
                        if (irc_line_len > 0) {
                            if (irc_line_buf[0]=='P' && irc_line_buf[1]=='I' && irc_line_buf[2]=='N' && irc_line_buf[3]=='G') {
                                char pong[256]; scpy(pong, "PONG ", 256); scat(pong, &irc_line_buf[5], 256);
                                irc_send_line(pong);
                            } else {
                                char sender[24] = "srv";
                                char *p = irc_line_buf;
                                if (*p == ':') {
                                    p++; int si = 0;
                                    while (*p && *p != '!' && *p != ' ' && si < 20) sender[si++] = *p++;
                                    sender[si] = 0;
                                    while (*p && *p != ' ') p++;
                                    if (*p == ' ') p++;
                                }
                                if (p[0]=='P' && p[1]=='R' && p[2]=='I' && p[3]=='V' && p[4]=='M' && p[5]=='S' && p[6]=='G') {
                                    char *col_msg = p;
                                    while (*col_msg && *col_msg != ':') col_msg++;
                                    if (*col_msg == ':') {
                                        col_msg++;
                                        char cp_msg[256]; irc_to_cp866(col_msg, cp_msg, 256);
                                        char out[78]; scpy(out, "<", 78); scat(out, sender, 78); scat(out, "> ", 78); scat(out, cp_msg, 78);
                                        add_irc(out); redraw = 1;
                                    }
                                } else if (p[0]=='N' && p[1]=='O' && p[2]=='T' && p[3]=='I' && p[4]=='C' && p[5]=='E') {
                                    char *col_msg = p;
                                    while (*col_msg && *col_msg != ':') col_msg++;
                                    if (*col_msg == ':') {
                                        col_msg++;
                                        char cp_msg[256]; irc_to_cp866(col_msg, cp_msg, 256);
                                        char out[78]; scpy(out, "-", 78); scat(out, sender, 78); scat(out, "- ", 78); scat(out, cp_msg, 78);
                                        add_irc(out); redraw = 1;
                                    }
                                } else if (p[0]=='3' && p[1]=='2' && p[2]=='2') {
                                    char *q = p + 3;
                                    while (*q == ' ') q++;
                                    while (*q && *q != ' ') q++;
                                    while (*q == ' ') q++;
                                    if (*q == '#' && irc_clist_cnt < 500) {
                                        int ci = 0;
                                        while (*q && *q != ' ' && ci < 27) irc_clist[irc_clist_cnt].name[ci++] = *q++;
                                        irc_clist[irc_clist_cnt].name[ci] = 0;
                                        while (*q == ' ') q++;
                                        int ucnt = 0;
                                        while (*q >= '0' && *q <= '9') { ucnt = ucnt * 10 + (*q - '0'); q++; }
                                        irc_clist[irc_clist_cnt].users = ucnt;
                                        while (*q && *q != ':') q++;
                                        if (*q == ':') q++;
                                        irc_to_cp866(q, irc_clist[irc_clist_cnt].topic, 41);
                                        irc_clist_cnt++;
                                        if (irc_list_mode && (irc_clist_cnt <= 20 || (irc_clist_cnt % 10) == 0)) redraw = 1;
                                    }
                                } else if (p[0]=='3' && p[1]=='2' && p[2]=='3') {
                                    if (irc_list_mode) redraw = 1;
                                } else if (p[0]=='3' && p[1]=='5' && p[2]=='3') {
                                    char *col_msg = p;
                                    while (*col_msg && *col_msg != ':') col_msg++;
                                    if (*col_msg == ':') {
                                        col_msg++;
                                        int cnt = 0; char *u = col_msg;
                                        while (*u) { while (*u == ' ') u++; if (!*u) break; cnt++; while (*u && *u != ' ') u++; }
                                        irc_users += cnt;
                                        char out[78]; scpy(out, "* Участники: ", 78); scat(out, col_msg, 78);
                                        add_irc(out); redraw = 1;
                                    }
                                } else if (p[0]=='J' && p[1]=='O' && p[2]=='I' && p[3]=='N') {
                                    if (sender[0] == irc_nick[0] && slen(sender) == slen(irc_nick)) irc_users = 0;
                                    else irc_users++;
                                    char out[78]; scpy(out, "* ", 78); scat(out, sender, 78); scat(out, " вошёл в канал", 78);
                                    add_irc(out); redraw = 1;
                                } else if ((p[0]=='P' && p[1]=='A' && p[2]=='R' && p[3]=='T') || (p[0]=='Q' && p[1]=='U' && p[2]=='I' && p[3]=='T')) {
                                    if (irc_users > 1) irc_users--;
                                    char out[78]; scpy(out, "* ", 78); scat(out, sender, 78); scat(out, " вышел", 78);
                                    add_irc(out); redraw = 1;
                                } else if (p[0]=='0' && p[1]=='0' && p[2]=='1') {
                                    char jcmd[64]; scpy(jcmd, "JOIN ", 64); scat(jcmd, irc_channel, 64);
                                    irc_send_line(jcmd);
                                    add_irc("* Вход выполнен! Открываем канал...");
                                    redraw = 1;
                                } else {
                                    char *col_msg = p;
                                    while (*col_msg && *col_msg != ':') col_msg++;
                                    if (*col_msg == ':') {
                                        col_msg++;
                                        char cp_msg[256]; irc_to_cp866(col_msg, cp_msg, 256);
                                        char out[78]; scpy(out, "* ", 78); scat(out, cp_msg, 78);
                                        add_irc(out); redraw = 1;
                                    }
                                }
                            }
                        }
                        irc_line_len = 0;
                    } else if (irc_line_len < 1020) {
                        irc_line_buf[irc_line_len++] = ch;
                    }
                }
            }
        }
        uint8_t k = KEY_IN;
        if (!k) continue;
        if (irc_list_mode) {
            if (k == 27 || k == 'l' || k == 'L') { irc_list_mode = 0; redraw = 1; }
            else if (k == 17 && irc_list_sel > 0) { irc_list_sel--; redraw = 1; }
            else if (k == 18 && irc_list_sel + 1 < irc_clist_cnt) { irc_list_sel++; redraw = 1; }
            else if (k == 13 && irc_clist_cnt > 0) {
                char pcmd[64]; scpy(pcmd, "PART ", 64); scat(pcmd, irc_channel, 64);
                irc_send_line(pcmd);
                scpy(irc_channel, irc_clist[irc_list_sel].name, 28);
                irc_users = 0;
                char jcmd[64]; scpy(jcmd, "JOIN ", 64); scat(jcmd, irc_channel, 64);
                irc_send_line(jcmd);
                irc_list_mode = 0;
                redraw = 1;
            }
            continue;
        }
        if (k == 27) {
            if (connected) { irc_send_line("QUIT :MySpectrum68"); net_exec(5); }
            TEXT_MODE = saved_tmode;
            fmode = saved_fmode;
            return;
        } else if (in_len == 0 && (k == 's' || k == 'S')) {
            if (connected) { irc_send_line("QUIT :Switch"); net_exec(5); connected = 0; }
            if (irc_select_server_modal()) { auto_conn = 1; chat_cnt = 0; }
            redraw = 1;
        } else if (connected && in_len == 0 && (k == 'l' || k == 'L')) {
            irc_clist_cnt = 0; irc_list_sel = 0; irc_list_top = 0;
            irc_list_mode = 1;
            irc_send_line("LIST >2");
            redraw = 1;
        } else if (!connected && in_len == 0 && (k == 'n' || k == 'N')) {
            irc_edit_field(47, 0, irc_nick, 15); redraw = 1;
        } else if (in_len == 0 && (k == 'j' || k == 'J')) {
            irc_edit_field(43, 1, irc_channel, 24);
            if (connected) {
                irc_users = 0;
                char jcmd[64]; scpy(jcmd, "JOIN ", 64); scat(jcmd, irc_channel, 64);
                irc_send_line(jcmd);
            }
            redraw = 1;
        } else if (!connected && in_len == 0 && (k == 'c' || k == 'C')) {
            auto_conn = 1;
        } else if (k == 13 && in_len > 0) {
            input_buf[in_len] = 0;
            if (connected) {
                if (input_buf[0] == '/') {
                    if (input_buf[1]=='j' && input_buf[2]=='o' && input_buf[3]=='i' && input_buf[4]=='n' && input_buf[5]==' ') {
                        scpy(irc_channel, &input_buf[6], 24); irc_users = 0;
                        char jcmd[64]; scpy(jcmd, "JOIN ", 64); scat(jcmd, irc_channel, 64);
                        irc_send_line(jcmd);
                    } else if (input_buf[1]=='m' && input_buf[2]=='s' && input_buf[3]=='g' && input_buf[4]==' ') {
                        char *sp = &input_buf[5];
                        char tgt[24]; int ti = 0;
                        while (*sp && *sp != ' ' && ti < 23) tgt[ti++] = *sp++;
                        tgt[ti] = 0;
                        if (*sp == ' ') sp++;
                        char pm[320]; scpy(pm, "PRIVMSG ", 320); scat(pm, tgt, 320); scat(pm, " :", 320); scat(pm, sp, 320);
                        irc_send_line(pm);
                        char out[78]; scpy(out, "-> [", 78); scat(out, tgt, 78); scat(out, "] ", 78); scat(out, sp, 78);
                        add_irc(out);
                    } else if (input_buf[1]=='q' && input_buf[2]=='u' && input_buf[3]=='i' && input_buf[4]=='t') {
                        irc_send_line("QUIT :Bye"); net_exec(5); connected = 0; scpy(status_msg, "OFFLINE", 24);
                    } else {
                        irc_send_line(&input_buf[1]);
                    }
                } else {
                    char pmsg[320]; scpy(pmsg, "PRIVMSG ", 320); scat(pmsg, irc_channel, 320); scat(pmsg, " :", 320); scat(pmsg, input_buf, 320);
                    irc_send_line(pmsg);
                    char out[78]; scpy(out, "<", 78); scat(out, irc_nick, 78); scat(out, "> ", 78); scat(out, input_buf, 78);
                    add_irc(out);
                }
            } else {
                add_irc("* Не подключено! Нажмите [C] или [S].");
            }
            in_len = 0; input_buf[0] = 0;
            redraw = 1;
        } else if (k == 8 && in_len > 0) {
            input_buf[--in_len] = 0;
            redraw = 1;
        } else if (k >= 32 && k != 127 && in_len < 68) {
            input_buf[in_len++] = (char)k;
            input_buf[in_len] = 0;
            redraw = 1;
        }
    }
}
#endif
