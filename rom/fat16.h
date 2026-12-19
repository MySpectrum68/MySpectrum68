#ifndef FAT16_H
#define FAT16_H
#include <stdint.h>

#define SD_LBA_HI  (*(volatile uint16_t *)0xF00950)
#define SD_LBA_LO  (*(volatile uint16_t *)0xF00952)
#define SD_CTRL    (*(volatile uint16_t *)0xF00954)
#define SD_BUF     ((volatile uint8_t *)0xF00C00)

static int sd_read_sec(uint32_t lba) {
    if (!(SD_CTRL & 2)) return 0;
    SD_LBA_HI = (uint16_t)(lba >> 16);
    SD_LBA_LO = (uint16_t)(lba & 0xFFFF);
    SD_CTRL = 1;
    for (uint32_t t = 0; t < 200000; t++) {
        if (!(SD_CTRL & 1)) return 1;
    }
    return 0;
}

static void fat16_to_83(const char *src, char out[11]) {
    for (int i = 0; i < 11; i++) out[i] = ' ';
    const char *p = src;
    while (*p == '/' || *p == '\\') p++;
    int i = 0;
    while (*p && *p != '.' && i < 8) {
        char c = *p++;
        if (c >= 'a' && c <= 'z') c -= 32;
        out[i++] = c;
    }
    while (*p && *p != '.') p++;
    if (*p == '.') {
        p++;
        i = 8;
        while (*p && i < 11) {
            char c = *p++;
            if (c >= 'a' && c <= 'z') c -= 32;
            out[i++] = c;
        }
    }
}

static uint16_t rd16le(const volatile uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t rd32le(const volatile uint8_t *p) { return (uint32_t)rd16le(p) | ((uint32_t)rd16le(p+2) << 16); }

static uint32_t fat16_load_file(const char *name, uint8_t *dst, uint32_t max_len) {
    if (!sd_read_sec(0)) return 0xFFFFFFFF;
    uint32_t part_lba = 0;
    if (SD_BUF[0] != 0xEB && SD_BUF[0] != 0xE9) {
        part_lba = rd32le(SD_BUF + 0x1C6);
        if (!sd_read_sec(part_lba)) return 0xFFFFFFFF;
    }
    uint16_t bps = rd16le(SD_BUF + 11);
    uint8_t  spc = SD_BUF[13];
    uint16_t rsvd = rd16le(SD_BUF + 14);
    uint8_t  nfats = SD_BUF[16];
    uint16_t root_ents = rd16le(SD_BUF + 17);
    uint32_t fatsz = rd16le(SD_BUF + 22);
    int is_fat32 = 0;
    uint32_t root_clus = 2;
    if (fatsz == 0) {
        fatsz = rd32le(SD_BUF + 36);
        root_clus = rd32le(SD_BUF + 44);
        is_fat32 = 1;
    }
    if (bps != 512 || spc == 0 || fatsz == 0) return 0xFFFFFFFF;

    uint32_t fat_lba  = part_lba + rsvd;
    uint32_t root_secs = is_fat32 ? spc : (((uint32_t)root_ents * 32 + 511) / 512);
    uint32_t root_lba = is_fat32 ? (fat_lba + (uint32_t)nfats * fatsz + (root_clus - 2) * spc)
                                 : (fat_lba + (uint32_t)nfats * fatsz);
    uint32_t data_lba = is_fat32 ? (fat_lba + (uint32_t)nfats * fatsz)
                                 : (root_lba + root_secs);

    char target[11];
    fat16_to_83(name, target);

    uint16_t clus = 0;
    uint32_t fsize = 0;
    int found = 0;

    for (uint32_t s = 0; s < root_secs && !found; s++) {
        if (!sd_read_sec(root_lba + s)) return 0xFFFFFFFF;
        for (int e = 0; e < 16; e++) {
            const volatile uint8_t *ent = SD_BUF + e * 32;
            if (ent[0] == 0x00) { s = root_secs; break; }
            if (ent[0] == 0xE5 || (ent[11] & 0x08)) continue;
            int match = 1;
            for (int k = 0; k < 11; k++) if (ent[k] != (uint8_t)target[k]) { match = 0; break; }
            if (match) {
                clus = rd16le(ent + 26);
                fsize = rd32le(ent + 28);
                found = 1;
                break;
            }
        }
    }
    if (!found) return 0xFFFFFFFF;
    if (fsize > max_len) fsize = max_len;

    uint32_t copied = 0;
    while (clus >= 2 && clus < 0xFFF8 && copied < fsize) {
        uint32_t lba = data_lba + (uint32_t)(clus - 2) * spc;
        for (uint8_t i = 0; i < spc && copied < fsize; i++) {
            if (!sd_read_sec(lba + i)) return 0xFFFFFFFF;
            uint32_t chunk = fsize - copied;
            if (chunk > 512) chunk = 512;
            for (uint32_t b = 0; b < chunk; b++) dst[copied + b] = SD_BUF[b];
            copied += chunk;
        }
        if (is_fat32) {
            uint32_t fat_sec = fat_lba + (clus / 128);
            uint32_t fat_off = (clus % 128) * 4;
            if (!sd_read_sec(fat_sec)) break;
            uint32_t nxt = rd32le(SD_BUF + fat_off) & 0x0FFFFFFFUL;
            if (nxt >= 0x0FFFFFF8UL) break;
            clus = (uint16_t)nxt;
        } else {
            uint32_t fat_sec = fat_lba + (clus / 256);
            uint32_t fat_off = (clus % 256) * 2;
            if (!sd_read_sec(fat_sec)) break;
            clus = rd16le(SD_BUF + fat_off);
        }
    }
    return copied;
}

static uint32_t fat16_list_dir(char *out_buf, uint32_t max_bytes) {
    if (!sd_read_sec(0)) { out_buf[0] = 0; return 0; }
    uint32_t part_lba = 0;
    if (SD_BUF[0] != 0xEB && SD_BUF[0] != 0xE9) {
        part_lba = rd32le(SD_BUF + 0x1C6);
        if (!sd_read_sec(part_lba)) { out_buf[0] = 0; return 0; }
    }
    uint8_t  spc = SD_BUF[13];
    uint16_t rsvd = rd16le(SD_BUF + 14);
    uint8_t  nfats = SD_BUF[16];
    uint16_t root_ents = rd16le(SD_BUF + 17);
    uint32_t fatsz = rd16le(SD_BUF + 22);
    uint32_t root_lba, root_secs;
    if (fatsz == 0) {
        fatsz = rd32le(SD_BUF + 36);
        uint32_t root_clus = rd32le(SD_BUF + 44);
        root_lba = part_lba + rsvd + (uint32_t)nfats * fatsz + (root_clus - 2) * spc;
        root_secs = spc;
    } else {
        root_lba = part_lba + rsvd + (uint32_t)nfats * fatsz;
        root_secs = ((uint32_t)root_ents * 32 + 511) / 512;
    }

    uint32_t pos = 0;
    for (uint32_t s = 0; s < root_secs; s++) {
        if (!sd_read_sec(root_lba + s)) break;
        for (int e = 0; e < 16; e++) {
            const volatile uint8_t *ent = SD_BUF + e * 32;
            if (ent[0] == 0x00) { out_buf[pos] = 0; return pos; }
            if (ent[0] == 0xE5 || (ent[11] & 0x08)) continue;
            if (pos + 20 >= max_bytes) { out_buf[pos] = 0; return pos; }
            for (int k = 0; k < 8; k++) if (ent[k] != ' ') out_buf[pos++] = ent[k];
            if (ent[8] != ' ') {
                out_buf[pos++] = '.';
                for (int k = 8; k < 11; k++) if (ent[k] != ' ') out_buf[pos++] = ent[k];
            }
            out_buf[pos++] = '\n';
        }
    }
    out_buf[pos] = 0;
    return pos;
}
#endif

