# MySpectrum68 (ALT-DOS 68) - Platform Architecture v0.10

## 1. Overview
MySpectrum68 (ALT-DOS 68) is a 16/32-bit Motorola 68000 (25 MHz) workstation and gaming platform implemented both as a MiSTer FPGA core (Intel Cyclone V 5CSEBA6U23I7) and as a cross-platform C/SDL2 desktop emulator (Musashi M68K).

## 2. FPGA Hardware Architecture (Cyclone V)
- CPU TG68K: MC68000 @ 25 MHz (16-bit external data bus, 24-bit address bus 16 MB).
- Video-68 + VRAM-68 + OAM-Sprites:
 - Chunky graphics layer (0x120000..0x16AFFF): linear 640x480 4bpp (16 colors from 24-bit RGB palette 0xF00100..0xF004FF).
 - Hardware text-attribute overlay (TEXT_RAM, 0xF10000..0xF11FFF): supports 8x16 (80x30), 8x8 (80x60), and 16x16 (40x30) modes with optional transparent background (BG=0).
 - Hardware pixel scrolling: SCROLL_X (0xF00008) and SCROLL_Y (0xF0000A) wrap VRAM modulo 640x480 with zero CPU overhead.
 - OAM-Sprites: 64 hardware 16x16 sprites across the full 640px width plus hardware mouse cursor (slot 63).
 - Linear DMA Accelerator (0xF00010..0xF0001F): 50 MHz block fill and copy.
- TurboSound-68: Dual AY-3-8910 PSG chips (6 channels, 0xF00710 / 0xF00720) + 1-bit system beeper (0xF00700).
- Memory & Storage:
 - 128 KB Boot ROM (0x000000..0x01FFFF) with external SD boot.rom hot-loading.
 - 128 KB System RAM (0x100000..0x11FFFF) + 32 KB System Stack (0x1F8000..0x1FFFFF).
 - 4.6 MB DDR3 SDRAM (0x170000..0x5FFFFF) for user applications, browser cache, and game assets.
 - VHD disk controller (0xF00950..0xF00955, 0xF00C00..0xF00DFF) and EXT_BUS bridge (0xF00E00..0xF00FFF) for ARM Cortex-A9 Linux daemon myspec68d.

## 3. Software Ecosystem (boot.rom v0.10 & SDK)
- Bootloader & POST: self-test for TEXT_RAM, VRAM, SRAM, ROM FNV-1a checksum, and compact boot menu.
- OB-Navigator v2.0 (rom/boronul.h): dual-panel file manager supporting Disk A: and virtual [TAPE T:/PROGRAMM].
- Built-in Network Apps: CatEye-68 text web browser (rom/browser.h) and Meshtastic client (rom/mesh.h).
- On-board BASIC: Classic BASIC with native M68000 compiler (COMPILE) and full-screen Modern BASIC (rom/modern.h).
- External SDK (sdk/altdos_sdk.h): C library for standalone .BIN apps (SCRIBE68, AYTRACK, NOTY, PAINT, IRC, KOLOBOK, MARIO).
