#include "altdos_sdk.h"

#define SLOTS 30
#define NOTES 12

/* Периоды для каналов A и B (1-я и 2-я октавы: C4..G5) */
static const uint16_t scale_per[NOTES] = {
    214, 190, 169, 160, 142, 127, 113, 107,  95,  85,  80,  71
};
/* Периоды для канала C (Бас — на 2 октавы ниже: C2..G3) */
static const uint16_t bass_per[NOTES] = {
     854,  761,  678,  640,  570,  508, 452, 427, 380, 339, 320, 285
};

static const char *solfege[NOTES] = {
    "DO", "RE", "MI", "FA", "SOL", "LA", "SI", "DO2", "RE2", "MI2", "FA2", "SOL2"
};

static const char *ts_names[4] = { "2/4", "3/4", "4/4", "6/8" };
static const uint8_t ts_bar_eighths[4] = { 4, 6, 8, 6 };
static const uint8_t ts_px_per_eighth[4] = { 24, 18, 16, 18 };
static int cur_ts = 2; /* По умолчанию 4/4 */
static const uint8_t dur_frames[4] = { 72, 36, 18, 9 };
static const char *dur_names[4] = { "1", "1/2", "1/4", "1/8" };

typedef struct {
    int8_t note[3]; /* Каналы 0=A (Мелодия), 1=B (Подголосок), 2=C (Бас); -1 = пауза */
    uint8_t dur;    /* Длительность шага: 0..3 */
    uint8_t dot;    /* Точка (x1.5) */
} PolyStep;

static PolyStep sheet[SLOTS];

static int event_eighths(PolyStep ev) {
    static const int e_base[4] = { 8, 4, 2, 1 };
    int b = e_base[ev.dur & 3];
    return ev.dot ? (b + b / 2) : b;
}
static int event_frames(PolyStep ev) {
    int base = dur_frames[ev.dur & 3];
    return ev.dot ? (base + base / 2) : base;
}

static int demo_idx = 0;

typedef struct {
    const char *title;
    int ts; /* 0="2/4", 1="3/4", 2="4/4", 3="6/8" */
    int8_t a[30];
    int8_t b[30];
    int8_t c[30];
    uint8_t d[30];
    uint8_t p[30];
} DemoSong;

static const DemoSong demos[6] = {
    {
        "DEMO 1/6 [4/4]: BEETHOVEN - ODE TO JOY", 2,
        { 2, 2, 3, 4,  4, 3, 2, 1,  0, 0, 1, 2,  2, 1, 1,   2, 2, 3, 4,  4, 3, 2, 1,  0, 0, 1, 2,  1, 0, 0 },
        { 0, 0, 1, 2,  2, 1, 0,-1, -1,-1,-1, 0,  0,-1,-1,   0, 0, 1, 2,  2, 1, 0,-1, -1,-1,-1, 0, -1,-1,-1 },
        { 0,-1, 4,-1,  0,-1, 4,-1,  0,-1, 4,-1,  4,-1, 4,   0,-1, 4,-1,  0,-1, 4,-1,  0,-1, 4,-1,  4,-1, 0 },
        { 2, 2, 2, 2,  2, 2, 2, 2,  2, 2, 2, 2,  2, 3, 1,   2, 2, 2, 2,  2, 2, 2, 2,  2, 2, 2, 2,  2, 3, 1 },
        { 0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0,  1, 0, 0,   0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0,  1, 0, 0 }
    },
    {
        "DEMO 2/6 [3/4]: STRAUSS - BLUE DANUBE WALTZ", 1,
        { 0, 2, 4,  4, 7, 7,  7, 5, 5,  4, 4, 2,  0, 2, 4,   4, 7, 7,  7, 5, 5,  4, 2, 0,  1, 3, 5,  4, 2, 0 },
        {-1, 0, 2, -1, 2, 4, -1, 2, 4, -1, 0, 2, -1, 0, 2,  -1, 2, 4, -1, 2, 4, -1, 0, 2, -1, 1, 3, -1, 0, 0 },
        { 0,-1,-1,  0,-1,-1,  4,-1,-1,  0,-1,-1,  0,-1,-1,   0,-1,-1,  4,-1,-1,  0,-1,-1,  4,-1,-1,  0,-1,-1 },
        { 2, 2, 2,  2, 2, 2,  2, 2, 2,  2, 2, 2,  2, 2, 2,   2, 2, 2,  2, 2, 2,  2, 2, 2,  2, 2, 2,  2, 2, 2 },
        { 0, 0, 0,  0, 0, 0,  0, 0, 0,  0, 0, 0,  0, 0, 0,   0, 0, 0,  0, 0, 0,  0, 0, 0,  0, 0, 0,  0, 0, 0 }
    },
    {
        "DEMO 3/6 [2/4]: KALINKA - RUSSIAN FOLK DANCE", 0,
        { 4, 3, 1, 2, 3, 1,  4, 3, 1, 2, 3, 1,  4, 5, 4, 3,  2, 1, 0, -1,  4, 3, 1, 2, 3, 1,  4, 5, 4, 0 },
        { 2, 1,-1, 0, 1,-1,  2, 1,-1, 0, 1,-1,  2, 3, 2, 1,  0,-1,-1, -1,  2, 1,-1, 0, 1,-1,  2, 3, 2,-1 },
        { 0,-1, 4,-1,-1,-1,  0,-1, 4,-1,-1,-1,  0,-1, 4,-1,  4,-1, 0, -1,  0,-1, 4,-1,-1,-1,  0,-1, 4, 0 },
        { 2, 3, 3, 3, 3, 2,  2, 3, 3, 3, 3, 2,  3, 3, 3, 3,  3, 3, 2,  2,  2, 3, 3, 3, 3, 2,  3, 3, 2, 2 },
        { 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0,  0,  0, 0, 0, 0, 0, 0,  0, 0, 0, 0 }
    },
    {
        "DEMO 4/6 [6/8]: GREENSLEEVES BALLAD", 3,
        { 0, 2, 3, 4, 5, 4,  3, 1, -1, 0, 1, 2,  0, 0, -1, 0, 1, -1,  0, 2, 3, 4, 5, 4,  3, 1, -1, 0, 1, 0 },
        {-1, 0, 1, 2, 3, 2,  1,-1, -1,-1,-1, 0, -1,-1, -1,-1,-1, -1, -1, 0, 1, 2, 3, 2,  1,-1, -1,-1,-1,-1 },
        { 0,-1,-1, 0,-1,-1,  4,-1, -1, 4,-1,-1,  0,-1, -1, 4,-1, -1,  0,-1,-1, 0,-1,-1,  4,-1, -1, 4,-1, 0 },
        { 2, 2, 3, 2, 3, 2,  2, 3,  2, 2, 3, 2,  2, 3,  2, 2, 3,  2,  2, 2, 3, 2, 3, 2,  2, 3,  2, 2, 3, 2 },
        { 0, 0, 0, 1, 0, 0,  0, 0,  0, 0, 0, 0,  1, 0,  0, 0, 0,  0,  0, 0, 0, 1, 0, 0,  0, 0,  0, 0, 0, 1 }
    },
    {
        "DEMO 5/6 [3/4]: V LESU RODILAS YOLOCHKA", 1,
        { 4, 9, 9,  7, 9, 5,  4, 4, 4,  5, 7, 5,  4, 9, 9,   7, 9, 5,  4, 4, 4,  5, 7, 5,  5, 2, 2,  7, 5, 4 },
        { 2, 5, 5,  4, 5, 2,  2, 2, 2,  2, 4, 2,  2, 5, 5,   4, 5, 2,  2, 2, 2,  2, 4, 2,  2, 0, 0,  4, 2, 0 },
        { 0,-1,-1,  4,-1,-1,  0,-1,-1,  4,-1,-1,  0,-1,-1,   4,-1,-1,  0,-1,-1,  4,-1,-1,  1,-1,-1,  4,-1, 0 },
        { 2, 2, 2,  2, 2, 2,  2, 2, 2,  2, 2, 2,  2, 2, 2,   2, 2, 2,  2, 2, 2,  2, 2, 2,  2, 2, 2,  2, 2, 2 },
        { 0, 0, 0,  0, 0, 0,  0, 0, 0,  0, 0, 0,  0, 0, 0,   0, 0, 0,  0, 0, 0,  0, 0, 0,  0, 0, 0,  0, 0, 0 }
    },
    {
        "DEMO 6/6 [4/4]: MOZART - SYMPHONY NO.40 THEME", 2,
        { 3, 2, 2, 3, 2, 2,  3, 2, 2, 7, -1, 7, 5, 4, 4,  3, 2, 2, 1, 0, 0,  1, 0, 0, 5, -1, 5, 4, 2, 0 },
        { 1, 0, 0, 1, 0, 0,  1, 0, 0, 4, -1, 4, 2, 2, 2,  1, 0, 0,-1,-1,-1, -1,-1,-1, 2, -1, 2, 1, 0,-1 },
        { 0,-1,-1, 0,-1,-1,  0,-1,-1, 0, -1, 4,-1, 0,-1,  4,-1,-1, 4,-1,-1,  4,-1,-1, 4, -1, 4,-1, 4, 0 },
        { 3, 3, 2, 3, 3, 2,  3, 3, 2, 2,  2, 3, 3, 2, 2,  3, 3, 2, 3, 3, 2,  3, 3, 2, 2,  2, 3, 3, 2, 2 },
        { 0, 0, 0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0, 0 }
    }
};

static const char *load_demo_song(int idx) {
    const DemoSong *ds = &demos[idx % 6];
    cur_ts = ds->ts;
    for (int i = 0; i < SLOTS; i++) {
        sheet[i].note[0] = ds->a[i];
        sheet[i].note[1] = ds->b[i];
        sheet[i].note[2] = ds->c[i];
        sheet[i].dur = ds->d[i];
        sheet[i].dot = ds->p[i];
    }
    return ds->title;
}

static int note_y_staff(int idx, int row2) {
    return (332 - idx * 12 - 180) / 2 + 150 + (row2 ? 152 : 0);
}

static void draw_treble_clef(int x, int y_g4) {
    dos_rect(x - 10, y_g4 - 14, 22, 26, COL_BRIGHT_YELLOW);
    dos_rect(x - 6,  y_g4 - 10, 14, 18, COL_BRIGHT_YELLOW);
    dos_fill_rect(x, y_g4 - 58, 3, 98, COL_BRIGHT_YELLOW);
    dos_rect(x, y_g4 - 58, 10, 22, COL_BRIGHT_YELLOW);
    dos_fill_rect(x - 8, y_g4 + 36, 10, 5, COL_BRIGHT_YELLOW);
}

static void draw_note_head(int x, int y, int idx, uint8_t dur, uint8_t dot, uint8_t col, int show_dur) {
    if (idx == 0) dos_fill_rect(x - 12, y, 25, 1, COL_BRIGHT_WHITE);
    dos_fill_rect(x - 6, y - 4, 13, 9, col);
    dos_fill_rect(x - 8, y - 2, 17, 5, col);
    if (dur == 0 || dur == 1) dos_fill_rect(x - 4, y - 2, 9, 5, COL_BLUE);

    if (dur >= 1) {
        if (idx < 6) {
            dos_fill_rect(x + 5, y - 28, 2, 28, col);
            if (dur == 3) { dos_fill_rect(x + 7, y - 28, 5, 3, col); dos_fill_rect(x + 9, y - 25, 4, 5, col); }
        } else {
            dos_fill_rect(x - 7, y, 2, 28, col);
            if (dur == 3) { dos_fill_rect(x - 5, y + 25, 5, 3, col); dos_fill_rect(x - 3, y + 20, 4, 5, col); }
        }
    }
    if (dot) {
        int dy = ((idx & 1) == 0) ? -3 : 0;
        dos_fill_rect(x + 10, y - 1 + dy, 3, 3, COL_BRIGHT_YELLOW);
    }
    if (show_dur) {
        char dtxt[8]; const char *dn = dur_names[dur & 3];
        int p = 0; while (dn[p]) { dtxt[p] = dn[p]; p++; }
        if (dot) dtxt[p++] = '.';
        dtxt[p] = 0;
        dos_puts(x - 10, y + 10, dtxt, dot ? COL_BRIGHT_YELLOW : COL_BRIGHT_CYAN, 255, 1);
    }
}

static void draw_btn(int x, int y, int w, int h, const char *label, uint8_t bg, uint8_t fg) {
    dos_fill_rect(x, y, w, h, bg);
    dos_rect(x, y, w, h, COL_BRIGHT_WHITE);
    int len = 0; while (label[len]) len++;
    dos_puts(x + (w - len * 8) / 2, y + (h - 8) / 2, label, fg, 255, 1);
}
static void redraw_all(int cur_slot, int cur_ch, int cur_dur, int cur_dot, int playing, const char *status) {
    dos_cls(COL_BLACK);
    dos_fill_rect(0, 0, 640, 26, COL_CYAN);
    dos_puts(12, 5, "ALT-DOS 68 :: NOTY.BIN (3-CH POLYPHONY + BASS)", COL_BLACK, 255, 2);

    draw_btn(10,  32, 56, 24, playing ? "STOP" : "PLAY", playing ? COL_BRIGHT_RED : COL_BRIGHT_GREEN, COL_BLACK);
    draw_btn(70,  32, 44, 24, "DEMO", COL_BLUE, COL_BRIGHT_WHITE);
    draw_btn(118, 32, 38, 24, "CLR",  COL_BLUE, COL_BRIGHT_WHITE);
    draw_btn(160, 32, 44, 24, "SAVE", COL_BLUE, COL_BRIGHT_WHITE);
    draw_btn(208, 32, 44, 24, "LOAD", COL_BLUE, COL_BRIGHT_WHITE);

    /* Выбор редактируемого голоса: [CH A] (Мелодия), [CH B] (2-й голос), [BASS] (Бас) */
    draw_btn(260, 32, 48, 24, "CH A", (cur_ch == 0) ? COL_BRIGHT_YELLOW : COL_BLUE, (cur_ch == 0) ? COL_BLACK : COL_BRIGHT_WHITE);
    draw_btn(312, 32, 48, 24, "CH B", (cur_ch == 1) ? COL_BRIGHT_CYAN   : COL_BLUE, (cur_ch == 1) ? COL_BLACK : COL_BRIGHT_WHITE);
    draw_btn(364, 32, 48, 24, "BASS", (cur_ch == 2) ? COL_BRIGHT_GREEN  : COL_BLUE, (cur_ch == 2) ? COL_BLACK : COL_BRIGHT_WHITE);

    /* Длительности [1] [1/2] [1/4] [1/8] + точка [.] */
    for (int d = 0; d < 4; d++) {
        int bx = 420 + d * 34;
        draw_btn(bx, 32, 32, 24, dur_names[d], (d == cur_dur) ? COL_BRIGHT_YELLOW : COL_BLUE, (d == cur_dur) ? COL_BLACK : COL_BRIGHT_WHITE);
    }
    draw_btn(556, 32, 22, 24, ".", cur_dot ? COL_BRIGHT_YELLOW : COL_BLUE, cur_dot ? COL_BLACK : COL_BRIGHT_WHITE);
    draw_btn(580, 32, 32, 24, ts_names[cur_ts], COL_MAGENTA, COL_BRIGHT_WHITE);
    draw_btn(614, 32, 22, 24, "X", COL_RED, COL_BRIGHT_WHITE);

    dos_puts(14, 62, status, COL_BRIGHT_YELLOW, 255, 1);
    dos_puts(14, 76, "LMB Staff: Place Note in Active Voice (A/B/BASS) | RMB: Erase | Keys A/B/C: Voice | SPACE: Play", COL_BRIGHT_CYAN, 255, 1);

    dos_fill_rect(14, 92, 612, 348, COL_BLUE);
    dos_rect(14, 92, 612, 348, COL_BRIGHT_WHITE);

    /* 2 нотных стана по 15 тактовых долей */
    for (int st = 0; st < 2; st++) {
        int yo = st * 165;
        for (int line = 2; line <= 10; line += 2) {
            int ly = note_y_staff(line, st) - 18;
            dos_fill_rect(24, ly, 592, 1, COL_BRIGHT_WHITE);
        }
        draw_treble_clef(44, note_y_staff(4, st) - 18);
        int top_y = note_y_staff(10, st) - 18;
        char num_c[2] = { ts_names[cur_ts][0], 0 };
        char den_c[2] = { ts_names[cur_ts][2], 0 };
        dos_puts(66, top_y + 1,  num_c, COL_BRIGHT_YELLOW, 255, 2);
        dos_puts(66, top_y + 19, den_c, COL_BRIGHT_YELLOW, 255, 2);
    }

    static const uint8_t v_cols[3] = { COL_BRIGHT_WHITE, COL_BRIGHT_CYAN, COL_BRIGHT_GREEN };

    int bar_len = ts_bar_eighths[cur_ts];
    int px_e = ts_px_per_eighth[cur_ts];
    int half_e = bar_len * 4; /* 4 такта в верхней строке, остальные в нижней */
    int acc_e = 0;
    for (int s = 0; s < SLOTS; s++) {
        int ev_e = event_eighths(sheet[s]);
        int row2 = (acc_e >= half_e);
        int local_e = row2 ? (acc_e - half_e) : acc_e;
        int w_px = ev_e * px_e;
        int sx = 90 + local_e * px_e + w_px / 2;
        int yo = row2 ? 165 : 0;

        if (local_e > 0 && (local_e % bar_len) == 0) {
            int bar_x = 90 + local_e * px_e;
            dos_fill_rect(bar_x, note_y_staff(10, row2) - 18, 2, note_y_staff(2, row2) - note_y_staff(10, row2) + 2, COL_BRIGHT_CYAN);
        }

        if (s == cur_slot) {
            dos_fill_rect(90 + local_e * px_e + 1, 98 + yo, w_px - 2, 152, playing ? COL_GREEN : 8);
        }

        for (int v = 2; v >= 0; v--) {
            int8_t n = sheet[s].note[v];
            if (n >= 0 && n < NOTES) {
                int ny = note_y_staff(n, row2) - 18 + (v == 2 ? 18 : 0);
                uint8_t c = (s == cur_slot && v == cur_ch) ? COL_BRIGHT_YELLOW : v_cols[v];
                draw_note_head(sx, ny, n, sheet[s].dur, sheet[s].dot, c, (v == 0));
            }
        }
        acc_e += ev_e;
    }

    dos_puts(14, 448, "Colors: WHITE = Melody (CH A) | CYAN = Harmony (CH B) | GREEN = Bass (CH C) | File: MELODY.NOT", COL_WHITE, 255, 1);
}

void dos_main(void) {
    DOS_BORDER = COL_BLUE;
    dos_mouse_init();
    const char *init_title = load_demo_song(0);

    int cur_slot = 0, cur_ch = 0, cur_dur = 2, cur_dot = 0, playing = 0, tick = 0, dirty = 1;
    uint8_t prev_mb = 0;
    const char *status = init_title;

    for (;;) {
        dos_vsync();

        if (playing) {
            int hold = event_frames(sheet[cur_slot]);
            if (tick == 0) {
                /* Одновременный запуск всех 3 каналов AY-3-8910! */
                int8_t na = sheet[cur_slot].note[0];
                int8_t nb = sheet[cur_slot].note[1];
                int8_t nc = sheet[cur_slot].note[2];
                if (na >= 0 && na < NOTES) dos_ay_tone(1, 0, scale_per[na], 14); else dos_ay_tone(1, 0, 0, 0);
                if (nb >= 0 && nb < NOTES) dos_ay_tone(1, 1, scale_per[nb], 11); else dos_ay_tone(1, 1, 0, 0);
                if (nc >= 0 && nc < NOTES) dos_ay_tone(1, 2, bass_per[nc],  14); else dos_ay_tone(1, 2, 0, 0);
                dirty = 1;
            } else if (tick == hold - 3 && hold > 6) {
                dos_ay_tone(1, 0, 0, 0);
                dos_ay_tone(1, 1, 0, 0);
            }
            if (++tick >= hold) {
                tick = 0;
                cur_slot = (cur_slot + 1) % SLOTS;
                dirty = 1;
            }
        }

        int mx = (int)DOS_MOUSE_X, my = (int)DOS_MOUSE_Y;
        uint8_t mb = DOS_MOUSE_BTN;
        uint8_t click = mb & ~prev_mb;
        prev_mb = mb;

        if (click & 1) {
            if (my >= 32 && my <= 56) {
                if (mx >= 10 && mx <= 66) {
                    playing = !playing; tick = 0;
                    if (!playing) { dos_ay_stop(); status = "STOPPED"; } else status = "PLAYING 3-VOICE SYMPHONY...";
                    dirty = 1;
                } else if (mx >= 70 && mx <= 114) { demo_idx = (demo_idx + 1) % 6; status = load_demo_song(demo_idx); cur_slot = 0; tick = 0; dirty = 1; } else if (mx >= 118 && mx <= 156) {
                    for (int i = 0; i < SLOTS; i++) { sheet[i].note[0]=sheet[i].note[1]=sheet[i].note[2]=-1; sheet[i].dur=2; sheet[i].dot=0; }
                    dos_ay_stop(); status = "ALL 3 CHANNELS CLEARED"; dirty = 1;
                } else if (mx >= 160 && mx <= 204) {
                    dos_file_save("MELODY.NOT", sheet, sizeof(sheet)); status = "SAVED POLYPHONIC MELODY.NOT!"; dirty = 1;
                } else if (mx >= 208 && mx <= 252) {
                    uint32_t sz = dos_file_load("MELODY.NOT", sheet, sizeof(sheet));
                    status = (sz == sizeof(sheet)) ? "LOADED MELODY.NOT!" : "MELODY.NOT NOT FOUND"; dirty = 1;
                } else if (mx >= 260 && mx <= 308) { cur_ch = 0; status = "EDIT VOICE: CH A (MELODY)"; dirty = 1; }
                else if (mx >= 312 && mx <= 360)   { cur_ch = 1; status = "EDIT VOICE: CH B (HARMONY)"; dirty = 1; }
                else if (mx >= 364 && mx <= 412)   { cur_ch = 2; status = "EDIT VOICE: CH C (BASS)"; dirty = 1; }
                else if (mx >= 420 && mx < 420 + 4 * 34) {
                    cur_dur = (mx - 420) / 34; sheet[cur_slot].dur = (uint8_t)cur_dur; dirty = 1;
                } else if (mx >= 556 && mx <= 578) {
                    cur_dot = !cur_dot; sheet[cur_slot].dot = (uint8_t)cur_dot; dirty = 1;
                } else if (mx >= 580 && mx <= 612) {
                    cur_ts = (cur_ts + 1) & 3; status = ts_names[cur_ts]; dirty = 1;
                } else if (mx >= 614 && mx <= 636) break;
            }
            else if (mx >= 86 && mx < 606 && my >= 96 && my <= 430) {
                int row2 = (my >= 258) ? 1 : 0;
                int slot = -1, ae = 0, bl = ts_bar_eighths[cur_ts], pe = ts_px_per_eighth[cur_ts], he = bl * 4;
                for (int i = 0; i < SLOTS; i++) {
                    int ee = event_eighths(sheet[i]);
                    int r2 = (ae >= he);
                    int le = r2 ? (ae - he) : ae;
                    int x0 = 90 + le * pe, x1 = x0 + ee * pe;
                    if (r2 == row2 && mx >= x0 && mx < x1) { slot = i; break; }
                    ae += ee;
                }
                if (slot < 0) slot = row2 ? 15 : 0;
                int local_y = my - row2 * 165 - (cur_ch == 2 ? 18 : 0);
                int note = 11 - (local_y - 126) / 6;
                if (note < 0) note = 0;
                if (note >= NOTES) note = NOTES - 1;
                sheet[slot].note[cur_ch] = (int8_t)note;
                sheet[slot].dur = (uint8_t)cur_dur;
                sheet[slot].dot = (uint8_t)cur_dot;
                cur_slot = slot;
                uint16_t per = (cur_ch == 2) ? bass_per[note] : scale_per[note];
                dos_ay_tone(1, cur_ch, per, 14);
                for (int d = 0; d < 10; d++) dos_vsync();
                if (!playing) dos_ay_stop();
                status = solfege[note]; dirty = 1;
            }
        }
        if ((click & 2) && mx >= 86 && mx < 606 && my >= 96 && my <= 430) {
            int row2 = (my >= 258) ? 1 : 0;
            int slot = -1, ae = 0, bl = ts_bar_eighths[cur_ts], pe = ts_px_per_eighth[cur_ts], he = bl * 4;
            for (int i = 0; i < SLOTS; i++) {
                int ee = event_eighths(sheet[i]);
                int r2 = (ae >= he);
                int le = r2 ? (ae - he) : ae;
                int x0 = 90 + le * pe, x1 = x0 + ee * pe;
                if (r2 == row2 && mx >= x0 && mx < x1) { slot = i; break; }
                ae += ee;
            }
            if (slot >= 0) {
            sheet[slot].note[cur_ch] = -1;
            cur_slot = slot;
            dos_ay_stop(); status = "NOTE ERASED IN ACTIVE VOICE"; dirty = 1; }
        }

        if (dirty) { redraw_all(cur_slot, cur_ch, cur_dur, cur_dot, playing, status); dirty = 0; }

        uint8_t k = DOS_KEY;
        if (!k) continue;
        if (k == KEY_ESC) break;
        else if (k == ' ') {
            playing = !playing; tick = 0;
            if (!playing) { dos_ay_stop(); status = "STOPPED"; } else status = "PLAYING 3-VOICE SYMPHONY...";
            dirty = 1;
        }
        else if (k == 'a' || k == 'A') { cur_ch = 0; status = "EDIT VOICE: CH A (MELODY)"; dirty = 1; }
        else if (k == 'b' || k == 'B') { cur_ch = 1; status = "EDIT VOICE: CH B (HARMONY)"; dirty = 1; }
        else if (k == 'c' || k == 'C') { cur_ch = 2; status = "EDIT VOICE: CH C (BASS)"; dirty = 1; }
        else if (k >= '1' && k <= '4') { cur_dur = k - '1'; sheet[cur_slot].dur = (uint8_t)cur_dur; dirty = 1; }
        else if (k == '.' || k == ',') { cur_dot = !cur_dot; sheet[cur_slot].dot = (uint8_t)cur_dot; dirty = 1; }
        else if (k == 'd' || k == 'D') { demo_idx = (demo_idx + 1) % 6; status = load_demo_song(demo_idx); cur_slot = 0; tick = 0; dirty = 1; }
        else if (k == 't' || k == 'T') { cur_ts = (cur_ts + 1) & 3; status = ts_names[cur_ts]; dirty = 1; }
        else if (k == KEY_LEFT)  { cur_slot = (cur_slot + SLOTS - 1) % SLOTS; dirty = 1; }
        else if (k == KEY_RIGHT) { cur_slot = (cur_slot + 1) % SLOTS; dirty = 1; }
        else if (k == KEY_BACKSPACE || k == 127) { sheet[cur_slot].note[cur_ch] = -1; dirty = 1; }
    }

    dos_ay_stop();
    dos_spr_hide_all();
}
