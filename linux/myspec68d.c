#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/mman.h>
#include <sys/stat.h>

#define LWH2F_BASE 0xFF200000UL
#define DDR_BASE   0x20000000UL

static volatile uint16_t *fpga_io;
static volatile uint8_t  *fpga_ddr;

static void write_ext16(uint16_t addr, uint16_t val) { fpga_io[addr >> 1] = val; }
static uint16_t read_ext16(uint16_t addr) { return fpga_io[addr >> 1]; }

int main(void) {
    int fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (fd < 0) { perror("open /dev/mem"); return 1; }

    fpga_io  = (volatile uint16_t *)mmap(NULL, 0x10000, PROT_READ | PROT_WRITE, MAP_SHARED, fd, LWH2F_BASE);
    fpga_ddr = (volatile uint8_t  *)mmap(NULL, 0x800000, PROT_READ | PROT_WRITE, MAP_SHARED, fd, DDR_BASE);
    if (fpga_io == MAP_FAILED || fpga_ddr == MAP_FAILED) { perror("mmap"); return 1; }

    const char *base_dir = "/media/fat/games/MySpectrum68/programm";
    mkdir("/media/fat/games/MySpectrum68", 0755);
    mkdir(base_dir, 0755);

    while (1) {
        uint16_t cmd = read_ext16(0x091C);
        if (cmd != 0 && cmd != 0x00FF) {
            uint32_t ptr = ((uint32_t)read_ext16(0x0914) << 16) | read_ext16(0x0916);
            uint32_t len = ((uint32_t)read_ext16(0x0918) << 16) | read_ext16(0x091A);
            char fname[128] = {0};
            for (int i = 0; i < 64; i++) {
                uint16_t w = read_ext16(0x0E00 + i * 2);
                fname[i*2] = (char)(w >> 8);
                fname[i*2+1] = (char)(w & 0xFF);
            }
            fname[127] = 0;
            const char *clean = fname;
            while (*clean == '/' || *clean == '\\') clean++;

            char fullpath[256];
            snprintf(fullpath, sizeof(fullpath), "%s/%s", base_dir, clean);

            if (cmd == 2) {
                FILE *f = fopen(fullpath, "rb");
                if (!f) {
                    DIR *d = opendir(base_dir);
                    if (d) {
                        struct dirent *de;
                        while ((de = readdir(d))) {
                            if (strcasecmp(de->d_name, clean) == 0) {
                                snprintf(fullpath, sizeof(fullpath), "%s/%s", base_dir, de->d_name);
                                f = fopen(fullpath, "rb");
                                break;
                            }
                        }
                        closedir(d);
                    }
                }
                if (f) {
                    fseek(f, 0, SEEK_END);
                    long sz = ftell(f);
                    fseek(f, 0, SEEK_SET);
                    uint32_t off = (ptr >= 0x100000) ? (ptr - 0x100000) : 0x0A0100;
                    size_t rd = fread((void *)(fpga_ddr + off), 1, (size_t)sz, f);
                    fclose(f);
                    write_ext16(0x0918, (uint16_t)(rd >> 16));
                    write_ext16(0x091A, (uint16_t)(rd & 0xFFFF));
                } else {
                    write_ext16(0x0918, 0xFFFF);
                    write_ext16(0x091A, 0xFFFF);
                }
            } else if (cmd == 1) {
                FILE *f = fopen(fullpath, "wb");
                if (f) {
                    uint32_t off = (ptr >= 0x100000) ? (ptr - 0x100000) : 0x0A0100;
                    fwrite((const void *)(fpga_ddr + off), 1, len, f);
                    fclose(f);
                }
            } else if (cmd == 3) {
                DIR *d = opendir(base_dir);
                char *out = (char *)(fpga_ddr + 0x0A0100);
                uint32_t pos = 0;
                if (d) {
                    struct dirent *de;
                    while ((de = readdir(d))) {
                        if (de->d_name[0] == '.') continue;
                        int n = snprintf(out + pos, 64000 - pos, "%s\n", de->d_name);
                        if (n > 0) pos += n;
                    }
                    closedir(d);
                }
                out[pos] = 0;
                write_ext16(0x0918, (uint16_t)(pos >> 16));
                write_ext16(0x091A, (uint16_t)(pos & 0xFFFF));
            } else if (cmd == 4) {
                remove(fullpath);
            } else if (cmd == 6) {
                mkdir(fullpath, 0755);
            } else if (cmd == 7) {
                char newpath[256];
                snprintf(newpath, sizeof(newpath), "%s/%s", base_dir, (const char *)(fpga_ddr + 0x0A0000));
                rename(fullpath, newpath);
            }
            write_ext16(0x091C, 0x00FF);
        }
        usleep(1000);
    }
    return 0;
}
