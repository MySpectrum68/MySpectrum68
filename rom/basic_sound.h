#ifndef BASIC_SOUND_H
#define BASIC_SOUND_H
#include "basic_core.h"

const uint16_t ay_notes[12] = { 424, 400, 378, 357, 337, 318, 300, 283, 267, 252, 238, 225 };
const uint16_t beep_notes[12] = { 84, 80, 75, 71, 67, 63, 60, 56, 53, 50, 48, 45 };

uint16_t calc_div(const uint16_t *tbl, int32_t note) {
    int32_t oct = 0;
    while (note < 0) { note += 12; oct--; }
    while (note >= 12) { note -= 12; oct++; }
    uint32_t d = tbl[note];
    if (oct > 0) d >>= oct;
    else if (oct < 0) d <<= (-oct);
    return d ? (uint16_t)d : 1;
}

void zx128_play(const char *s0, const char *s1, const char *s2) {
    const char *ptr[3] = { s0, s1, s2 };
    int oct[3] = { 4, 4, 4 }, vol[3] = { 12, 12, 12 }, env_on[3] = { 0, 0, 0 }, def_len[3] = { 4, 4, 4 }, rem_frames[3] = { 0, 0, 0 }, tempo = 120;
    *(volatile uint8_t *)0xF00717 = 0x38;
    while (1) {
        if (KEY_IN == 27) break;
        int any_active = 0;
        for (int ch = 0; ch < 3; ch++) {
            if (rem_frames[ch] > 0) { rem_frames[ch]--; any_active = 1; continue; }
            const char *c = ptr[ch];
            if (!c) { *(volatile uint8_t *)(0xF00718 + ch) = 0; continue; }
            while (*c) {
                while (*c == ' ') c++;
                if (!*c) break;
                char u = up(*c);
                if (u == 'T') { c++; int t = 0; while (*c >= '0' && *c <= '9') { t = t * 10 + (*c - '0'); c++; } if (t >= 30 && t <= 300) tempo = t; }
                else if (u == 'O') { c++; if (*c >= '1' && *c <= '7') { oct[ch] = *c - '0'; c++; } }
                else if (u == '>') { c++; if (oct[ch] < 7) oct[ch]++; }
                else if (u == '<') { c++; if (oct[ch] > 1) oct[ch]--; }
                else if (u == 'V') { c++; int v = 0; while (*c >= '0' && *c <= '9') { v = v * 10 + (*c - '0'); c++; } vol[ch] = (v > 15) ? 15 : v; env_on[ch] = 0; }
                else if (u == 'U') { c++; env_on[ch] = 1; }
                else if (u == 'W') { c++; int w = 0; while (*c >= '0' && *c <= '9') { w = w * 10 + (*c - '0'); c++; } *(volatile uint8_t *)0xF0071D = (uint8_t)(w & 15); }
                else {
                    int dur = 0; while (*c >= '0' && *c <= '9') { dur = dur * 10 + (*c - '0'); c++; }
                    while (*c == ' ') c++; if (!*c) break;
                    u = up(*c); c++;
                    int semi = (u=='C')?0:(u=='D')?2:(u=='E')?4:(u=='F')?5:(u=='G')?7:(u=='A')?9:(u=='B'||u=='H')?11:(u=='&'||u=='R'||u=='P')?-2:-1;
                    if (semi == -1) continue;
                    if (semi >= 0) { if (*c=='#'||*c=='+') { semi++; c++; } else if (*c=='$'||*c=='-') { semi--; c++; } }
                    if (dur == 0 && *c >= '1' && *c <= '9') { const int map128[10] = {4,16,12,8,6,4,3,2,1,1}; dur = map128[*c - '0']; c++; }
                    if (dur == 0) dur = def_len[ch];
                    int frames = (240 * 60) / (tempo * dur);
                    if (*c == '.') { frames += (frames >> 1); c++; }
                    if (frames < 1) frames = 1;
                    if (semi >= 0) {
                        uint16_t div = calc_div(ay_notes, (oct[ch] - 4) * 12 + semi);
                        *(volatile uint8_t *)(0xF00710 + ch * 2) = (uint8_t)(div & 0xFF);
                        *(volatile uint8_t *)(0xF00711 + ch * 2) = (uint8_t)((div >> 8) & 0x0F);
                        *(volatile uint8_t *)(0xF00718 + ch) = env_on[ch] ? 0x10 : (uint8_t)vol[ch];
                    } else *(volatile uint8_t *)(0xF00718 + ch) = 0;
                    rem_frames[ch] = frames - 1; any_active = 1; break;
                }
            }
            ptr[ch] = (*c) ? c : 0;
        }
        if (!any_active) break;
        uint32_t ft = *(volatile uint16_t *)0xF0000C;
        while (*(volatile uint32_t *)0xF00008 == ft) { if (KEY_IN == 27) break; }
    }
    for (int ch = 0; ch < 3; ch++) *(volatile uint8_t *)(0xF00718 + ch) = 0;
}

void snd_stop_all(void) {
    *(volatile uint16_t *)0xF00700 = 0;
    *(volatile uint16_t *)0xF00702 = 0;
    for (int c = 0; c < 2; c++) {
        *(volatile uint8_t *)(0xF00717 + c * 16) = 0x3F;
        for (int v = 0; v < 3; v++) *(volatile uint8_t *)(0xF00718 + c * 16 + v) = 0;
    }
    for (int ch = 0; ch < 8; ch++) *(volatile uint8_t *)(0xF0080B + ch * 16) = 0;
}

static int basic_sound_stmt(void) {
    const char *start_p = p;
    if (match_kw("BEEP")) {
        int32_t dur_fp = eval_expr(); skip_sp(); if (*p == 44) p++;
        int32_t pitch = eval_expr() >> 16;
        int32_t dur = (dur_fp * 50 + 32768) >> 16;
        if (dur > 0) {
            *(volatile uint16_t *)0xF00700 = calc_div(beep_notes, pitch);
            *(volatile uint16_t *)0xF00702 = (uint16_t)dur;
            for (int32_t f = 0; f < dur; f++) { for (volatile uint32_t d = 0; d < 8500; d++) {} }
            *(volatile uint16_t *)0xF00700 = 0;
        }
    }
    else if (match_kw("SOUND")) {
        int32_t chip = (eval_expr() >> 16) & 1; skip_sp(); if (*p == 44) p++;
        int32_t reg = (eval_expr() >> 16) & 15; skip_sp(); if (*p == 44) p++;
        int32_t val = (eval_expr() >> 16) & 255;
        *(volatile uint8_t *)(0xF00710 + chip * 16 + reg) = (uint8_t)val;
    }
    else if (match_kw("PLAY")) {
        if (is_str_expr()) {
            char m0[256], m1[256], m2[256]; m0[0] = 0; m1[0] = 0; m2[0] = 0;
            eval_str(m0, 256); skip_sp(); if (*p == ',') { p++; eval_str(m1, 256); skip_sp(); } if (*p == ',') { p++; eval_str(m2, 256); skip_sp(); }
            zx128_play(m0[0] ? m0 : 0, m1[0] ? m1 : 0, m2[0] ? m2 : 0);
            return 1;
        }
        int32_t chip = (eval_expr() >> 16) & 1; skip_sp(); if (*p == 44) p++;
        int32_t ch = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        int32_t note = eval_expr() >> 16; skip_sp();
        int32_t vol = 15;
        if (*p == 44) { p++; vol = (eval_expr() >> 16) & 15; }
        if (ch >= 0 && ch <= 2) {
            uint32_t base = 0xF00710 + chip * 16;
            uint16_t div = calc_div(ay_notes, note);
            *(volatile uint8_t *)(base + ch * 2) = div & 0xFF;
            *(volatile uint8_t *)(base + ch * 2 + 1) = (div >> 8) & 15;
            uint8_t mix = *(volatile uint8_t *)(base + 7);
            if (mix == 0) mix = 0x3F;
            if (vol > 0) mix &= ~(1 << ch); else mix |= (1 << ch);
            *(volatile uint8_t *)(base + 7) = mix;
            *(volatile uint8_t *)(base + 8 + ch) = (uint8_t)vol;
        }
    }
    else if (match_kw("SAMPLE")) {
        int32_t ch = eval_expr() >> 16; skip_sp(); if (*p == 44) p++;
        uint32_t addr = (uint32_t)(eval_expr() >> 16); skip_sp(); if (*p == 44) p++;
        uint32_t len = (uint32_t)(eval_expr() >> 16); skip_sp(); if (*p == 44) p++;
        uint32_t rate = (uint32_t)(eval_expr() >> 16); skip_sp(); if (*p == 44) p++;
        int32_t vol = eval_expr() >> 16; skip_sp();
        int32_t loop = 0;
        if (*p == 44) { p++; loop = eval_expr() >> 16; }
        if (ch >= 0 && ch < 8) {
            uint32_t b = 0xF00800 + ch * 16;
            *(volatile uint8_t *)(b + 11) = 0;
            *(volatile uint32_t *)b = addr;
            *(volatile uint32_t *)(b + 4) = len;
            *(volatile uint16_t *)(b + 8) = (uint16_t)((rate * 256) / 44100);
            *(volatile uint8_t *)(b + 10) = (uint8_t)(vol & 0x7F);
            *(volatile uint8_t *)(b + 11) = loop ? 3 : 1;
        }
    }
    else if (match_kw("SMPSTOP")) {
        int32_t ch = eval_expr() >> 16;
        if (ch < 0) snd_stop_all();
        else if (ch < 8) *(volatile uint8_t *)(0xF0080B + ch * 16) = 0;
    }
    return p != start_p;
}

#endif
