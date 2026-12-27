#include <time.h>
#include <sys/stat.h>
#include <netinet/tcp.h>
#include <errno.h>
#include <stdio.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/time.h>
#include <SDL2/SDL.h>
static uint16_t emu_text_ram[8192];
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dirent.h>
#include "m68k.h"
#include "sound.h"
#include "chunk_layer.h"
#include "test_hooks.h"
#include "../rom/fonts.h"

/* Make the emulator runnable from any directory by using the checkout that
 * contains the executable (rom/, disk/, tape/ and emu/).  MYSPEC_ROOT can
 * override it for launchers or relocated binaries. */
static void set_myspec_root(void) {
    const char *root = getenv("MYSPEC_ROOT");
    if (root && root[0]) {
        if (chdir(root) == 0) return;
    }
#if defined(__linux__)
    {
        char exe[1024];
        ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
        if (n > 0) {
            char *slash;
            exe[n] = 0;
            slash = strrchr(exe, '/');
            if (slash) {
                *slash = 0;
                slash = strrchr(exe, '/');
                if (slash) {
                    *slash = 0;
                    if (exe[0]) (void)chdir(exe);
                }
            }
        }
    }
#endif
}
static void osd_puts(SDL_Renderer *ren, int x, int y, const char *s, int sc, uint8_t r, uint8_t g, uint8_t b) {
    SDL_SetRenderDrawColor(ren, r, g, b, 255);
    while (*s) {
        uint8_t idx = (uint8_t)(*s++);
        for (int row = 0; row < 16; row++) {
            uint8_t bits = font16[idx][row];
            for (int col = 0; col < 8; col++) {
                if (bits & (0x80 >> col)) {
                    SDL_Rect rc = { x + col * sc, y + row * sc, sc, sc };
                    SDL_RenderFillRect(ren, &rc);
                }
            }
        }
        x += 9 * sc;
    }
}
static void draw_fullscreen_sidebars(SDL_Renderer *ren, SDL_Window *w, int ru_layout) {
    if (!(SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN_DESKTOP)) return;
    int ww = 0, wh = 0;
    SDL_GetRendererOutputSize(ren, &ww, &wh);
    if (ww <= 0 || wh <= 0) return;
    SDL_RenderSetLogicalSize(ren, 0, 0);
    int game_w = (wh * 704) / 544;
    if (game_w > ww) game_w = ww;
    uint8_t st = io[5];
    if (st == 1 || st == 2) {
        for (int sy = 0; sy < wh; sy++) {
            int ly = (sy * 544) / wh;
            uint32_t c = (st == 1) ? (((ly >> 3) & 1) ? 0x00D7D7 : 0xD70000) : (((ly >> 2) & 1) ? 0xD7D700 : 0x0000D7);
            SDL_SetRenderDrawColor(ren, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF, 255);
            SDL_RenderDrawLine(ren, 0, sy, ww, sy);
        }
    }
    int side_w = (ww - game_w) / 2;
    if (side_w >= 120) {
        int sc = (side_w >= 280) ? 2 : 1;
        int y0 = wh / 10;
        osd_puts(ren, 16, y0, "MYSPECTRUM 68", sc, 255, 220, 60);
        osd_puts(ren, 16, y0 + 24 * sc, "ALT-DOS 68", sc, 120, 220, 255);
        osd_puts(ren, 16, y0 + 64 * sc, ru_layout ? "LAYOUT: [RU]" : "LAYOUT: [EN]", sc, 100, 255, 120);

        int rx = ww - side_w + 16;
        osd_puts(ren, rx, y0, "HOTKEYS:", sc, 255, 220, 60);
        osd_puts(ren, rx, y0 + 28 * sc, "ALT+ENTER Fullscr", sc, 210, 210, 210);
        osd_puts(ren, rx, y0 + 50 * sc, "ALT+SHIFT RU/EN", sc, 210, 210, 210);
        osd_puts(ren, rx, y0 + 72 * sc, "F11       NMI Menu", sc, 210, 210, 210);
        osd_puts(ren, rx, y0 + 94 * sc, "CTRL+BKSP Reset", sc, 210, 210, 210);
        osd_puts(ren, rx, y0 + 116 * sc, "CTRL+V    Paste", sc, 210, 210, 210);
        osd_puts(ren, rx, y0 + 138 * sc, "F9        Paste.bas", sc, 210, 210, 210);
    }
    SDL_RenderSetLogicalSize(ren, 704, 544);
}


uint8_t rom[256*1024];
/* Guest RAM covers 0x100000..0x5FFFFF (5 MB).  Firmware uses 0x500000 as a
 * scratch/flood-fill stack, so a 4 MB array is not enough for the advertised
 * map. */
uint8_t ram[5*1024*1024];
uint8_t io[65536];
int vram_dirty = 1;
int cpu_yield = 0;
uint8_t kq[1024]; int kh=0, kt=0;
void kpush(uint8_t c){ int n=(kt+1)&1023; if(n!=kh){kq[kt]=c;kt=n;} }
uint8_t kpop(void){ if(kh==kt)return 0; uint8_t c=kq[kh]; kh=(kh+1)&1023; return c; }

static inline uint32_t r32(uint8_t *b,uint32_t a){return (b[a]<<24)|(b[a+1]<<16)|(b[a+2]<<8)|b[a+3];}
static inline uint16_t r16(uint8_t *b,uint32_t a){return (b[a]<<8)|b[a+1];}
static inline void w32(uint8_t *b,uint32_t a,uint32_t v){b[a]=v>>24;b[a+1]=v>>16;b[a+2]=v>>8;b[a+3]=v;}
static inline void w16(uint8_t *b,uint32_t a,uint16_t v){b[a]=v>>8;b[a+1]=v;}

void clean_rel_path(char *clean, const char *raw, int *has_dot) {
    int j = 0; if (has_dot) *has_dot = 0;
    for (int i = 0; raw[i] && j < 58; i++) {
        char c = raw[i];
        if (c == '\\') c = '/';
        if (c == '.' && raw[i+1] == '.') continue;
        if (c == '.' && has_dot) *has_dot = 1;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '_' || c == '-' || c == '.' || c == '/') {
            if (c == '/' && j == 0) continue;
            clean[j++] = c;
        }
    }
    while (j > 0 && clean[j - 1] == '/') j--;
    clean[j] = 0;
}

static int try_resolve_ci(const char *dir, const char *fname, char *out, size_t osz) {
char cand[512];
snprintf(cand, sizeof(cand), "%s/%s", dir, fname);
struct stat st;
if (stat(cand, &st) == 0 && S_ISREG(st.st_mode)) { snprintf(out, osz, "%s", cand); return 1; }
DIR *d = opendir(dir);
if (!d) return 0;
struct dirent *de;
while ((de = readdir(d))) {
if (strcasecmp(de->d_name, fname) == 0) {
snprintf(cand, sizeof(cand), "%s/%s", dir, de->d_name);
if (stat(cand, &st) == 0 && S_ISREG(st.st_mode)) { closedir(d); snprintf(out, osz, "%s", cand); return 1; }
}
}
closedir(d);
return 0;
}
void make_path(char *dst, size_t dsz, const char *raw, int is_disk) {
char clean[64]; int has_dot = 0;
clean_rel_path(clean, raw, &has_dot);
if (!clean[0]) strcpy(clean, "NONAME");
const char *base_dir = is_disk ? "disk" : "tape";
char with_ext[80];
if (has_dot) snprintf(with_ext, sizeof(with_ext), "%s", clean);
else snprintf(with_ext, sizeof(with_ext), "%s.%s", clean, is_disk ? "BAS" : "TAP");
if (try_resolve_ci(base_dir, with_ext, dst, dsz)) return;
if (is_disk && try_resolve_ci("disk/PROGRAMM", with_ext, dst, dsz)) return;
if (!has_dot && is_disk) {
char as_bin[80]; snprintf(as_bin, sizeof(as_bin), "%s.BIN", clean);
if (try_resolve_ci(base_dir, as_bin, dst, dsz)) return;
if (try_resolve_ci("disk/PROGRAMM", as_bin, dst, dsz)) return;
}
snprintf(dst, dsz, "%s/%s", base_dir, with_ext);
}
void handle_io_cmd(uint8_t cmd) {
    io[0x91C] = 0xFF;
    uint32_t nptr = r32(io, 0x910), bptr = r32(io, 0x914), len = r32(io, 0x918);
    int is_disk = (io[0x91F] == 1);
    char raw[64] = {0}, path[180], clean_dir[64] = {0};
    if (nptr >= 0x100000 && nptr < 0x600000) memcpy(raw, &ram[nptr - 0x100000], 63);
    make_path(path, sizeof(path), raw, is_disk);
    clean_rel_path(clean_dir, raw, NULL);

    if (cmd == 1 && bptr >= 0x100000 && bptr + len <= 0x600000) {
        FILE *f = fopen(path, "wb");
        if (f) { fwrite(&ram[bptr - 0x100000], 1, len, f); fclose(f); }
    } else if (cmd == 2 && bptr >= 0x100000 && bptr < 0x600000) {
        FILE *f = fopen(path, "rb");
        if (f) {
            size_t max_r = 0x600000 - bptr; if (max_r > 1) max_r--;
            size_t n = fread(&ram[bptr - 0x100000], 1, max_r, f);
            if (!strstr(path, ".BIN") && !strstr(path, ".bin")) ram[bptr - 0x100000 + n] = 0; fclose(f); w32(io, 0x918, (uint32_t)n);
        } else { ram[bptr - 0x100000] = 0; w32(io, 0x918, 0xFFFFFFFF); }
    } else if (cmd == 3 && bptr >= 0x100000 && bptr < 0x600000) {
        char dpath[180], item_path[360];
        if (is_disk && clean_dir[0]) snprintf(dpath, sizeof(dpath), "disk/PROGRAMM/%s", clean_dir);
        else strcpy(dpath, is_disk ? "disk/PROGRAMM" : "tape");
        DIR *d = opendir(dpath);
        char *out = (char *)&ram[bptr - 0x100000]; out[0] = 0;
        if (d) {
            struct dirent *de; struct stat st;
            while ((de = readdir(d))) {
                if (de->d_name[0] != '.') {
                    snprintf(item_path, sizeof(item_path), "%s/%s", dpath, de->d_name);
                    strcat(out, de->d_name);
                    if (stat(item_path, &st) == 0 && S_ISDIR(st.st_mode)) strcat(out, "/");
                    strcat(out, "  ");
                    if (strlen(out) > 64000) break;
                }
            }
            closedir(d);
        }
        if (!out[0]) strcpy(out, is_disk ? "(Folder is empty)" : "(Tape is empty)");
    } else if (cmd == 4) {
        char raw_target[180];
        if (is_disk && clean_dir[0]) snprintf(raw_target, sizeof(raw_target), "disk/PROGRAMM/%s", clean_dir);
        else strcpy(raw_target, path);
        if (remove(raw_target) != 0) rmdir(raw_target);
    } else if (cmd == 6 && is_disk && clean_dir[0]) {
        char mkp[180];
        snprintf(mkp, sizeof(mkp), "disk/PROGRAMM/%s", clean_dir);
        mkdir(mkp, 0777);
    } else if (cmd == 7 && is_disk && clean_dir[0] && bptr >= 0x100000 && bptr < 0x600000) {
        char old_p[180], new_p[180], new_clean[64] = {0};
        clean_rel_path(new_clean, (const char *)&ram[bptr - 0x100000], NULL);
        if (new_clean[0]) {
            snprintf(old_p, sizeof(old_p), "disk/PROGRAMM/%s", clean_dir);
            snprintf(new_p, sizeof(new_p), "disk/PROGRAMM/%s", new_clean);
            rename(old_p, new_p);
        }
    }
    w16(io, 0x91C, 0x00FF);
}

static int net_sock = -1;


static void convert_to_cp866(const char *src, char *dst, int max_out, int enc) {
    static const uint8_t koi8[128] = {
        32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,
        32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,32,
        32,32,32,241,32,32,32,32,32,32,32,32,32,32,32,32,
        32,32,32,240,32,32,32,32,32,32,32,32,32,32,32,32,
        238,160,161,230,164,165,228,163,229,168,169,170,171,172,173,174,
        175,239,224,225,226,227,166,162,236,235,167,232,237,233,231,234,
        158,128,129,150,132,133,148,131,149,136,137,138,139,140,141,142,
        143,159,144,145,146,147,134,130,156,155,135,152,157,153,151,154
    };
    int i = 0, o = 0;
    while (src[i] && o < max_out - 1) {
        uint8_t c = (uint8_t)src[i];
        if (c < 128) { dst[o++] = (char)c; i++; }
        else if (enc == 2) { dst[o++] = (char)koi8[c - 128]; i++; }
        else if (enc == 1) {
            if (c >= 0xC0 && c <= 0xEF) dst[o++] = (char)(128 + (c - 0xC0));
            else if (c >= 0xF0) dst[o++] = (char)(224 + (c - 0xF0));
            else if (c == 0xA8) dst[o++] = (char)240;
            else if (c == 0xB8) dst[o++] = (char)241;
            else dst[o++] = ' ';
            i++;
        } else {
            if (c == 0xD0 && src[i+1]) {
                uint8_t c2 = (uint8_t)src[i+1];
                if (c2 == 0x81) dst[o++] = (char)240;
                else if (c2 >= 0x90 && c2 <= 0xBF) dst[o++] = (char)(128 + (c2 - 0x90));
                i += 2;
            } else if (c == 0xD1 && src[i+1]) {
                uint8_t c2 = (uint8_t)src[i+1];
                if (c2 == 0x91) dst[o++] = (char)241;
                else if (c2 >= 0x80 && c2 <= 0x8F) dst[o++] = (char)(224 + (c2 - 0x80));
                i += 2;
            } else if ((c & 0xE0) == 0xC0 && src[i+1]) i += 2;
            else if ((c & 0xF0) == 0xE0 && src[i+1] && src[i+2]) i += 3;
            else if ((c & 0xF8) == 0xF0 && src[i+1] && src[i+2] && src[i+3]) i += 4;
            else i++;
        }
    }
    dst[o] = 0;
}
static int detect_russian_encoding(const char *raw, size_t rlen) {
    int utf_p = 0, s_1251 = 0, s_koi8 = 0;
    for (size_t k = 0; k + 1 < rlen; k++) {
        uint8_t b1 = (uint8_t)raw[k], b2 = (uint8_t)raw[k+1];
        if ((b1 == 0xD0 || b1 == 0xD1) && (b2 >= 0x80 && b2 <= 0xBF)) { utf_p++; k++; }
    }
    if (utf_p > 15) return 0;
    for (size_t k = 0; k < rlen; k++) {
        uint8_t c = (uint8_t)raw[k];
        if (c == 0xEE || c == 0xE5 || c == 0xE0 || c == 0xE8 || c == 0xED || c == 0xF2 || c == 0xF1 || c == 0xF0 || c == 0xE2 || c == 0xEB) s_1251++;
        if (c == 0xCF || c == 0xC5 || c == 0xC1 || c == 0xC9 || c == 0xCE || c == 0xD4 || c == 0xD3 || c == 0xD2 || c == 0xD7 || c == 0xCC) s_koi8++;
    }
    return (s_koi8 > s_1251) ? 2 : 1;
}
static void fetch_and_parse_web(const char *url_in) {
    uint16_t req_enc = r16(io, 0x924);
    char url[512];
    if (strncmp(url_in, "http://", 7) != 0 && strncmp(url_in, "https://", 8) != 0)
        snprintf(url, sizeof(url), "http://%s", url_in);
    else snprintf(url, sizeof(url), "%s", url_in);
    char cmd[768];
    snprintf(cmd, sizeof(cmd), "curl -sLk -A \"Mozilla/5.0\" --max-time 10 -w \"\n__EFF_URL__:%%{url_effective}\" \"%s\" 2>/dev/null", url);
    FILE *fp = popen(cmd, "r");
    if (!fp) { io[0x92E] = 0xFF; return; }
    char *raw = (char *)malloc(262144);
    if (!raw) { pclose(fp); io[0x92E] = 0xFF; return; }
    size_t rlen = fread(raw, 1, 262140, fp); pclose(fp); raw[rlen] = 0;
    if (rlen == 0) { free(raw); io[0x92E] = 0xFF; return; }
    char *eff = strstr(raw, "\n__EFF_URL__:");
    if (eff) {
        *eff = 0; rlen = (size_t)(eff - raw);
        char *eu = eff + 13; while (*eu == ' ') eu++;
        if (strncmp(eu, "http", 4) == 0) snprintf(url, sizeof(url), "%s", eu);
    }
    char base_host[256] = {0};
    const char *p_sl = strstr(url, "://");
    if (p_sl) {
        p_sl += 3;
        const char *slash = strchr(p_sl, '/');
        size_t blen = slash ? (size_t)(slash - url) : strlen(url);
        if (blen < sizeof(base_host)) { memcpy(base_host, url, blen); base_host[blen] = 0; }
    }
    char base_dir[256] = {0};
    strcpy(base_dir, base_host);
    if (p_sl) {
        const char *last_sl = strrchr(p_sl, '/');
        if (last_sl) {
            size_t dlen = (size_t)(last_sl - url);
            if (dlen < sizeof(base_dir)) { memcpy(base_dir, url, dlen); base_dir[dlen] = 0; }
        }
    }
    int enc = (req_enc >= 1 && req_enc <= 3) ? (req_enc - 1) : detect_russian_encoding(raw, rlen);
    char *out_txt = (char *)&ram[0x100000];
    char *links_tbl = (char *)&ram[0x180000];
    memset(links_tbl, 0, 256 * 256);
    int op = 0, link_cnt = 0, in_tag = 0, skip_blk = 0, in_link = 0, space_pend = 0, in_pre = (strstr(raw, "<html") == NULL && strstr(raw, "<HTML") == NULL && strstr(raw, "<p>") == NULL && strstr(raw, "<P>") == NULL);
    char tag_buf[1024]; int tp = 0;
    for (size_t i = 0; i < rlen && op < 260000; i++) {
        char c = raw[i];
        if (c == '<') { in_tag = 1; tp = 0; continue; }
        if (in_tag) {
            if (c == '>') {
                in_tag = 0; tag_buf[tp] = 0;
                char low[1024];
                for (int k = 0; k <= tp; k++) low[k] = (tag_buf[k] >= 'A' && tag_buf[k] <= 'Z') ? (tag_buf[k] + 32) : tag_buf[k];
                char *t = low; while (*t == ' ') t++;
                if (!strncmp(t,"script",6)||!strncmp(t,"style",5)||!strncmp(t,"head",4)) skip_blk = 1;
                else if (!strncmp(t,"/script",7)||!strncmp(t,"/style",6)||!strncmp(t,"/head",5)) skip_blk = 0;
                else if (!strncmp(t,"pre",3)&&(t[3]==0||t[3]==' ')) { in_pre = 1; if(op>0&&out_txt[op-1]!='\n') out_txt[op++]='\n'; }
                else if (!strncmp(t,"/pre",4)) { in_pre = 0; if(op>0&&out_txt[op-1]!='\n') out_txt[op++]='\n'; }
                else if (!skip_blk) {
                    if (!strncmp(t,"br",2)||(t[0]=='p'&&(t[1]==0||t[1]==' '))||!strncmp(t,"/p",2)||
                        !strncmp(t,"div",3)||!strncmp(t,"/div",4)||!strncmp(t,"li",2)||
                        !strncmp(t,"/tr",3)||!strncmp(t,"dd",2)||!strncmp(t,"dt",2)||
                        !strncmp(t,"hr",2)||(t[0]=='h'&&t[1]>='1'&&t[1]<='6')) {
                        if (op > 0 && out_txt[op-1] != '\n') out_txt[op++] = '\n';
                        space_pend = 0;
                    } else if (!strncmp(t,"td",2)||!strncmp(t,"th",2)) {
                        if (op > 0 && out_txt[op-1] != '\n' && out_txt[op-1] != ' ') out_txt[op++] = ' ';
                        space_pend = 0;
                    } else if (t[0]=='a' && (t[1]==' '||t[1]=='\t') && link_cnt < 250) {
                        char *hf = strstr(t, "href=");
                        if (hf) {
                            hf += 5; char q = 0; if (*hf == '"' || *hf == '\'') q = *hf++;
                            const char *oh = tag_buf + (hf - low); char href[256] = {0}; int hi = 0;
                            while (oh[hi] && hi < 250) {
                                if (q && oh[hi] == q) break;
                                if (!q && (oh[hi] == ' ' || oh[hi] == '>')) break;
                                href[hi] = oh[hi]; hi++;
                            }
                            href[hi] = 0;
                            if (href[0] && href[0] != '#' && strncmp(href, "javascript:", 11) != 0) {
                                char full_u[256];
                                if (!strncmp(href,"http://",7)||!strncmp(href,"https://",8)) snprintf(full_u,256,"%s",href);
                                else if (href[0]=='/'&&href[1]=='/') snprintf(full_u,256,"http:%s",href);
                                else if (href[0]=='/') snprintf(full_u,256,"%s%s",base_host,href);
                                else snprintf(full_u,256,"%s/%s",base_dir,href);
                                memcpy(&links_tbl[link_cnt * 256], full_u, 255);
                                if (space_pend && op > 0 && out_txt[op-1] != '\n') out_txt[op++] = ' ';
                                space_pend = 0; out_txt[op++] = 0x01; out_txt[op++] = (char)(link_cnt + 1);
                                in_link = 1; link_cnt++;
                            }
                        }
                    } else if (!strncmp(t,"/a",2) && in_link) { out_txt[op++] = 0x02; in_link = 0; }
                }
            } else if (tp < 1020) tag_buf[tp++] = c;
            continue;
        }
        if (skip_blk) continue;
        if (in_pre) {
            if (c == '\r') continue;
            if (c == '\n') { out_txt[op++] = '\n'; continue; }
            if (c == '\t') { out_txt[op++] = ' '; continue; }
        } else {
            if (c == '\r' || c == '\n' || c == '\t' || c == ' ') { space_pend = 1; continue; }
        }
        if (space_pend && op > 0 && out_txt[op-1] != '\n' && out_txt[op-1] != 0x01) out_txt[op++] = ' ';
        space_pend = 0;
        if (c == '&') {
            if (!strncmp(&raw[i],"&nbsp;",6)){out_txt[op++]=' ';i+=5;continue;}
            if (!strncmp(&raw[i],"&quot;",6)){out_txt[op++]='"';i+=5;continue;}
            if (!strncmp(&raw[i],"&amp;",5)){out_txt[op++]='&';i+=4;continue;}
            if (!strncmp(&raw[i],"&lt;",4)){out_txt[op++]='<';i+=3;continue;}
            if (!strncmp(&raw[i],"&gt;",4)){out_txt[op++]='>';i+=3;continue;}
            if (!strncmp(&raw[i],"&copy;",6)){out_txt[op++]='c';i+=5;continue;}
            if (!strncmp(&raw[i],"&mdash;",7)||!strncmp(&raw[i],"&ndash;",7)){out_txt[op++]='-';i+=6;continue;}
            if (!strncmp(&raw[i],"&laquo;",7)||!strncmp(&raw[i],"&raquo;",7)){out_txt[op++]='"';i+=6;continue;}
            if (raw[i+1]=='#'){ int code=0, k=i+2; while(raw[k]>='0'&&raw[k]<='9'){ code=code*10+(raw[k]-'0'); k++; } if(code>0 && code<128){ out_txt[op++]=(char)code; i=(raw[k]==';')?k:(k-1); continue; } }
        }
        out_txt[op++] = c;
    }
    out_txt[op] = 0;
    char *cp_buf = (char *)malloc(op + 16);
    if (cp_buf) {
        convert_to_cp866(out_txt, cp_buf, op + 15, enc);
        int cp_len = (int)strlen(cp_buf);
        memcpy(out_txt, cp_buf, cp_len + 1);
        w32(io, 0x92A, (uint32_t)cp_len);
        free(cp_buf);
    } else w32(io, 0x92A, (uint32_t)op);
    w16(io, 0x924, (uint16_t)link_cnt);
    io[0x92E] = 1; free(raw);
}

/* AI Studio uses NET_CMD=8 with its prompt at 0x250000 and response buffer at
 * 0x254000.  The browser uses the same command but a different host pointer,
 * so the two paths can coexist without changing the applications. */
static void ai_bridge_exec(uint32_t host_ptr, uint16_t with_scr,
                           uint32_t buf_ptr, uint32_t max_len) {
    if (host_ptr < 0x100000 || host_ptr >= 0x600000 ||
        buf_ptr < 0x100000 || buf_ptr + max_len > 0x600000) {
        io[0x92E] = 0xFF;
        return;
    }
    const char *prompt = (const char *)&ram[host_ptr - 0x100000];
    size_t plen = 0;
    while (plen < 511 && prompt[plen]) plen++;

    FILE *f = fopen("/tmp/myspec_ai_req.bin", "wb");
    if (!f) { io[0x92E] = 0xFF; return; }
    fwrite(prompt, 1, plen, f);
    fclose(f);

    char cmd[512];
    if (with_scr) {
        f = fopen("/tmp/myspec_ai_fb.bin", "wb");
        if (!f) { io[0x92E] = 0xFF; return; }
        fwrite(&ram[0x100000], 1, 307200, f);
        fclose(f);
        f = fopen("/tmp/myspec_ai_pal.bin", "wb");
        if (!f) { io[0x92E] = 0xFF; return; }
        for (int i = 0; i < 256; i++) {
            uint32_t c = r32(io, 0x100 + i * 4);
            uint8_t rgb[3] = { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
            fwrite(rgb, 1, 3, f);
        }
        fclose(f);
        snprintf(cmd, sizeof(cmd),
            "python3 disk/ai/ai_bridge.py "
            "/tmp/myspec_ai_req.bin /tmp/myspec_ai_resp.bin 1 "
            "/tmp/myspec_ai_fb.bin /tmp/myspec_ai_pal.bin 2>/dev/null");
    } else {
        snprintf(cmd, sizeof(cmd),
            "python3 disk/ai/ai_bridge.py "
            "/tmp/myspec_ai_req.bin /tmp/myspec_ai_resp.bin 0 2>/dev/null");
    }
    remove("/tmp/myspec_ai_resp.bin");
    int rc = system(cmd);
    f = fopen("/tmp/myspec_ai_resp.bin", "rb");
    if (!f || rc != 0) {
        if (f) fclose(f);
        w32(io, 0x92A, 0);
        io[0x92E] = 0xFF;
        return;
    }
    uint32_t cap = (max_len > 1) ? max_len - 1 : 0;
    size_t got = fread(&ram[buf_ptr - 0x100000], 1, cap, f);
    fclose(f);
    ram[buf_ptr - 0x100000 + got] = 0;
    w32(io, 0x92A, (uint32_t)got);
    io[0x92E] = (got > 0) ? 1 : 0xFF;
}

void handle_net_cmd(uint8_t cmd) {
    io[0x92F] = 0;              /* synchronous handler: acknowledge first */
    uint32_t host_ptr = r32(io, 0x920);
    uint16_t port     = r16(io, 0x924);
    uint32_t buf_ptr  = r32(io, 0x926);
    uint32_t len      = r32(io, 0x92A);

    char host[128] = {0};
    if (host_ptr >= 0x100000 && host_ptr < 0x600000) {
        strncpy(host, (char *)&ram[host_ptr - 0x100000], 127);
    }

    if (cmd == 1) { // PING (TCP connect probe Рє РїРѕСЂС‚Сѓ 80/443/4403 РёР»Рё СЃРёСЃС‚РµРјРЅС‹Р№ ping)
        struct timeval t1, t2;
        gettimeofday(&t1, NULL);
        char syscmd[256];
        snprintf(syscmd, sizeof(syscmd), "ping -c 1 -W 1 %s >/dev/null 2>&1", host);
        int rc = system(syscmd);
        gettimeofday(&t2, NULL);
        uint32_t ms = (uint32_t)((t2.tv_sec - t1.tv_sec) * 1000 + (t2.tv_usec - t1.tv_usec) / 1000);
        if (ms == 0) ms = 1;
        if (rc == 0) {
            w32(io, 0x92A, ms);
            io[0x92E] = 1;
        } else {
            w32(io, 0x92A, 0);
            io[0x92E] = 0xFF;
        }
    } else if (cmd == 2) { // TCP CONNECT
        if (net_sock >= 0) { close(net_sock); net_sock = -1; }
        struct hostent *he = gethostbyname(host);
        if (!he) { io[0x92E] = 0xFF; return; }
        net_sock = socket(AF_INET, SOCK_STREAM, 0);
        if (net_sock < 0) { io[0x92E] = 0xFF; return; }
        struct sockaddr_in addr;
        memset(&addr, 0, sizeof(addr));
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        memcpy(&addr.sin_addr, he->h_addr_list[0], he->h_length);
        struct timeval tv; tv.tv_sec = 2; tv.tv_usec = 0;
        setsockopt(net_sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
        if (connect(net_sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
            close(net_sock); net_sock = -1;
            io[0x92E] = 0xFF;
        } else {
            int flag = 1;
            setsockopt(net_sock, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag));
            fcntl(net_sock, F_SETFL, O_NONBLOCK);
            io[0x92E] = 1;
        }
    } else if (cmd == 3) { // TCP SEND
        if (net_sock < 0 || buf_ptr < 0x100000 || buf_ptr + len > 0x600000) { io[0x92E] = 0xFF; return; }
        ssize_t sent = send(net_sock, &ram[buf_ptr - 0x100000], len, 0);
        w32(io, 0x92A, sent > 0 ? (uint32_t)sent : 0);
        io[0x92E] = (sent >= 0) ? 1 : 0xFF;
    } else if (cmd == 4) { // TCP RECV
        if (net_sock < 0 || buf_ptr < 0x100000 || buf_ptr + len > 0x600000) { io[0x92E] = 0xFF; return; }
        ssize_t recvd = recv(net_sock, &ram[buf_ptr - 0x100000], len, 0);
        if (recvd > 0) {
            w32(io, 0x92A, (uint32_t)recvd);
            io[0x92E] = 1;
        } else if (recvd == 0) {
            close(net_sock); net_sock = -1;
            w32(io, 0x92A, 0);
            io[0x92E] = 0xFF;
        } else {
            w32(io, 0x92A, 0);
            io[0x92E] = 0;
        }
    } else if (cmd == 5) { // TCP CLOSE
        if (net_sock >= 0) { close(net_sock); net_sock = -1; }
        io[0x92E] = 0;
    } else if (cmd == 6) { // NSLOOKUP (DNS resolve)
        struct hostent *he = gethostbyname(host);
        if (!he || buf_ptr < 0x100000 || buf_ptr + 256 > 0x600000) {
            io[0x92E] = 0xFF;
            return;
        }
        char *out = (char *)&ram[buf_ptr - 0x100000];
        out[0] = 0;
        for (int i = 0; he->h_addr_list[i] != NULL; i++) {
            struct in_addr addr;
            memcpy(&addr, he->h_addr_list[i], sizeof(struct in_addr));
            strcat(out, inet_ntoa(addr));
            strcat(out, "\n");
            if (strlen(out) > 220) break;
        }
        io[0x92E] = out[0] ? 1 : 0xFF;
    } else if (cmd == 8) { // HTTP/HTTPS WEB FETCH or AI Studio
        if (host_ptr == 0x250000 && buf_ptr == 0x254000)
            ai_bridge_exec(host_ptr, port, buf_ptr, len);
        else
            fetch_and_parse_web(host);
    } else if (cmd == 7) { // ARP table
        if (buf_ptr < 0x100000 || buf_ptr + 4096 > 0x600000) { io[0x92E] = 0xFF; return; }
        char *out = (char *)&ram[buf_ptr - 0x100000];
        out[0] = 0;
        FILE *fp = popen("arp.exe -a 2>/dev/null || ip neigh 2>/dev/null", "r");
        if (fp) {
            char line[256];
            while (fgets(line, sizeof(line), fp)) {
                if (strlen(out) + strlen(line) < 4000) strcat(out, line);
            }
            pclose(fp);
        }
        if (!out[0]) strcpy(out, "(ARP cache is empty)\n");
        io[0x92E] = 1;
    }
}


void handle_dma_cmd(uint8_t cmd) {
    uint32_t src = r32(io, 0x10), dst = r32(io, 0x14), len = r32(io, 0x18);
    uint8_t val = io[0x1C];
    if (cmd == 1 && dst >= 0x100000 && dst + len <= 0x600000) {
        memset(&ram[dst - 0x100000], val, len);
        if (dst < 0x200000) vram_dirty = 1;
    } else if (cmd == 2 && src >= 0x100000 && src + len <= 0x600000 && dst >= 0x100000 && dst + len <= 0x600000) {
        memmove(&ram[dst - 0x100000], &ram[src - 0x100000], len);
        if (dst < 0x200000) vram_dirty = 1;
    }
    io[0x1F] = 0;
}

static FILE *vhd_fp = NULL;
static void vhd_init(void) {
if (!vhd_fp) vhd_fp = fopen("disk/boot.vhd", "r+b");
if (!vhd_fp) vhd_fp = fopen("disk/boot.vhd", "rb");
if (vhd_fp) { io[0x954] = 0; io[0x955] = 2; }
}
static void handle_sd_cmd(uint8_t cmd) {
if (!vhd_fp) { io[0x955] = 0; return; }
uint32_t lba = ((uint32_t)r16(io, 0x950) << 16) | (uint32_t)r16(io, 0x952);
if ((cmd & 1) && lba < 32768) {
fseek(vhd_fp, (long)lba * 512L, SEEK_SET);
{ size_t r = fread(&io[0xC00], 1, 512, vhd_fp); (void)r; }
} else if ((cmd & 4) && lba < 32768) {
fseek(vhd_fp, (long)lba * 512L, SEEK_SET);
fwrite(&io[0xC00], 1, 512, vhd_fp);
fflush(vhd_fp);
}
io[0x954] = 0;
io[0x955] = 2;
}
static void cfg_save(void);
unsigned int m68k_read_memory_8(unsigned int a){
    if(a<0x40000) return rom[a];
    if(a>=0x100000 && a<0x600000) return ram[a-0x100000];
    if(a==0xF00900){ uint8_t c = kpop(); if(!c) cpu_yield = 1; return c; }
    if(a>=0xF00000 && a<0xF10000) return io[a-0xF00000];
    return 0;
}
unsigned int m68k_read_memory_16(unsigned int a){
    if(a<0x40000) return r16(rom,a);
    if(a>=0x100000 && a<0x600000) return r16(ram,a-0x100000);
    if(a>=0xF10000 && a<0xF14000) return emu_text_ram[(a-0xF10000)>>1];
    if(a>=0xF00000 && a<0xF10000) return r16(io,a-0xF00000);
    return 0;
}
unsigned int m68k_read_memory_32(unsigned int a){
    if(a<0x40000) return r32(rom,a);
    if(a>=0x100000 && a<0x600000) return r32(ram,a-0x100000);
    if(a>=0xF00000 && a<0xF10000) return r32(io,a-0xF00000);
    return 0;
}
void m68k_write_memory_8(unsigned int a, unsigned int v){
    if(a>=0x100000 && a<0x600000){ ram[a-0x100000]=v; if(a<0x480000) vram_dirty=1; }
    else if(a>=0xF00000 && a<0xF10000){ io[a-0xF00000]=v; if(a<0xF00700) vram_dirty=1; if(a==0xF0001F) handle_dma_cmd(v); else if(a==0xF0091C) handle_io_cmd(v); else if(a==0xF00955) handle_sd_cmd(v); else if(a==0xF0092F) handle_net_cmd(v); else if(a>=0xF00934 && a<=0xF00937){ vram_dirty=1; cfg_save(); } else if(a>=0xF00710 && a<0xF00720) snd_write_ay(0, a-0xF00710, v); else if(a>=0xF00720 && a<0xF00730) snd_write_ay(1, a-0xF00720, v); }
}
void m68k_write_memory_16(unsigned int a, unsigned int v){
    if(a>=0x100000 && a<0x600000){ w16(ram,a-0x100000,v); if(a<0x480000) vram_dirty=1; }
    else if(a>=0xF10000 && a<0xF14000){ emu_text_ram[(a-0xF10000)>>1] = (uint16_t)v; vram_dirty = 1; }
    else if(a==0xF0091C){ w16(io,0x91C,v); handle_io_cmd((uint8_t)(v&0xFF)); } else if(a==0xF00954){ w16(io,0x954,v); handle_sd_cmd((uint8_t)(v&0xFF)); } else if(a>=0xF00000 && a<0xF10000){ m68k_write_memory_8(a, (v>>8)&0xFF); m68k_write_memory_8(a+1, v&0xFF); }
}
void m68k_write_memory_32(unsigned int a, unsigned int v){
    if(a>=0x100000 && a<0x600000){ w32(ram,a-0x100000,v); if(a<0x480000) vram_dirty=1; }
    else if(a>=0xF00000 && a<0xF10000){ w32(io,a-0xF00000,v); if(a<0xF00700) vram_dirty=1; }
}

static SDL_GameController *gpad[2] = {NULL, NULL};
static uint8_t last_cfg_video = 0xFF;

static void cfg_save(void) {
    FILE *cf = fopen("disk/SYSTEM.CFG", "wb");
    if (cf) {
        uint8_t buf[4] = { (uint8_t)(io[0x934] & 0x07), io[0x935], io[0x936], 0x68 };
        fwrite(buf, 1, 4, cf);
        fclose(cf);
    }
}
static void cfg_load(void) { vhd_init(); vhd_init();
    FILE *cf = fopen("disk/SYSTEM.CFG", "rb");
    if (cf) {
        uint8_t buf[4] = {0};
        if (fread(buf, 1, 4, cf) == 4 && buf[3] == 0x68) {
            io[0x934] = buf[0];
            io[0x935] = buf[1];
            io[0x936] = buf[2];
        }
        fclose(cf);
    }
}
static void scan_controllers(void) {
    for (int i = 0; i < 2; i++) {
        if (gpad[i] && !SDL_GameControllerGetAttached(gpad[i])) {
            SDL_GameControllerClose(gpad[i]);
            gpad[i] = NULL;
        }
    }
    int n = SDL_NumJoysticks();
    for (int i = 0; i < n; i++) {
        if (!SDL_IsGameController(i)) continue;
        SDL_JoystickID jid = SDL_JoystickGetDeviceInstanceID(i);
        if ((gpad[0] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(gpad[0])) == jid) ||
            (gpad[1] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(gpad[1])) == jid)) continue;
        if (!gpad[0]) gpad[0] = SDL_GameControllerOpen(i);
        else if (!gpad[1]) gpad[1] = SDL_GameControllerOpen(i);
    }
}
#include <pthread.h>
static volatile uint16_t win_pad_state[2] = {0, 0};
static void *winpad_thread(void *arg) {
    (void)arg;
    FILE *fp = popen("emu/winpad.exe 2>/dev/null", "r");
    if (!fp) return NULL;
    char line[64];
    unsigned int a = 0, b = 0;
    while (fgets(line, sizeof(line), fp)) {
        if (sscanf(line, "%x %x", &a, &b) == 2) {
            win_pad_state[0] = (uint16_t)a;
            win_pad_state[1] = (uint16_t)b;
        }
    }
    pclose(fp);
    return NULL;
}
static void start_winpad(void) {
    static int started = 0;
    if (!started) {
        started = 1;
        if (access("emu/winpad.exe", X_OK) != 0) return;
        pthread_t th;
        if (pthread_create(&th, NULL, winpad_thread, NULL) == 0) pthread_detach(th);
    }
}
static uint16_t read_pad_hw(int idx) {
    start_winpad();
    SDL_GameController *c = gpad[idx];
    if (!c || !SDL_GameControllerGetAttached(c)) return win_pad_state[idx & 1];
    uint16_t m = 0;
    int16_t lx = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX);
    int16_t ly = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || lx > 10000)  m |= (1 << 0);
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_LEFT)  || lx < -10000) m |= (1 << 1);
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_DOWN)  || ly > 10000)  m |= (1 << 2);
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_UP)    || ly < -10000) m |= (1 << 3);
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_A))             m |= (1 << 4);
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_B))             m |= (1 << 5);
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_X))             m |= (1 << 6);
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_Y))             m |= (1 << 7);
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_START))         m |= (1 << 8);
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_BACK))          m |= (1 << 9);
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_LEFTSHOULDER))  m |= (1 << 10);
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) m |= (1 << 11);
    return m | win_pad_state[idx & 1];
}
static uint16_t read_kbd_joy(const uint8_t *ks, uint8_t mode) {
    uint16_t m = 0;
    if (mode == 0 || mode == 2) {
        if (ks[SDL_SCANCODE_RIGHT]) m |= (1 << 0);
        if (ks[SDL_SCANCODE_LEFT])  m |= (1 << 1);
        if (ks[SDL_SCANCODE_DOWN])  m |= (1 << 2);
        if (ks[SDL_SCANCODE_UP])    m |= (1 << 3);
        if (ks[SDL_SCANCODE_SPACE] || ks[SDL_SCANCODE_RALT] || ks[SDL_SCANCODE_RCTRL]) m |= (1 << 4);
        if (ks[SDL_SCANCODE_Z])     m |= (1 << 5);
        if (ks[SDL_SCANCODE_X])     m |= (1 << 6);
        if (ks[SDL_SCANCODE_RETURN])m |= (1 << 8);
    } else if (mode == 3) {
        if (ks[SDL_SCANCODE_P]) m |= (1 << 0);
        if (ks[SDL_SCANCODE_O]) m |= (1 << 1);
        if (ks[SDL_SCANCODE_A]) m |= (1 << 2);
        if (ks[SDL_SCANCODE_Q]) m |= (1 << 3);
        if (ks[SDL_SCANCODE_M] || ks[SDL_SCANCODE_SPACE]) m |= (1 << 4);
        if (ks[SDL_SCANCODE_N]) m |= (1 << 5);
        if (ks[SDL_SCANCODE_B]) m |= (1 << 6);
    } else if (mode == 4) {
        if (ks[SDL_SCANCODE_D]) m |= (1 << 0);
        if (ks[SDL_SCANCODE_A]) m |= (1 << 1);
        if (ks[SDL_SCANCODE_S]) m |= (1 << 2);
        if (ks[SDL_SCANCODE_W]) m |= (1 << 3);
        if (ks[SDL_SCANCODE_J] || ks[SDL_SCANCODE_SPACE]) m |= (1 << 4);
        if (ks[SDL_SCANCODE_K]) m |= (1 << 5);
        if (ks[SDL_SCANCODE_L]) m |= (1 << 6);
    }
    return m;
}

int nmi_ack_cb(int int_level) {
    if (int_level == 7) m68k_set_irq(0);
    return M68K_INT_ACK_AUTOVECTOR;
}
void do_hw_reset(void) {
    uint8_t c_v=(uint8_t)(io[0x934] & 0x07), c_j1=io[0x935], c_j2=io[0x936]; memset(io, 0, sizeof(io)); io[0x934]=c_v; io[0x935]=c_j1; io[0x936]=c_j2;
    kh = kt = 0; memset(emu_text_ram, 0, sizeof(emu_text_ram));
    for (int i = 0; i < 16; i++) { snd_write_ay(0, i, 0); snd_write_ay(1, i, 0); }
    m68k_set_irq(0);
    m68k_set_int_ack_callback(nmi_ack_cb);
    m68k_pulse_reset();
    vram_dirty = 1;
}

static int load_hex_font16 = 1;
int main(int argc, char **argv){
    set_myspec_root();
    FILE *f=fopen("rom/boot.rom","rb");
    if(!f) return 1;
    { size_t r = fread(rom,1,sizeof(rom),f); (void)r; } fclose(f);
    m68k_init(); m68k_set_cpu_type(M68K_CPU_TYPE_68000); m68k_pulse_reset();
    cfg_load(); if (    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) < 0) printf("SDL_Init ERR: %s\n", SDL_GetError());
    sound_init(); scan_controllers();
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_Window *w=SDL_CreateWindow("MySpectrum68 [ALT-DOS 68]  |  Ctrl+BkSp: RESET  |  F11: NMI",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,1408,1088,SDL_WINDOW_RESIZABLE);
    SDL_ShowCursor(SDL_DISABLE);
    { static uint8_t z_cur = 0; SDL_Cursor *blank_cur = SDL_CreateCursor(&z_cur, &z_cur, 8, 1, 0, 0); if (blank_cur) SDL_SetCursor(blank_cur); }
    SDL_Renderer *ren = SDL_CreateRenderer(w, -1, SDL_RENDERER_ACCELERATED);
    if (!ren) ren = SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE);
    SDL_RenderSetLogicalSize(ren, 704, 544);
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 704, 544);
    uint32_t *px = (uint32_t *)calloc(704 * 544, sizeof(uint32_t));
    int run=1, ru_layout=0; SDL_Event e;
    emu_key_evt_t test_keys[64]; int n_test_keys = emu_parse_keys(getenv("MYSPEC_KEYS"), test_keys, 64);
    emu_shot_evt_t test_shots[16]; int n_test_shots = emu_parse_shots(getenv("MYSPEC_SHOTS"), test_shots, 16);
    const char *quit_env = getenv("MYSPEC_QUIT_FRAME");
    int test_quit_frame = quit_env ? atoi(quit_env) : -1;
    int emu_frame = 0;
    const char *num_lo = "1234567890";
    const char *num_hi = "!@#$%^&*()";
    // Р™Р¦РЈРљР•Рќ -> CP866
    const uint8_t ru_map_lo[26] = {
        228,168,225,162,227,160,175,224,232,174,171,164,236,226,233,167,
        169,170,235,165,163,172,230,231,173,239
    };
    const uint8_t ru_map_hi[26] = {
        148,136,145,130,147,128,143,144,152,142,139,132,156,146,153,135,
        137,138,155,133,131,140,150,151,141,159
    };

    while(run){
        for(int ti=0; ti<n_test_keys; ti++)
            if(test_keys[ti].frame == emu_frame) kpush((uint8_t)test_keys[ti].key);
        while(SDL_PollEvent(&e)){
            if(e.type==SDL_QUIT) run=0; else if(e.type==SDL_CONTROLLERDEVICEADDED || e.type==SDL_CONTROLLERDEVICEREMOVED) scan_controllers();
            else if(e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_SIZE_CHANGED) (void)w;
            else if(e.type==SDL_MOUSEMOTION || e.type==SDL_MOUSEBUTTONDOWN || e.type==SDL_MOUSEBUTTONUP){
                int wx = (e.type==SDL_MOUSEMOTION) ? e.motion.x : e.button.x;
                int wy = (e.type==SDL_MOUSEMOTION) ? e.motion.y : e.button.y;
                // РџРµСЂРµСЃС‡С‘С‚ РёР· РѕРєРЅР° 1056x816 (704x544 СЃ Р±РѕСЂРґСЋСЂРѕРј 32px) РІ 640x480
                int b_off = (io[0x934] & 2) ? 0 : 32;
                int mx = wx - b_off;
                int my = wy - b_off;
                if(mx < 0) mx = 0; if(mx > 639) mx = 639;
                if(my < 0) my = 0; if(my > 479) my = 479;
                w16(io, 0x904, (uint16_t)mx);
                w16(io, 0x906, (uint16_t)my);
                uint32_t bstate = SDL_GetMouseState(NULL, NULL);
                uint8_t mb = 0;
                if(bstate & SDL_BUTTON(SDL_BUTTON_LEFT)) mb |= 1;
                if(bstate & SDL_BUTTON(SDL_BUTTON_RIGHT)) mb |= 2;
                if(bstate & SDL_BUTTON(SDL_BUTTON_MIDDLE)) mb |= 4;
                io[0x901] = mb;
                // РђРІС‚Рѕ-РѕР±РЅРѕРІР»РµРЅРёРµ РєРѕРѕСЂРґРёРЅР°С‚ Р°РїРїР°СЂР°С‚РЅРѕРіРѕ СЃРїСЂР°Р№С‚Р° в„–63 (РµСЃР»Рё РІРєР»СЋС‡С‘РЅ)
                uint32_t s63 = 0x500 + 63 * 8;
                if((io[s63 + 5] & 1) || (io[s63 + 6] & 1)){
                    w16(io, s63 + 0, (uint16_t)mx);
                    w16(io, s63 + 2, (uint16_t)my);
                }
            }
            else if(e.type==SDL_KEYDOWN){ 
                SDL_Scancode sc = e.key.keysym.scancode;
                const uint8_t *ks = SDL_GetKeyboardState(NULL);

                int sh = ks[SDL_SCANCODE_LSHIFT] || ks[SDL_SCANCODE_RSHIFT] || ((e.key.keysym.mod & KMOD_SHIFT)!=0);
                int ctrl = ks[SDL_SCANCODE_LCTRL] || ks[SDL_SCANCODE_RCTRL] || ((e.key.keysym.mod & KMOD_CTRL)!=0);
                int alt = ks[SDL_SCANCODE_LALT] || ks[SDL_SCANCODE_RALT] || ((e.key.keysym.mod & KMOD_ALT)!=0);
                if((sc==SDL_SCANCODE_RETURN || sc==SDL_SCANCODE_KP_ENTER) && alt){
                    uint32_t fl = SDL_GetWindowFlags(w);
                    if (fl & SDL_WINDOW_FULLSCREEN_DESKTOP) SDL_SetWindowFullscreen(w, 0);
                    else SDL_SetWindowFullscreen(w, SDL_WINDOW_FULLSCREEN_DESKTOP);
                }
                else if((sc==SDL_SCANCODE_BACKSPACE && ctrl) || (sc==SDL_SCANCODE_F11 && ctrl) || sc==SDL_SCANCODE_PAUSE){ do_hw_reset(); }
                else if(sc==SDL_SCANCODE_F11){ m68k_set_irq(7); }
                else if(sc==SDL_SCANCODE_F9){
                    FILE *pf=fopen("emu/paste.bas","rb");
                    if(pf){ int ch; while((ch=fgetc(pf))!=EOF){ if(ch==10)kpush(13); else if(ch>=32&&ch<127)kpush(ch); } fclose(pf); }
                }
                else if(sc==SDL_SCANCODE_F1 || sc==SDL_SCANCODE_INSERT || sc==SDL_SCANCODE_SCROLLLOCK ||
                        ((sc==SDL_SCANCODE_LSHIFT || sc==SDL_SCANCODE_RSHIFT) && alt) ||
                        ((sc==SDL_SCANCODE_LALT || sc==SDL_SCANCODE_RALT) && sh)){
                    ru_layout = !ru_layout;
                    SDL_SetWindowTitle(w, ru_layout ? "MySpectrum68 [RU]  |  Ctrl+BkSp: RESET  |  F11: NMI" : "MySpectrum68 [EN]  |  Ctrl+BkSp: RESET  |  F11: NMI");
                }
                else if(sc==SDL_SCANCODE_F8){
                    int cw = 1408, ch = 1088; SDL_GetWindowSize(w, &cw, &ch);
                    if (cw == 1408) SDL_SetWindowSize(w, 2112, 1632);
                    else if (cw == 2112) SDL_SetWindowSize(w, 704, 544);
                    else SDL_SetWindowSize(w, 1408, 1088);
                    (void)w;
                }
                else if(sc==SDL_SCANCODE_F2 || sc==SDL_SCANCODE_PAGEUP) kpush(21);
                else if(sc==SDL_SCANCODE_F3 || sc==SDL_SCANCODE_PAGEDOWN) kpush(22);
                else if(sc==SDL_SCANCODE_F6) kpush(23);
                else if(sc==SDL_SCANCODE_F7) kpush(24);
                else if(sc==SDL_SCANCODE_V && ctrl){
                    char *clip = SDL_GetClipboardText();
                    if(clip){
                        for(int i=0; clip[i]; i++){
                            if(clip[i]=='\r') continue;
                            kpush(clip[i]=='\n' ? 13 : (uint8_t)clip[i]);
                        }
                        SDL_free(clip);
                    }
                }
                else if(sc==SDL_SCANCODE_RETURN || sc==SDL_SCANCODE_KP_ENTER) kpush(13);
                else if(sc==SDL_SCANCODE_BACKSPACE) kpush(8);
                else if(sc==SDL_SCANCODE_TAB) kpush(sh ? 25 : 9);
                else if(sc==SDL_SCANCODE_ESCAPE) kpush(27);
                else if(sc==SDL_SCANCODE_UP) kpush(17);
                else if(sc==SDL_SCANCODE_DOWN) kpush(18);
                else if(sc==SDL_SCANCODE_LEFT) kpush(19);
                else if(sc==SDL_SCANCODE_RIGHT) kpush(20);
                else if(sc==SDL_SCANCODE_F5) kpush(9);
                else if(sc>=SDL_SCANCODE_A && sc<=SDL_SCANCODE_Z){
                    int idx = sc - SDL_SCANCODE_A;
                    if(ctrl) kpush(idx + 1);
                    else if(ru_layout) kpush(sh ? ru_map_hi[idx] : ru_map_lo[idx]);
                    else kpush(sh ? ('A'+idx) : ('a'+idx));
                }
                else if(sc>=SDL_SCANCODE_1 && sc<=SDL_SCANCODE_0){
                    if(ru_layout && sh){ const char *rnum = "!\"в„–;%:?*()"; kpush(sc==SDL_SCANCODE_6?':':(sc==SDL_SCANCODE_7?'?':(sc==SDL_SCANCODE_4?';':(sc==SDL_SCANCODE_2?'"':num_hi[sc-SDL_SCANCODE_1])))); }
                    else kpush(sh ? num_hi[sc-SDL_SCANCODE_1] : num_lo[sc-SDL_SCANCODE_1]);
                }
                else if(sc==SDL_SCANCODE_SPACE) kpush(' ');
                else if(sc==SDL_SCANCODE_EQUALS) kpush(sh?'+':'=');
                else if(sc==SDL_SCANCODE_MINUS) kpush(sh?'_':'-');
                else if(sc==SDL_SCANCODE_SLASH) kpush(ru_layout ? (sh?',':'.') : (sh?'?':'/'));
                else if(sc==SDL_SCANCODE_BACKSLASH) kpush(sh?'|':'\\');
                else if(sc==SDL_SCANCODE_SEMICOLON) kpush(ru_layout ? (sh?134:166) : (sh?':':';'));
                else if(sc==SDL_SCANCODE_APOSTROPHE) kpush(ru_layout ? (sh?157:237) : (sh?'"':'\''));
                else if(sc==SDL_SCANCODE_COMMA) kpush(ru_layout ? (sh?129:161) : (sh?'<':','));
                else if(sc==SDL_SCANCODE_PERIOD) kpush(ru_layout ? (sh?158:238) : (sh?'>':'.'));
                else if(sc==SDL_SCANCODE_LEFTBRACKET) kpush(ru_layout ? (sh?149:229) : (sh?'{':'['));
                else if(sc==SDL_SCANCODE_RIGHTBRACKET) kpush(ru_layout ? (sh?154:234) : (sh?'}':']'));
                else if(sc==SDL_SCANCODE_GRAVE) kpush(ru_layout ? (sh?240:241) : (sh?'~':'`'));
            }
        }
        const uint8_t *ks = SDL_GetKeyboardState(NULL);
        {
            uint8_t m1 = io[0x935], m2 = io[0x936];
            uint16_t j1 = ((m1 == 0 || m1 == 1) ? read_pad_hw(0) : 0) | ((m1 != 1) ? read_kbd_joy(ks, m1) : 0);
            uint16_t j2 = ((m2 == 0 || m2 == 1) ? read_pad_hw(1) : 0) | ((m2 >= 2) ? read_kbd_joy(ks, m2) : 0);
            w16(io, 0x930, j1);
            w16(io, 0x932, j2);
        }
        const uint8_t *_ks_unused = ks;
        uint8_t pad = 0;
        if (ks[SDL_SCANCODE_LEFT]  || ks[SDL_SCANCODE_A]) pad |= 1;
        if (ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D]) pad |= 2;
        if (ks[SDL_SCANCODE_UP]    || ks[SDL_SCANCODE_W]) pad |= 4;
        if (ks[SDL_SCANCODE_DOWN]  || ks[SDL_SCANCODE_S]) pad |= 8;
        if (ks[SDL_SCANCODE_SPACE] || ks[SDL_SCANCODE_RETURN]) pad |= 16;
        io[0x902] = pad;
        uint32_t fcnt = r32(io, 0x28) + 1;
w32(io, 0x28, fcnt);
w32(io, 0x0C, fcnt);
{
static time_t last_rt = 0;
time_t now_rt = time(NULL);
if (now_rt != last_rt) {
last_rt = now_rt;
struct tm *lt = localtime(&now_rt);
if (lt) {
w16(io, 0x940, (uint16_t)(lt->tm_year + 1900));
io[0x942] = (uint8_t)(lt->tm_mon + 1);
io[0x943] = (uint8_t)lt->tm_mday;
io[0x944] = (uint8_t)lt->tm_hour;
io[0x945] = (uint8_t)lt->tm_min;
io[0x946] = (uint8_t)lt->tm_sec;
io[0x947] = (uint8_t)lt->tm_wday;
}
}
}
        int cyc=0; cpu_yield=0; while(cyc<12000000 && !cpu_yield) cyc+=m68k_execute(200);
        uint16_t bf = snd_r16(0x702); if(bf > 0){ bf--; io[0x702]=bf>>8; io[0x703]=bf&0xFF; if(bf==0){ io[0x700]=0; io[0x701]=0; } }
        uint32_t vb=r32(io,0);
        uint8_t bc=io[4]&15; uint8_t st=io[5];
        uint32_t bcol=r32(io,0x100+bc*4);
        uint32_t pal[256];
        for(int i=0;i<256;i++) pal[i]=r32(io,0x100+i*4);
        for(int y=0;y<544;y++){
            uint32_t row_bc = bcol;
            if(st==1) row_bc = ((y>>3)&1) ? 0x0000D7D7 : 0x00D70000;
            else if(st==2) row_bc = ((y>>2)&1) ? 0x00D7D700 : 0x000000D7;
            uint32_t *dst = &px[y*704];
            if(y<32 || y>=512){
                for(int x=0;x<704;x++) dst[x]=row_bc;
            } else {
                for(int x=0;x<32;x++) dst[x]=row_bc;
                int wide = (io[0x934] & 8) != 0;
                uint32_t scr_x = wide ? (r16(io, 0x08) & 1023U) : (r16(io, 0x08) % 640U);
                uint32_t scr_y = wide ? (r16(io, 0x0A) & 511U)  : (r16(io, 0x0A) % 480U);
                uint32_t sy = wide ? (((uint32_t)(y - 32) + scr_y) & 511U) : (((uint32_t)(y - 32) + scr_y) % 480U);
                uint32_t stride = wide ? 1024U : 640U;
                uint32_t row_base = vb + sy * stride;
                if (row_base >= 0x100000 && row_base + stride <= 0x600000) {
                    const uint8_t *src = &ram[row_base - 0x100000];
                    if (wide) {
                        for (uint32_t x = 0; x < 640; x++) dst[32 + x] = pal[src[(x + scr_x) & 1023U]];
                    } else {
                        for (uint32_t x = 0; x < 640; x++) dst[32 + x] = pal[src[(x + scr_x) % 640U]];
                    }
                }
 for(int x=672;x<704;x++) dst[x]=row_bc;
            }
        }
        emu_render_chunk_layer(px);
        for(int s=63; s>=0; s--){
            uint32_t sa = 0x500 + s*8;
            uint8_t attr = io[sa+5];
            if(!(attr & 1)) continue;
            int16_t sx = (int16_t)r16(io, sa);
            int16_t sy = (int16_t)r16(io, sa+2);
            uint8_t pat = io[sa+4];
            int sz = (attr & 2) ? 32 : 16;
            for(int dy=0; dy<sz; dy++){
                int py_scr = sy + dy;
                if(py_scr < 0 || py_scr >= 480) continue;
                int src_y = (attr & 2) ? (dy >> 1) : dy;
                if(attr & 8) src_y = 15 - src_y;
                for(int dx=0; dx<sz; dx++){
                    int px_scr = sx + dx;
                    if(px_scr < 0 || px_scr >= 640) continue;
                    int src_x = (attr & 2) ? (dx >> 1) : dx;
                    if(attr & 4) src_x = 15 - src_x;
                    uint8_t b4 = ram[0xE0000 + pat*128 + src_y*8 + (src_x >> 1)];
                    uint8_t c = (src_x & 1) ? (b4 & 0x0F) : (b4 >> 4);

                    if(c != 0) px[(py_scr+32)*704 + (px_scr+32)] = r32(io, 0x100 + c*4);
                }
            }
        }
        
        uint8_t tmode = io[0x07] & 7;
        uint8_t t_sz = tmode & 3;
        uint8_t t_tr = (tmode >> 2) & 1;
        if (t_sz != 0) {
            for (int py_scr = 0; py_scr < 480; py_scr++) {
                for (int px_scr = 0; px_scr < 640; px_scr++) {
                    int col = (t_sz == 3) ? (px_scr >> 4) : (px_scr >> 3);
                    int row = (t_sz == 2) ? (py_scr >> 3) : (py_scr >> 4);
                    int stride = (t_sz == 3) ? 40 : 80;
                    uint16_t cell = emu_text_ram[row * stride + col];
                    uint8_t ch = cell & 0xFF;
                    uint8_t fg = (cell >> 8) & 0x0F;
                    uint8_t bg = (cell >> 12) & 0x0F;
                    int gx = (t_sz == 3) ? ((px_scr >> 1) & 7) : (px_scr & 7);
                    uint8_t fbyte = (t_sz == 1) ? font16[ch][py_scr & 15] :
                                    (t_sz == 2) ? font8[ch][py_scr & 7] : font8[ch][(py_scr >> 1) & 7];
                    int bit_on = (fbyte & (0x80 >> gx)) != 0;
                    if (!t_tr || bit_on) {
                        uint8_t cidx = bit_on ? fg : bg;
                        px[(py_scr + 32) * 704 + (px_scr + 32)] = r32(io, 0x100 + cidx * 4);
                    }
                }
            }
        }

        uint8_t cfg_v = io[0x934];
        if (cfg_v != last_cfg_video) {
            last_cfg_video = cfg_v;
            int no_border = (cfg_v & 2) != 0;
            SDL_RenderSetLogicalSize(ren, no_border ? 640 : 704, no_border ? 480 : 544);
            int want_fs = (cfg_v & 4) != 0;
            int is_fs = (SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0;
            if (want_fs != is_fs) SDL_SetWindowFullscreen(w, want_fs ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
            if (!want_fs) {
                int sc_mode = (cfg_v >> 3) & 3;
                int mul = (sc_mode == 1) ? 1 : (sc_mode == 2 ? 3 : 2);
                SDL_SetWindowSize(w, (no_border ? 640 : 704) * mul, (no_border ? 480 : 544) * mul);
            }
        }
        SDL_UpdateTexture(tex, NULL, px, 704 * 4);
        SDL_SetRenderDrawColor(ren, 12, 16, 28, 255);
        SDL_RenderClear(ren);
        SDL_Rect src_rc = (cfg_v & 2) ? (SDL_Rect){32, 32, 640, 480} : (SDL_Rect){0, 0, 704, 544};
        SDL_RenderCopy(ren, tex, &src_rc, NULL);
        if (cfg_v & 1) {
            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren, 0, 0, 0, 95);
            int lh = (cfg_v & 2) ? 480 : 544;
            int lw = (cfg_v & 2) ? 640 : 704;
            for (int sy = 0; sy < lh; sy += 2) SDL_RenderDrawLine(ren, 0, sy, lw, sy);
            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
        }
        draw_fullscreen_sidebars(ren, w, ru_layout);
        SDL_RenderPresent(ren);
        for(int ti=0; ti<n_test_shots; ti++)
            if(test_shots[ti].frame == emu_frame) emu_write_ppm(test_shots[ti].path, px, 704, 544);
        emu_frame++;
        if(test_quit_frame >= 0 && emu_frame >= test_quit_frame) run = 0;
        SDL_Delay(1);
    }
    SDL_Quit(); return 0;
}
