#ifndef EMU_CHUNK_LAYER_H
#define EMU_CHUNK_LAYER_H

#include <stdint.h>

/* Render the background chunk layer into the 704x544 frame buffer.
 * The active 640x480 picture starts at (32, 32) inside px. */
void emu_render_chunk_layer(uint32_t *px);

#endif
