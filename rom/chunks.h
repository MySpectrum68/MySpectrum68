#ifndef MYSPECTRUM_CHUNKS_H
#define MYSPECTRUM_CHUNKS_H

/*
 * Background chunk layer API (MySpectrum68, first model in the PC emulator).
 *
 * Register window: 0xF00B00..0xF00B17 (u16/u32 big-endian MMIO)
 *
 *   +0x00 u16 CHUNK_CTRL       bit0       enable
 *                              bit1       color 0 is transparent (VRAM below shows)
 *                              bits4:2    size code: 0=16, 1=32, 2=64, 3=128, 4=256 px
 *   +0x04 u16 CHUNK_SCROLL_X   world X scroll in pixels (wraps by world width)
 *   +0x06 u16 CHUNK_SCROLL_Y   world Y scroll in pixels (wraps by world height)
 *   +0x08 u32 CHUNK_MAP_BASE   address of chunk map (array of u16 entries)
 *   +0x0C u32 CHUNK_DEF_BASE   address of chunk definitions (array of u16 metatile indices)
 *   +0x10 u32 CHUNK_META_BASE  address of metatile pixel data
 *   +0x14 u16 CHUNK_MAP_W      chunk map width in chunks (power of two)
 *   +0x16 u16 CHUNK_MAP_H      chunk map height in chunks (power of two)
 *
 * Data formats:
 *   Metatile: 16x16 pixels, 4bpp packed, 8 bytes per row, 128 bytes total.
 *             High nibble of a byte = even X, low nibble = odd X.
 *   Chunk:    cells = 1 << size_code; cells*cells u16 metatile indices,
 *             row-major. Chunk definition N is selected by map entry N+1.
 *   Map:      map_w*map_h u16 entries, row-major. Entry 0 = empty (transparent);
 *             entry N>0 = chunk definition N-1.
 *
 * World size in pixels = MAP_W * (16 << size_code) by MAP_H * (16 << size_code).
 * A map of 1024x512 px has MAP_W=64,32,16,8,4 and MAP_H=32,16,8,4,2 for
 * size codes 0..4. MAP_W and MAP_H must be powers of two (the renderer scrolls
 * by wrapping the map).
 *
 * All data bases must point into extended DDR RAM (e.g. 0x200000..0x4FFFFF),
 * not into VRAM/SRAM/stack. The chunk layer is drawn over the linear VRAM
 * background, below OAM sprites and the hardware text overlay.
 */

#include <stdint.h>

#define CHUNK_REG_BASE      0xF00B00UL
#define CHUNK_CTRL          (*(volatile uint16_t *)(CHUNK_REG_BASE + 0x00))
#define CHUNK_SCROLL_X      (*(volatile uint16_t *)(CHUNK_REG_BASE + 0x04))
#define CHUNK_SCROLL_Y      (*(volatile uint16_t *)(CHUNK_REG_BASE + 0x06))
#define CHUNK_MAP_BASE      (*(volatile uint32_t *)(CHUNK_REG_BASE + 0x08))
#define CHUNK_DEF_BASE      (*(volatile uint32_t *)(CHUNK_REG_BASE + 0x0C))
#define CHUNK_META_BASE     (*(volatile uint32_t *)(CHUNK_REG_BASE + 0x10))
#define CHUNK_MAP_W         (*(volatile uint16_t *)(CHUNK_REG_BASE + 0x14))
#define CHUNK_MAP_H         (*(volatile uint16_t *)(CHUNK_REG_BASE + 0x16))

#define CHUNK_CTRL_ENABLE          0x0001u
#define CHUNK_CTRL_COLOR0_TRANSP   0x0002u
#define CHUNK_CTRL_SIZE_MASK       0x001Cu
#define CHUNK_CTRL_SIZE(code)      ((uint16_t)(((uint16_t)(code) & 7u) << 2))

#define CHUNK_SIZE_16   0u
#define CHUNK_SIZE_32   1u
#define CHUNK_SIZE_64   2u
#define CHUNK_SIZE_128  3u
#define CHUNK_SIZE_256  4u

#define CHUNK_META_BYTES    128u
#define CHUNK_META_STRIDE   128u

static void chunk_layer_disable(void) {
    CHUNK_CTRL = 0;
}

static void chunk_layer_set_scroll(uint16_t x, uint16_t y) {
    CHUNK_SCROLL_X = x;
    CHUNK_SCROLL_Y = y;
}

static void chunk_layer_configure(uint32_t map_base, uint16_t map_w, uint16_t map_h,
                                  uint32_t def_base, uint32_t meta_base,
                                  uint8_t size_code, uint8_t color0_transparent) {
    CHUNK_CTRL = 0;
    CHUNK_MAP_BASE = map_base;
    CHUNK_MAP_W = map_w;
    CHUNK_MAP_H = map_h;
    CHUNK_DEF_BASE = def_base;
    CHUNK_META_BASE = meta_base;
    CHUNK_SCROLL_X = 0;
    CHUNK_SCROLL_Y = 0;
    CHUNK_CTRL = (uint16_t)(CHUNK_CTRL_ENABLE |
                            CHUNK_CTRL_SIZE(size_code) |
                            (color0_transparent ? CHUNK_CTRL_COLOR0_TRANSP : 0u));
}

#endif
