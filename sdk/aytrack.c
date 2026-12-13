#include "altdos_sdk.h"

#define ROWS 32
#define CHANS 3

typedef struct {
    int8_t note;   /* -1 = пусто, -2 = OFF, 0..59 = нота (12 * октава + полутон) */
    uint8_t vol;   /* 1..15 */
} Cell;

static Cell pat[ROWS][CHANS];
static const uint16_t ay_periods[60] = {
    /* Oct 1 (C1..B1) */ 3416,3224,3043,2873,2711,2559,2415,2280,2152,2031,1917,1809,
    /* Oct 2 (C2..B2) */ 1708,1612,1522,1436,1356,1280,1208,1140,1076,1015, 958, 905,
    /* Oct 3 (C3..B3) */  854, 806, 761, 718, 678, 640, 604, 570, 538, 508, 479, 452,
    /* Oct 4 (C4..B4) */  427, 403, 380, 359, 339, 320, 302, 285, 269, 254, 240, 226,
    /* Oct 5 (C5..B5) */  214, 202, 190, 180, 169, 160, 151, 142, 134, 127, 120, 113
};

static const char *note_names[12] = {
    "C-","C#","D-","D#","E-","F-","F#","G-","G#","A-","A#","B-"
};

static void load_demo_song(void) {
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < CHANS; c++) { pat[r][c].note = -1; pat[r][c].vol = 13; }

    /* Ведущая мелодия (Канал A) */
    static const int8_t lead[32] = {
        36,-1,40,-1, 43,-1,48,-1, 47,-1,43,-1, 40,-1,-1,-1,
        38,-1,41,-1, 45,-1,50,-1, 48,-1,45,-1, 43,-1,-1,-1
    };
    /* Басовая партия (Канал B) */
    static const int8_t bass[32] = {
        12,-1,12,-1, 24,-1,12,-1, 16,-1,16,-1, 28,-1,16,-1,
        14,-1,14,-1, 26,-1,14,-1, 19,-1,19,-1, 31,-1,19,-1
    };
    /* Арпеджио / перкуссия (Канал C) */
    static const int8_t arp[32] = {
        28,31,36,31, 28,31,36,31, 28,31,36,31, 28,31,36,-2,
        29,33,38,33, 29,33,38,33, 31,35,40,35, 31,35,43,-2
    };
    for (int r = 0; r < 32; r++) {
        pat[r][0].note = lead[r]; pat[r][0].vol = 14;
        pat[r][1].note = bass[r]; pat[r][1].vol = 13;
        pat[r][2].note = arp[r];  pat[r][2].vol = 10;
    }
}

static void fmt_cell(Cell c, char out[8]) {
    if (c.note == -1) { out[0]='-'; out[1]='-'; out[2]='-'; }
    else if (c.note == -2) { out[0]='O'; out[1]='F'; out[2]='F'; }
    else {
        int n = c.note % 12, oct = (c.note / 12) + 1;
        out[0] = note_names[n][0]; out[1] = note_names[n][1]; out[2] = (char)('0' + oct);
    }
    out[3] = ' ';
    out[4] = (c.note >= 0) ? "0123456789ABCDEF"[c.vol & 15] : '.';
    out[5] = 0;
}

static int key_to_semi(uint8_t k) {
    /* Нижняя октава: Z S X D C V G B H N J M */
    const char *lo = "zsxdcvgbhnjm";
    for (int i = 0; i < 12; i++) if (k == lo[i] || k == (lo[i] - 32)) return i;
    /* Верхняя октава: Q 2 W 3 E R 5 T 6 Y 7 U */
    const char *hi = "q2w3er5t6y7u";
    for (int i = 0; i < 12; i++) if (k == hi[i] || (hi[i] >= 'a' && k == hi[i] - 32)) return 12 + i;
    return -1;
}
static void draw_tracker(int cur_r, int cur_c, int oct, int playing, int tempo, const uint8_t vu[3], const char *msg) {
    dos_fill_rect(0, 0, 640, 26, COL_CYAN);
    dos_puts(12, 5, "ALT-DOS 68 :: AY-3-8910 SOUND TRACKER", COL_BLACK, 255, 2);

    /* Панель статуса и индикаторы громкости */
    dos_fill_rect(16, 34, 608, 42, COL_BLUE);
    dos_rect(16, 34, 608, 42, COL_BRIGHT_WHITE);
    dos_puts(26, 42, "OCT:", COL_WHITE, 255, 1);
    dos_putc(62, 42, (char)('0' + oct), COL_BRIGHT_YELLOW, 255, 1);
    dos_puts(86, 42, "SPD:", COL_WHITE, 255, 1);
    dos_putc(122, 42, (char)('0' + tempo), COL_BRIGHT_GREEN, 255, 1);
    dos_puts(148, 42, playing ? "[PLAYING]" : "[EDIT]   ", playing ? COL_BRIGHT_GREEN : COL_BRIGHT_CYAN, 255, 1);
    dos_puts(240, 42, msg, COL_BRIGHT_YELLOW, 255, 1);

    /* Живой 3-канальный индикатор уровня AY */
    for (int ch = 0; ch < 3; ch++) {
        int bx = 460 + ch * 52;
        dos_puts(bx, 42, ch == 0 ? "CH-A" : (ch == 1 ? "CH-B" : "CH-C"), COL_WHITE, 255, 1);
        dos_fill_rect(bx, 54, 42, 14, COL_BLACK);
        int bar = (vu[ch] * 40) / 15;
        if (bar > 0) dos_fill_rect(bx + 1, 55, bar, 12, vu[ch] > 12 ? COL_BRIGHT_RED : COL_BRIGHT_GREEN);
    }

    /* Заголовки колонок паттерна (2 колонки по 16 строк для компактности на 640x480) */
    for (int half = 0; half < 2; half++) {
        int ox = 16 + half * 308;
        dos_fill_rect(ox, 84, 300, 18, COL_BRIGHT_BLACK);
        dos_puts(ox + 6, 89, "ROW |  CH-A  |  CH-B  |  CH-C", COL_BRIGHT_WHITE, 255, 1);
        for (int i = 0; i < 16; i++) {
            int r = half * 16 + i;
            int ry = 104 + i * 19;
            uint8_t rbg = (r == cur_r) ? COL_BLUE : ((r & 3) == 0 ? 8 : COL_BLACK);
            dos_fill_rect(ox, ry, 300, 18, rbg);
            char rnum[4] = { (char)('0' + r / 10), (char)('0' + r % 10), 0 };
            dos_puts(ox + 8, ry + 5, rnum, (r & 3) == 0 ? COL_BRIGHT_YELLOW : COL_WHITE, 255, 1);
            for (int c = 0; c < 3; c++) {
                int cx = ox + 46 + c * 82;
                int sel = (r == cur_r && c == cur_c);
                if (sel) dos_fill_rect(cx - 4, ry + 1, 66, 16, COL_BRIGHT_CYAN);
                char cell_s[8];
                fmt_cell(pat[r][c], cell_s);
                uint8_t fg = sel ? COL_BLACK : (pat[r][c].note >= 0 ? COL_BRIGHT_GREEN : (pat[r][c].note == -2 ? COL_BRIGHT_RED : COL_WHITE));
                dos_puts(cx, ry + 5, cell_s, fg, 255, 1);
            }
        }
    }

    /* Подсказка горячих клавиш внизу */
    dos_fill_rect(16, 416, 608, 52, COL_BLUE);
    dos_rect(16, 416, 608, 52, COL_BRIGHT_CYAN);
    dos_puts(26, 424, "PIANO: Z..M (Oct) / Q..U (+1 Oct) | 1..4: Oct | +/-: Vol | K: OFF | DEL: Clear", COL_BRIGHT_WHITE, 255, 1);
    dos_puts(26, 444, "SPACE: Play/Stop | [ / ]: Speed | D: Demo | S: Save SONG.AYM | L: Load | ESC: Exit", COL_BRIGHT_YELLOW, 255, 1);
}

void dos_main(void) {
    DOS_BORDER = COL_BLACK;
    dos_cls(COL_BLACK);
    load_demo_song();

    int cur_r = 0, cur_c = 0, oct = 3, playing = 0, tempo = 6, tick = 0;
    uint8_t vu[3] = { 0, 0, 0 };
    const char *status = "READY (DISK A:)";
    int dirty = 1;

    for (;;) {
        dos_vsync();
        if (playing) {
            if (++tick >= tempo) {
                tick = 0;
                for (int c = 0; c < 3; c++) {
                    Cell cell = pat[cur_r][c];
                    if (cell.note >= 0 && cell.note < 60) {
                        dos_ay_tone(1, c, ay_periods[cell.note], cell.vol);
                        vu[c] = cell.vol;
                    } else if (cell.note == -2) {
                        dos_ay_tone(1, c, 0, 0);
                        vu[c] = 0;
                    }
                }
                cur_r = (cur_r + 1) & 31;
                dirty = 1;
            } else {
                for (int c = 0; c < 3; c++) if (vu[c] > 0 && (tick & 1)) vu[c]--;
            }
        } else {
            for (int c = 0; c < 3; c++) if (vu[c] > 0) { vu[c]--; dirty = 1; }
        }

        if (dirty) {
            draw_tracker(cur_r, cur_c, oct, playing, tempo, vu, status);
            dirty = 0;
        }

        uint8_t k = DOS_KEY;
        if (!k) continue;

        if (k == KEY_ESC) break;
        else if (k == ' ') {
            playing = !playing; tick = tempo;
            if (!playing) { dos_ay_stop(); vu[0]=vu[1]=vu[2]=0; status = "STOPPED"; }
            else status = "PLAYING...";
            dirty = 1;
        }
        else if (k == KEY_UP)    { cur_r = (cur_r + 31) & 31; dirty = 1; }
        else if (k == KEY_DOWN)  { cur_r = (cur_r + 1) & 31; dirty = 1; }
        else if (k == KEY_LEFT)  { cur_c = (cur_c + 2) % 3; dirty = 1; }
        else if (k == KEY_RIGHT || k == KEY_TAB) { cur_c = (cur_c + 1) % 3; dirty = 1; }
        else if (k >= '1' && k <= '4') { oct = k - '0'; status = "OCTAVE SET"; dirty = 1; }
        else if (k == '[' && tempo > 2) { tempo--; dirty = 1; }
        else if (k == ']' && tempo < 15) { tempo++; dirty = 1; }
        else if (k == '=' || k == '+') { if (pat[cur_r][cur_c].vol < 15) pat[cur_r][cur_c].vol++; dirty = 1; }
        else if (k == '-' || k == '_') { if (pat[cur_r][cur_c].vol > 1) pat[cur_r][cur_c].vol--; dirty = 1; }
        else if (k == KEY_BACKSPACE || k == '.' || k == 127) {
            pat[cur_r][cur_c].note = -1; cur_r = (cur_r + 1) & 31; dirty = 1;
        }
        else if (k == 'k' || k == 'K') {
            pat[cur_r][cur_c].note = -2; dos_ay_tone(1, cur_c, 0, 0); cur_r = (cur_r + 1) & 31; dirty = 1;
        }
        else if (k == 'p' || k == 'P') { load_demo_song(); cur_r = 0; status = "DEMO LOADED"; dirty = 1; }
        else if (k == 'f' || k == 'F') {
            dos_file_save("SONG.AYM", pat, sizeof(pat));
            status = "SAVED SONG.AYM!"; dirty = 1;
        }
        else if (k == 'l' || k == 'L') {
            uint32_t sz = dos_file_load("SONG.AYM", pat, sizeof(pat));
            status = (sz == sizeof(pat)) ? "LOADED SONG.AYM!" : "FILE NOT FOUND";
            dirty = 1;
        }
        else {
            int semi = key_to_semi(k);
            if (semi >= 0) {
                int note = (oct - 1) * 12 + semi;
                if (note >= 0 && note < 60) {
                    pat[cur_r][cur_c].note = (int8_t)note;
                    if (pat[cur_r][cur_c].vol == 0) pat[cur_r][cur_c].vol = 13;
                    dos_ay_tone(1, cur_c, ay_periods[note], pat[cur_r][cur_c].vol);
                    vu[cur_c] = pat[cur_r][cur_c].vol;
                    cur_r = (cur_r + 1) & 31;
                    dirty = 1;
                }
            }
        }
    }
    dos_ay_stop();
    dos_spr_hide_all();
}
