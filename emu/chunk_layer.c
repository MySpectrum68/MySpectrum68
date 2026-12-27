#include <stdint.h>
#include "chunk_layer.h"

extern uint8_t ram[];
extern uint8_t io[];

static inline uint32_t rd32(const uint8_t *b, uint32_t a) {
    return ((uint32_t)b[a] << 24) | ((uint32_t)b[a + 1] << 16) |
           ((uint32_t)b[a + 2] << 8) | b[a + 3];
}
static inline uint16_t rd16(const uint8_t *b, uint32_t a) {
    return (uint16_t)((b[a] << 8) | b[a + 1]);
}

/* MMIO offsets from 0xF00B00. Keep in sync with rom/chunks.h. */
enum {
    CHUNK_CTRL      = 0xB00,
    CHUNK_SCROLL_X  = 0xB04,
    CHUNK_SCROLL_Y  = 0xB06,
    CHUNK_MAP_BASE  = 0xB08,
    CHUNK_DEF_BASE  = 0xB0C,
    CHUNK_META_BASE = 0xB10,
    CHUNK_MAP_W     = 0xB14,
    CHUNK_MAP_H     = 0xB16
};

static inline uint8_t chunk_ram8(uint32_t a) {
    if (a < 0x100000u || a >= 0x500000u) return 0;
    return ram[a - 0x100000u];
}
static inline uint16_t chunk_ram16(uint32_t a) {
    return ((uint16_t)chunk_ram8(a) << 8) | chunk_ram8(a + 1);
}

void emu_render_chunk_layer(uint32_t *px) {
    uint16_t ctrl = rd16(io, CHUNK_CTRL);
    if (!(ctrl & 1)) return;
    uint32_t sc = (ctrl >> 2) & 7;
    if (sc > 4) return;

    uint32_t chunk_px = 16u << sc;
    uint32_t cells = 1u << sc;
    uint32_t map_w = rd16(io, CHUNK_MAP_W);
    uint32_t map_h = rd16(io, CHUNK_MAP_H);
    if (!map_w || !map_h) return;

    uint32_t world_w = map_w * chunk_px;
    uint32_t world_h = map_h * chunk_px;
    uint32_t map_base = rd32(io, CHUNK_MAP_BASE);
    uint32_t def_base = rd32(io, CHUNK_DEF_BASE);
    uint32_t meta_base = rd32(io, CHUNK_META_BASE);
    uint32_t scx = rd16(io, CHUNK_SCROLL_X);
    uint32_t scy = rd16(io, CHUNK_SCROLL_Y);
    int transparent0 = (ctrl & 2) != 0;

    uint32_t pal[16];
    for (int i = 0; i < 16; i++) pal[i] = rd32(io, 0x100 + (uint32_t)i * 4);

    uint32_t sh = 4u + sc;
    for (int y = 0; y < 480; y++) {
        uint32_t wy = ((uint32_t)y + scy) % world_h;
        uint32_t cy = wy >> sh;
        uint32_t my = (wy & (chunk_px - 1u)) >> 4;
        uint32_t py = wy & 15u;
        uint32_t wx = scx % world_w;
        int x = 0;
        while (x < 640) {
            uint32_t cx = wx >> sh;
            uint32_t mx = (wx & (chunk_px - 1u)) >> 4;
            uint32_t col0 = wx & 15u;
            int run = 16 - (int)col0;
            if (x + run > 640) run = 640 - x;

            uint16_t ce = chunk_ram16(map_base +
                (((uint32_t)cy * map_w + cx) << 1));
            if (ce) {
                uint16_t me = chunk_ram16(def_base +
                    ((((uint32_t)(ce - 1) * cells * cells) + my * cells + mx) << 1));
                uint32_t row_addr = meta_base + ((uint32_t)me << 7) + (py << 3);
                uint32_t *dst = &px[(y + 32) * 704 + (x + 32)];
                for (int k = 0; k < run; k++) {
                    uint32_t col = col0 + k;
                    uint8_t b = chunk_ram8(row_addr + (col >> 1));
                    uint8_t c = (col & 1u) ? (b & 0x0Fu) : (b >> 4);
                    if (!transparent0 || c != 0) dst[k] = pal[c];
                }
            }
            x += run;
            wx += (uint32_t)run;
            if (wx >= world_w) wx -= world_w;
        }
    }
}
