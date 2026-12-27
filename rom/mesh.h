#ifndef MESH_H
#define MESH_H

#include <stdint.h>
#include "video.h"
#include "data.h"
#include "bios.h"

static uint8_t mesh_rx_stream[8192];
static int mesh_rx_len = 0;
static uint32_t mesh_pkt_id = 0x10203040UL;
static uint8_t mesh_channel = 0;
static uint8_t mesh_show_hdr = 1;
static uint32_t mesh_rx_bytes = 0;

static void mesh_puts(int col, int row, const char *s, uint8_t fg, uint8_t bg) {
    for (int i = 0; s[i] && (col + i) < 80; i++)
        putc_xy((col + i) * 8, row * 16, s[i], fg, bg);
}

static void mesh_hex32(uint32_t v, char *out) {
    const char *hx = "0123456789abcdef";
    out[0] = '!';
    for (int i = 0; i < 8; i++) out[1 + i] = hx[(v >> ((7 - i) * 4)) & 0xF];
    out[9] = 0;
}

static void utf8_to_cp866(const uint8_t *src, int slen_in, char *dst, int max_out) {
    int i = 0, o = 0;
    while (i < slen_in && o < max_out - 1) {
        uint8_t c = src[i];
        if (c >= 32 && c < 127) { dst[o++] = (char)c; i++; }
        else if (c == 0xD0 && i + 1 < slen_in) {
            uint8_t c2 = src[i + 1];
            if (c2 == 0x81) dst[o++] = (char)240; // Ё
            else if (c2 >= 0x90 && c2 <= 0xBF) dst[o++] = (char)(128 + (c2 - 0x90)); // А..Я, а..п
            i += 2;
        } else if (c == 0xD1 && i + 1 < slen_in) {
            uint8_t c2 = src[i + 1];
            if (c2 == 0x91) dst[o++] = (char)241; // ё
            else if (c2 >= 0x80 && c2 <= 0x8F) dst[o++] = (char)(224 + (c2 - 0x80)); // р..я
            i += 2;
        } else if (c >= 0xC0) { i += 2; }
        else { i++; }
    }
    dst[o] = 0;
}

static int cp866_to_utf8(const char *src, uint8_t *dst, int max_out) {
    int i = 0, o = 0;
    while (src[i] && o < max_out - 2) {
        uint8_t c = (uint8_t)src[i++];
        if (c < 128) { dst[o++] = c; }
        else if (c >= 128 && c <= 175) { dst[o++] = 0xD0; dst[o++] = (uint8_t)(0x90 + (c - 128)); }
        else if (c >= 224 && c <= 239) { dst[o++] = 0xD1; dst[o++] = (uint8_t)(0x80 + (c - 224)); }
        else if (c == 240) { dst[o++] = 0xD0; dst[o++] = 0x81; }
        else if (c == 241) { dst[o++] = 0xD1; dst[o++] = 0x91; }
    }
    return o;
}

static int mesh_tcp_send_raw(const uint8_t *data, int len) {
    uint8_t *tx = (uint8_t *)0x19C000;
    for (int i = 0; i < len; i++) tx[i] = data[i];
    NET_BUF_PTR = 0x19C000;
    NET_LEN     = (uint32_t)len;
    net_exec(3);
    return (NET_STATUS == 1);
}

static void mesh_send_heartbeat(void) {
    uint8_t hb[6] = { 0x94, 0xC3, 0x00, 0x02, 0x3A, 0x00 };
    mesh_tcp_send_raw(hb, 6);
}

static void mesh_send_want_config(void) {
    uint8_t pkt[8] = { 0x94, 0xC3, 0x00, 0x04, 0x18, 0xAC, 0x9E, 0x04 };
    mesh_tcp_send_raw(pkt, 8);
}

static int mesh_send_text(const char *msg) {
    uint8_t u8[210];
    int mlen = cp866_to_utf8(msg, u8, 208);
    if (mlen <= 0 || mlen > 206) return 0;
    uint8_t data_pb[220]; int dp = 0;
    data_pb[dp++] = 0x08; data_pb[dp++] = 0x01;
    data_pb[dp++] = 0x12;
    if (mlen >= 128) { data_pb[dp++] = (mlen & 0x7F) | 0x80; data_pb[dp++] = (mlen >> 7); }
    else { data_pb[dp++] = (uint8_t)mlen; }
    for (int i = 0; i < mlen; i++) data_pb[dp++] = u8[i];

    uint8_t mp_pb[256]; int mp = 0;
    mp_pb[mp++] = 0x15; mp_pb[mp++] = 0xFF; mp_pb[mp++] = 0xFF; mp_pb[mp++] = 0xFF; mp_pb[mp++] = 0xFF;
    mp_pb[mp++] = 0x22;
    if (dp >= 128) { mp_pb[mp++] = (dp & 0x7F) | 0x80; mp_pb[mp++] = (dp >> 7); }
    else { mp_pb[mp++] = (uint8_t)dp; }
    for (int i = 0; i < dp; i++) mp_pb[mp++] = data_pb[i];
    mesh_pkt_id++;
    mp_pb[mp++] = 0x35;
    mp_pb[mp++] = (uint8_t)(mesh_pkt_id & 0xFF);
    mp_pb[mp++] = (uint8_t)((mesh_pkt_id >> 8) & 0xFF);
    mp_pb[mp++] = (uint8_t)((mesh_pkt_id >> 16) & 0xFF);
    mp_pb[mp++] = (uint8_t)((mesh_pkt_id >> 24) & 0xFF);
    if (mesh_channel > 0) { mp_pb[mp++] = 0x48; mp_pb[mp++] = mesh_channel; }
    mp_pb[mp++] = 0x50; mp_pb[mp++] = 0x07;
    mp_pb[mp++] = 0x58; mp_pb[mp++] = 0x01;

    uint8_t full[284]; int fp = 0;
    full[0] = 0x94; full[1] = 0xC3;
    full[4 + fp++] = 0x0A;
    if (mp >= 128) { full[4 + fp++] = (mp & 0x7F) | 0x80; full[4 + fp++] = (mp >> 7); }
    else { full[4 + fp++] = (uint8_t)mp; }
    for (int i = 0; i < mp; i++) full[4 + fp++] = mp_pb[i];
    full[2] = (uint8_t)(fp >> 8); full[3] = (uint8_t)(fp & 0xFF);
    return mesh_tcp_send_raw(full, 4 + fp);
}

static uint32_t pb_read_varint(const uint8_t *b, int len, int *pos) {
    uint32_t res = 0;
    int shift = 0;
    while (*pos >= 0 && *pos < len && shift < 32) {
        uint8_t byte = b[(*pos)++];
        res |= ((uint32_t)(byte & 0x7F)) << shift;
        if (!(byte & 0x80)) break;
        shift += 7;
    }
    return res;
}

/* Read a length-delimited field size and clamp it to the bytes left in the
 * enclosing buffer.  This also protects pos from signed overflow when a
 * malformed varint encodes a value above INT_MAX. */
static int pb_read_len(const uint8_t *b, int len, int *pos) {
    uint32_t l = pb_read_varint(b, len, pos);
    if (*pos < 0) { *pos = len; return 0; }
    if (*pos >= len) return 0;
    uint32_t rem = (uint32_t)(len - *pos);
    return (int)((l > rem) ? rem : l);
}

static void pb_skip_field(const uint8_t *b, int len, int *pos, int wire) {
    if (wire == 0) pb_read_varint(b, len, pos);
    else if (wire == 1) *pos = (*pos > len - 8) ? len : (*pos + 8);
    else if (wire == 2) *pos += pb_read_len(b, len, pos);
    else if (wire == 5) *pos = (*pos > len - 4) ? len : (*pos + 4);
}

typedef struct {
    int type;
    uint32_t from_id;
    uint32_t to_id;
    uint32_t portnum;
    uint8_t  channel;
    char     text[64];
} MeshRxInfo;

static void mesh_parse_from_radio(const uint8_t *buf, int len, MeshRxInfo *info) {
    int pos = 0;
    info->type = 0; info->from_id = 0; info->to_id = 0;
    info->portnum = 0; info->channel = 0; info->text[0] = 0;
    while (pos >= 0 && pos < len) {
        uint32_t tag = pb_read_varint(buf, len, &pos);
        int field = tag >> 3, wire = tag & 7;
        if (field == 2 && wire == 2) {
            info->type = 2;
            int plen = pb_read_len(buf, len, &pos);
            int pend = pos + plen; if (pend > len) pend = len;
            while (pos < pend) {
                uint32_t mtag = pb_read_varint(buf, pend, &pos);
                int mf = mtag >> 3, mw = mtag & 7;
                if (mf == 1 && mw == 5 && pos + 4 <= pend) {
                    info->from_id = (uint32_t)buf[pos] | ((uint32_t)buf[pos+1]<<8) | ((uint32_t)buf[pos+2]<<16) | ((uint32_t)buf[pos+3]<<24);
                    pos += 4;
                } else if (mf == 2 && mw == 5 && pos + 4 <= pend) {
                    info->to_id = (uint32_t)buf[pos] | ((uint32_t)buf[pos+1]<<8) | ((uint32_t)buf[pos+2]<<16) | ((uint32_t)buf[pos+3]<<24);
                    pos += 4;
                } else if (mf == 9 && mw == 0) info->channel = (uint8_t)pb_read_varint(buf, pend, &pos);
                else if (mf == 4 && mw == 2) {
                    int dlen = pb_read_len(buf, pend, &pos);
                    int dend = pos + dlen; if (dend > pend) dend = pend;
                    while (pos < dend) {
                        uint32_t dtag = pb_read_varint(buf, dend, &pos);
                        int df = dtag >> 3, dw = dtag & 7;
                        if (df == 1 && dw == 0) info->portnum = pb_read_varint(buf, dend, &pos);
                        else if (df == 2 && dw == 2) {
                            int tlen = pb_read_len(buf, dend, &pos);
                            if (info->portnum == 1 && tlen > 0 && pos + tlen <= dend) {
                                utf8_to_cp866(&buf[pos], tlen, info->text, 64);
                            } else if (info->portnum == 5 && tlen >= 2 && pos + tlen <= dend) {
                                // Routing.error_reason (field 3 = 0x18): 0 = NONE (ACK OK!)
                                int rpos = pos, rend = pos + tlen;
                                uint32_t err = 0;
                                while (rpos < rend) {
                                    uint32_t rtag = pb_read_varint(buf, rend, &rpos);
                                    if ((rtag >> 3) == 3 && (rtag & 7) == 0) err = pb_read_varint(buf, rend, &rpos);
                                    else pb_skip_field(buf, rend, &rpos, rtag & 7);
                                }
                                scpy(info->text, (err == 0) ? "[ACK: Delivered / TX OK]" : "[ACK: No response / Max Retransmit]", 64);
                            }
                            pos += tlen;
                        } else pb_skip_field(buf, dend, &pos, dw);
                    }
                    pos = dend;
                } else pb_skip_field(buf, pend, &pos, mw);
            }
            pos = pend;
        } else if (field == 3 && wire == 2) {
            info->type = 3;
            int mlen = pb_read_len(buf, len, &pos);
            int mend = pos + mlen; if (mend > len) mend = len;
            while (pos < mend) {
                uint32_t mtag = pb_read_varint(buf, mend, &pos);
                int mf = mtag >> 3, mw = mtag & 7;
                if (mf == 1 && mw == 0) info->from_id = pb_read_varint(buf, mend, &pos);
                else pb_skip_field(buf, mend, &pos, mw);
            }
            pos = mend;
        } else if (field == 4 && wire == 2) {
            info->type = 4;
            int nlen = pb_read_len(buf, len, &pos);
            int nend = pos + nlen; if (nend > len) nend = len;
            while (pos < nend) {
                uint32_t ntag = pb_read_varint(buf, nend, &pos);
                int nf = ntag >> 3, nw = ntag & 7;
                if (nf == 1 && nw == 0) info->from_id = pb_read_varint(buf, nend, &pos);
                else if (nf == 2 && nw == 2) {
                    int ulen = pb_read_len(buf, nend, &pos);
                    int uend = pos + ulen; if (uend > nend) uend = nend;
                    while (pos < uend) {
                        uint32_t utag = pb_read_varint(buf, uend, &pos);
                        int uf = utag >> 3, uw = utag & 7;
                        if (uf == 2 && uw == 2) {
                            int sl = pb_read_len(buf, uend, &pos);
                            if (sl > 0 && pos + sl <= uend) utf8_to_cp866(&buf[pos], sl, info->text, 64);
                            pos += sl;
                        } else pb_skip_field(buf, uend, &pos, uw);
                    }
                    pos = uend;
                } else pb_skip_field(buf, nend, &pos, nw);
            }
            pos = nend;
        } else if (field == 10 && wire == 2) {
            info->type = 10;
            int clen = pb_read_len(buf, len, &pos);
            int cend = pos + clen; if (cend > len) cend = len;
            while (pos < cend) {
                uint32_t ctag = pb_read_varint(buf, cend, &pos);
                int cf = ctag >> 3, cw = ctag & 7;
                if (cf == 1 && cw == 0) info->channel = (uint8_t)pb_read_varint(buf, cend, &pos);
                else if (cf == 2 && cw == 2) {
                    int slen_c = pb_read_len(buf, cend, &pos);
                    int send_c = pos + slen_c; if (send_c > cend) send_c = cend;
                    while (pos < send_c) {
                        uint32_t stag = pb_read_varint(buf, send_c, &pos);
                        int sf = stag >> 3, sw = stag & 7;
                        if (sf == 3 && sw == 2) {
                            int nl = pb_read_len(buf, send_c, &pos);
                            if (nl > 0 && pos + nl <= send_c) utf8_to_cp866(&buf[pos], nl, info->text, 64);
                            pos += nl;
                        } else pb_skip_field(buf, send_c, &pos, sw);
                    }
                    pos = send_c;
                } else pb_skip_field(buf, cend, &pos, cw);
            }
            pos = cend;
        } else if (field == 7 && wire == 0) {
            info->type = 7;
            pb_read_varint(buf, len, &pos);
        } else if (field == 11 && wire == 2) {
            info->type = 11;
            int qlen = pb_read_len(buf, len, &pos);
            pos += qlen;
        } else pb_skip_field(buf, len, &pos, wire);
    }
}

static void mesh_edit_ip(void) {
    char tmp[20];
    int len = 0;
    while (len < 19 && BIOS_CFG->mesh_ip[len]) { tmp[len] = BIOS_CFG->mesh_ip[len]; len++; }
    tmp[len] = 0;
    while (1) {
        for (int i = 0; i < 20; i++) putc_xy((11 + i) * 8, 2 * 16, ' ', 15, 4);
        mesh_puts(11, 2, tmp, 15, 4);
        putc_xy((11 + len) * 8, 2 * 16, '_', 14, 4);
        uint8_t k = 0;
        while (!(k = KEY_IN)) {}
        if (k == 13 && len > 0) {
            for (int i = 0; i <= len; i++) BIOS_CFG->mesh_ip[i] = tmp[i];
            NVRAM_SAVE = 1;
            return;
        } else if (k == 27) return;
        else if (k == 8 && len > 0) tmp[--len] = 0;
        else if (((k >= '0' && k <= '9') || k == '.') && len < 15) {
            tmp[len++] = (char)k; tmp[len] = 0;
        }
    }
}

static void mesh_add_line(char chat_lines[][76], int *chat_cnt, const char *s) {
    if (*chat_cnt < 18) { scpy(chat_lines[(*chat_cnt)++], s, 76); }
    else {
        for (int i = 0; i < 17; i++) scpy(chat_lines[i], chat_lines[i + 1], 76);
        scpy(chat_lines[17], s, 76);
    }
}

void run_meshtastic(void) {
    uint16_t saved_tmode = TEXT_MODE;
    int saved_fmode = fmode, saved_ink = ink, saved_paper = paper;
    uint8_t saved_border = BORDER_COLOR;
    TEXT_MODE = 1; fmode = 1; ink = 15; paper = 0; cls();
    int connected = 0;
    char status_msg[32] = "OFFLINE";
    char chat_lines[18][76];
    int chat_cnt = 0;
    char input_buf[70];
    int in_len = 0;
    input_buf[0] = 0;
    mesh_rx_len = 0;
    mesh_rx_bytes = 0;

    #define add_chat(str_arg) mesh_add_line(chat_lines, &chat_cnt, (str_arg))

    add_chat("* Meshtastic LoRa Terminal (Heltec V3 TCP 4403)");
    add_chat("* [C] Connect  [I] IP  [Tab] Channel  [H] Headers  [Esc] Exit");

    int redraw = 1;
    uint32_t poll_div = 0, hb_div = 0;
    const char *ch_names[8] = {
        "CH0:forest   ", "CH1:void     ", "CH2:tg-bridge", "CH3:LongFast ",
        "CH4:Aux4     ", "CH5:Aux5     ", "CH6:Aux6     ", "CH7:Aux7     "
    };

    while (1) {
        if (redraw) {
            redraw = 0;
            TEXT_MODE = 1; for (int i = 80; i < 2400; i++) TEXT_RAM[i] = 0x0F20;
            BORDER_COLOR = 0;

            for (int c = 0; c < 80; c++) putc_xy(c * 8, 0, ' ', 15, 1);
            mesh_puts(2, 0, "MESHTASTIC LoRa TERMINAL  |  MySpectrum68", 14, 1);

            char ip_s[20];
            int j = 0; while (j < 19 && BIOS_CFG->mesh_ip[j]) { ip_s[j] = BIOS_CFG->mesh_ip[j]; j++; }
            ip_s[j] = 0;

            mesh_puts(2, 2, "IP:", 11, 0);
            mesh_puts(5, 2, ip_s, 15, 0);
            mesh_puts(21, 2, ch_names[mesh_channel & 7], 14, 0);
            mesh_puts(36, 2, "St:", 11, 0);
            mesh_puts(39, 2, "                    ", 15, 0);
            mesh_puts(39, 2, status_msg, connected ? 12 : 10, 0);
            if (connected) {
                char rxb[16]; int_to_buf(mesh_rx_bytes, rxb);
                mesh_puts(62, 2, "RX:", 11, 0);
                mesh_puts(65, 2, rxb, 14, 0);
            }

            putc_xy(8, 64, 201, 7, 0); putc_xy(624, 64, 187, 7, 0);
            putc_xy(8, 384, 200, 7, 0); putc_xy(624, 384, 188, 7, 0);
            for (int c = 2; c < 78; c++) { putc_xy(c * 8, 64, 205, 7, 0); putc_xy(c * 8, 384, 205, 7, 0); }
            for (int r = 5; r < 24; r++) { putc_xy(8, r * 16, 186, 7, 0); putc_xy(624, r * 16, 186, 7, 0); }

            for (int i = 0; i < chat_cnt; i++) {
                uint8_t col = (chat_lines[i][0] == '*') ? 14 : ((chat_lines[i][0] == '>') ? 13 : 15);
                int cl = 0; while (chat_lines[i][cl] && cl < 76) cl++;
                mesh_puts(2, 5 + i, chat_lines[i], col, 0);
                for (int sp = cl; sp < 76; sp++) putc_xy((2 + sp) * 8, (5 + i) * 16, ' ', 15, 0);
            }

            mesh_puts(2, 25, "MSG>", 12, 0);
            mesh_puts(7, 25, input_buf, 15, 0);
            putc_xy((7 + in_len) * 8, 25 * 16, '_', 14, 0);
            mesh_puts(2, 28, "[C] Conn [I] IP [Tab] CH 0-7 [H] Headers [R] Sync [Enter] Send [Esc] Exit", 7, 0);
        }

        if (connected && (++hb_div >= 60000)) { hb_div = 0; mesh_send_heartbeat(); }

        if (connected && (++poll_div >= 400)) {
            poll_div = 0;
            while (1) {
                NET_BUF_PTR = 0x19D000;
                NET_LEN     = 4096;
                net_exec(4);
                if (NET_STATUS == 0xFF) {
                    // Тихо переподключаемся (у ESP32 таймаут простоя TCP без heartbeat)
                    NET_HOST_PTR = 0x1A0000;
                    NET_PORT     = BIOS_CFG->mesh_port ? BIOS_CFG->mesh_port : 4403;
                    net_exec(2);
                    if (NET_STATUS != 1) {
                        connected = 0;
                        scpy(status_msg, "OFFLINE", 32);
                        add_chat("* Node closed TCP (press [C] to reconnect).");
                        redraw = 1;
                    }
                    break;
                }
                if (NET_STATUS != 1 || NET_LEN == 0) break;
                uint8_t *rx = (uint8_t *)0x19D000;
                int n = (int)NET_LEN;
                mesh_rx_bytes += (uint32_t)n;
                redraw = 1;
                for (int i = 0; i < n && mesh_rx_len < 8180; i++) mesh_rx_stream[mesh_rx_len++] = rx[i];

                while (mesh_rx_len >= 4) {
                    if (mesh_rx_stream[0] != 0x94 || mesh_rx_stream[1] != 0xC3) {
                        for (int i = 1; i < mesh_rx_len; i++) mesh_rx_stream[i - 1] = mesh_rx_stream[i];
                        mesh_rx_len--;
                        continue;
                    }
                    int flen = ((int)mesh_rx_stream[2] << 8) | mesh_rx_stream[3];
                    if (flen > 2048) { mesh_rx_len = 0; break; }
                    if (mesh_rx_len < 4 + flen) break;

                    MeshRxInfo rx_info;
                    mesh_parse_from_radio(&mesh_rx_stream[4], flen, &rx_info);
                    if (rx_info.type == 2) {
                        char from_s[12], to_s[12], ch_tag[8] = "[CH0] ";
                        ch_tag[3] = '0' + (rx_info.channel & 7);
                        mesh_hex32(rx_info.from_id, from_s);
                        mesh_hex32(rx_info.to_id, to_s);
                        const char *ptype = "DATA";
                        if (rx_info.portnum == 1) ptype = "TEXT";
                        else if (rx_info.portnum == 3) ptype = "POS";
                        else if (rx_info.portnum == 4) ptype = "NODE";
                        else if (rx_info.portnum == 5) ptype = "ROUT";
                        else if (rx_info.portnum == 67) ptype = "TELEM";

                        if (mesh_show_hdr) {
                            char hdr_line[76];
                            scpy(hdr_line, "* PKT ", 76);
                            scat(hdr_line, ch_tag, 76);
                            scat(hdr_line, from_s, 76);
                            scat(hdr_line, "->", 76);
                            scat(hdr_line, (rx_info.to_id == 0xFFFFFFFFUL) ? "ALL" : to_s, 76);
                            scat(hdr_line, " [", 76); scat(hdr_line, ptype, 76); scat(hdr_line, "]", 76);
                            add_chat(hdr_line);
                        }
                        if (rx_info.text[0]) {
                            char line[76];
                            scpy(line, ch_tag, 76);
                            scat(line, from_s, 76);
                            scat(line, ": ", 76);
                            scat(line, rx_info.text, 76);
                            add_chat(line);
                        }
                    } else if (rx_info.type == 3 && mesh_show_hdr) {
                        char mline[76], id_s[12];
                        mesh_hex32(rx_info.from_id, id_s);
                        scpy(mline, "* MY NODE ID: ", 76);
                        scat(mline, id_s, 76);
                        add_chat(mline);
                    } else if (rx_info.type == 4 && mesh_show_hdr) {
                        char nline[76], id_s[12];
                        mesh_hex32(rx_info.from_id, id_s);
                        scpy(nline, "* NODE ", 76);
                        scat(nline, id_s, 76);
                        if (rx_info.text[0]) { scat(nline, " (", 76); scat(nline, rx_info.text, 76); scat(nline, ")", 76); }
                        add_chat(nline);
                    } else if (rx_info.type == 10 && mesh_show_hdr) {
                        char cline[76], ctag[8] = "CH0: ";
                        ctag[2] = '0' + (rx_info.channel & 7);
                        scpy(cline, "* CHAN ", 76);
                        scat(cline, ctag, 76);
                        scat(cline, rx_info.text[0] ? rx_info.text : "(Default)", 76);
                        add_chat(cline);
                    } else if (rx_info.type == 7) {
                        add_chat("* Node memory dump complete.");
                    } else if (rx_info.type == 11) {
                        add_chat("* Radio TX queued (SX1262 accepted packet).");
                    }

                    int total = 4 + flen;
                    for (int i = total; i < mesh_rx_len; i++) mesh_rx_stream[i - total] = mesh_rx_stream[i];
                    mesh_rx_len -= total;
                }
            }
        }

        uint8_t k = KEY_IN;
        if (!k) continue;

        if (k == 27) {
            if (connected) { net_exec(5); }
            TEXT_MODE = saved_tmode;
            fmode = saved_fmode; ink = saved_ink; paper = saved_paper;
            BORDER_COLOR = saved_border;
            return;
        } else if (in_len == 0 && (k == 'h' || k == 'H')) {
            mesh_show_hdr = !mesh_show_hdr;
            add_chat(mesh_show_hdr ? "* Packet headers: ON" : "* Packet headers: OFF");
            redraw = 1;
        } else if (connected && in_len == 0 && (k == 'r' || k == 'R')) {
            mesh_send_want_config();
            add_chat("* Re-sent want_config_id...");
            redraw = 1;
        } else if (!connected && (k == 'i' || k == 'I')) {
            mesh_edit_ip();
            redraw = 1;
        } else if (!connected && (k == 'c' || k == 'C')) {
            mesh_puts(39, 2, "CONNECTING...", 14, 0);
            char *hbuf = (char *)0x1A0000;
            int j = 0; while (j < 19 && BIOS_CFG->mesh_ip[j]) { hbuf[j] = BIOS_CFG->mesh_ip[j]; j++; }
            hbuf[j] = 0;
            NET_HOST_PTR = 0x1A0000;
            NET_PORT     = BIOS_CFG->mesh_port ? BIOS_CFG->mesh_port : 4403;
            net_exec(2);
            if (NET_STATUS == 1) {
                connected = 1;
                mesh_rx_len = 0;
                mesh_rx_bytes = 0;
                scpy(status_msg, "ONLINE", 32);
                for (volatile uint32_t w = 0; w < 50000; w++) {}
                mesh_send_want_config();
                add_chat("* Connected! Dumping node memory & LoRa stream...");
            } else {
                scpy(status_msg, "FAILED", 32);
                add_chat("* Connection failed. Check IP [I].");
            }
            redraw = 1;
        } else if (k == 9) {
            mesh_channel = (mesh_channel + 1) & 7;
            redraw = 1;
        } else if (k == 13 && in_len > 0) {
            input_buf[in_len] = 0;
            if (connected) {
                if (mesh_send_text(input_buf)) {
                    char line[76], me_tag[16] = "> [CH0] Me: ";
                    me_tag[5] = '0' + (mesh_channel & 7);
                    scpy(line, me_tag, 76);
                    scat(line, input_buf, 76);
                    add_chat(line);
                } else {
                    add_chat("* Send error!");
                }
            } else {
                add_chat("* Not connected! Press [C] first.");
            }
            in_len = 0; input_buf[0] = 0;
            redraw = 1;
        } else if (k == 8 && in_len > 0) {
            input_buf[--in_len] = 0;
            redraw = 1;
        } else if (((k >= 32 && k < 127) || (k >= 128 && k <= 175) || (k >= 224 && k <= 241)) && in_len < 65) {
            input_buf[in_len++] = (char)k;
            input_buf[in_len] = 0;
            redraw = 1;
        }
    }
}

#endif
