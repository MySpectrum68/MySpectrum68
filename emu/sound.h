#ifndef SOUND_H
#define SOUND_H
#include <SDL2/SDL.h>
#include <stdint.h>

extern uint8_t ram[];
extern uint8_t io[];

typedef struct {
    uint16_t cnt[3];
    uint8_t out[3];
    uint32_t rng;
    uint16_t ncnt;
    uint8_t nout;
    uint16_t ecnt;
    uint8_t estep;
    uint8_t evol;
} AYChip;

static AYChip ay[2] = {{{0},{0},1,0,0,0,0,0}, {{0},{0},1,0,0,0,0,0}};
static uint32_t beep_phase = 0;
static uint32_t pcm_pos[8] = {0};

static const uint8_t ay_vol_tbl[16] = {
    0, 1, 2, 3, 4, 6, 8, 11, 16, 23, 32, 45, 64, 90, 128, 180
};

static inline uint16_t snd_r16(uint32_t a) { return (io[a] << 8) | io[a + 1]; }
static inline uint32_t snd_r32(uint32_t a) { return (io[a] << 24) | (io[a + 1] << 16) | (io[a + 2] << 8) | io[a + 3]; }

void snd_write_ay(int chip, uint8_t reg, uint8_t val) {
    if (chip < 0 || chip > 1 || reg > 15) return;
    io[0x710 + chip * 16 + reg] = val;
    if (reg == 13) {
        ay[chip].ecnt = 0;
        ay[chip].estep = 0;
        ay[chip].evol = (val & 4) ? 0 : 15;
    }
}

static int16_t step_ay(int c) {
    uint8_t *r = &io[0x710 + c * 16];
    for (int t = 0; t < 2; t++) {
        for (int ch = 0; ch < 3; ch++) {
            uint16_t per = r[ch * 2] | ((r[ch * 2 + 1] & 15) << 8);
            if (per == 0) per = 1;
            if (++ay[c].cnt[ch] >= per) { ay[c].cnt[ch] = 0; ay[c].out[ch] ^= 1; }
        }
        uint8_t nper = r[6] & 31; if (nper == 0) nper = 1;
        if (++ay[c].ncnt >= nper * 2) {
            ay[c].ncnt = 0;
            uint32_t bit = ((ay[c].rng ^ (ay[c].rng >> 3)) & 1);
            ay[c].rng = (ay[c].rng >> 1) | (bit << 16);
            ay[c].nout = ay[c].rng & 1;
        }
        uint16_t eper = r[11] | (r[12] << 8); if (eper == 0) eper = 1;
        if (++ay[c].ecnt >= eper * 16) {
            ay[c].ecnt = 0;
            uint8_t sh = r[13] & 15;
            if (ay[c].estep < 15) {
                ay[c].estep++;
                ay[c].evol = (sh & 4) ? ay[c].estep : (15 - ay[c].estep);
            } else if (sh & 8) {
                if (sh & 1) ay[c].evol = (sh & 2) ? 15 : 0;
                else { ay[c].estep = 0; if (sh & 2) r[13] ^= 4; ay[c].evol = (r[13] & 4) ? 0 : 15; }
            } else ay[c].evol = 0;
        }
    }
    int mix = 0; uint8_t m = r[7];
    for (int ch = 0; ch < 3; ch++) {
        int tone_on = ((m >> ch) & 1) ? 1 : ay[c].out[ch];
        int noise_on = ((m >> (ch + 3)) & 1) ? 1 : ay[c].nout;
        if (tone_on && noise_on) {
            uint8_t v = r[8 + ch];
            mix += ay_vol_tbl[(v & 16) ? ay[c].evol : (v & 15)];
        }
    }
    return (int16_t)(mix * 18);
}

void audio_cb(void *userdata, Uint8 *stream, int len) {
    (void)userdata;
    int16_t *out = (int16_t *)stream;
    int samples = len / 2;
    uint16_t bper = snd_r16(0x700);
    for (int i = 0; i < samples; i++) {
        int32_t mix = step_ay(0) + step_ay(1);
        if (bper > 0) {
            beep_phase++;
            if (beep_phase >= (uint32_t)bper * 2) beep_phase = 0;
            mix += (beep_phase < bper) ? 3500 : -3500;
        } else if (io[0x704] & 16) mix += 3500;

        for (int ch = 0; ch < 8; ch++) {
            uint32_t base = 0x800 + ch * 16;
            uint8_t ctrl = io[base + 11];
            if (!(ctrl & 1)) { pcm_pos[ch] = 0; continue; }
            uint32_t addr = snd_r32(base);
            uint32_t plen = snd_r32(base + 4);
            uint16_t step = snd_r16(base + 8);
            uint8_t vol = io[base + 10];
            uint32_t idx = pcm_pos[ch] >> 8;
            if (idx < plen && addr >= 0x100000 && addr + idx < 0x500000) {
                int8_t s = (int8_t)(ram[addr - 0x100000 + idx] - 128);
                mix += (s * vol) >> 1;
                pcm_pos[ch] += step;
            } else {
                pcm_pos[ch] = 0;
                if (!(ctrl & 2)) io[base + 11] &= ~1;
            }
        }
        if (mix > 32000) mix = 32000;
        if (mix < -32000) mix = -32000;
        out[i] = (int16_t)mix;
    }
}

void sound_init(void) {
    SDL_AudioSpec want = {0};
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 1024;
    want.callback = audio_cb;
    SDL_AudioDeviceID dev = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
    if (dev) { SDL_PauseAudioDevice(dev, 0); printf("AUDIO OK: %s\n", SDL_GetCurrentAudioDriver()); fflush(stdout); } else { printf("AUDIO ERR: %s\n", SDL_GetError()); fflush(stdout); }
}
#endif
