# MySpectrum68 (ALT-DOS 68) — Platform Architecture v0.15

## 1. Overview

MySpectrum68 (ALT-DOS 68) is a 16/32-bit Motorola 68000 (25 MHz) workstation and
gaming platform, implemented in two forms:

- a **desktop emulator** in C/SDL2 using the Musashi 68000 core (`emu/`);
- a **MiSTer FPGA core** for the Intel Cyclone V `5CSEBA6U23I7` (`fpga/`),
  using the TG68K CPU and the MiSTer framework.

The v0.15 release updates the ROM sources, adds the DDR-based boot-ROM loader
and the chunk background layer to the emulator, and brings the public
documentation in line with the real implementation state. The hardware bitstream
is **not** part of this release (see section 8).

## 2. Shared platform contract

- CPU: Motorola 68000, 24-bit address bus, big-endian.
- 128 KB Boot ROM at `0x000000..0x01FFFF` (always a 131 072-byte `boot.rom`).
- 128 KB system SRAM at `0x100000..0x11FFFF`, 32 KB stack at `0x1F8000..0x1FFFFF`.
- 300 KB chunky VRAM at `0x120000..0x16AFFF` (640×480, 4 bpp packed) plus a
  256-entry RGB palette (`0xF00100..0xF004FF`).
- Extended RAM at `0x170000..0x5FFFFF` for applications, caches and assets.
- Memory-mapped I/O at `0xF00000..0xF0FFFF`; TEXT_RAM at `0xF10000`.
- Video: 704×544 frame (640×480 active + 32 px border), 60 Hz; OAM sprites;
  hardware text overlay; scrolling; DMA blitter.
- The authoritative register map is [HARDWARE_SPEC.md](HARDWARE_SPEC.md).

### 2.1 Boot ROM

In v0.15 the ROM is never compiled into the FPGA fabric. On the FPGA, HPS streams
`boot.rom` from the SD card into DDR through `hps_io`; `rtl/bootrom_ddr.v` writes
the image to `0x000000..0x01FFFF` and holds the CPU in reset until loading
completes. On the emulator the file is loaded from `rom/boot.rom`. Without a ROM
file the system cannot start.

## 3. Desktop emulator (`emu/`)

- `emu.c` — 68000 bus, memory map, I/O handlers, SDL2 window and input, OAM and
  text-overlay rendering, DMA, network bridge, VHD sector access, AI bridge.
- `chunk_layer.c/.h` — background chunk/tile layer at `0xF00B00` (see
  [CHUNKS.md](CHUNKS.md)); emulator-only in v0.15.
- `Musashi/` — 68000 core and softfloat.
- `sound.h` — beeper and dual AY-3-8910 synthesis.
- `test_hooks.c/.h` — headless test hooks (`MYSPEC_KEYS`, `MYSPEC_SHOTS`,
  `MYSPEC_QUIT_FRAME`).

The emulator uses a flat 5 MB guest RAM (`0x100000..0x5FFFFF`), so it does not
reproduce the FPGA's window arbitration. It is the reference implementation for
ROM and application behaviour. It can be started from any directory: the binary
resolves the checkout root from `/proc/self/exe`, or from `MYSPEC_ROOT` if set.

The emulator has a full 8 192-word TEXT_RAM window, `VIDEO_BASE` and PAGE 1
support, a 1024×512 wide-scroll mode, general fill/copy DMA and the AY, network,
RTC and NVRAM registers. Build with `emu/build.sh`; run with `emu/start.sh`.

## 4. FPGA core (`fpga/`)

- `MySpectrum68.sv` — top level: CPU reset control, bus decoding, video/text/OAM,
  DMA, SD/VHD, OSD, boot-ROM DDR loader integration.
- `rtl/` — `video_68.v`, `vram_68.v`, `sysmem_68.v`, `oam_sprites.v`,
  `ddram_68.v`, `bootrom_ddr.v`, `kbd_68.v`, `trace_log_68.v`, `ram_68.v` (legacy),
  TG68K VHDL and PLL.
- `sys/` — MiSTer framework (HPS I/O, OSD, scaler, audio).
- `tb/` — testbenches for OAM and the DDR boot-ROM loader.
- `MySpectrum68.qsf` / `files.qip` — the boot ROM is no longer a BRAM/QIP ROM;
  `rom_68`, `boot_rom.hex` and the boot ROM MIFs are legacy and not part of the
  build.

The framework requires Quartus (the project is a Quartus 17.0 revision with
Cyclone V files) and the `sys/` directory that is now included in the repository.
Presence of `sys/` is required for the project to open at all.

## 5. System software (`rom/`)

- Classic Sinclair-style BASIC with graphics, sound, file I/O and a native
  M68000 compiler (`COMPILE`).
- Modern full-screen BASIC.
- OB-Navigator v2.0 file manager (`A:` disk and `T:` virtual tape).
- CatEye-68 text web browser, Meshtastic client, IRC and AI Studio bridges.
- The v0.15 ROM greets with a version string such as `v0.15 EMU/SD` or
  `v0.15 FPGA/SD`, depending on the detected platform.
- ROM audits and the fixes applied for v0.15 are documented in
  [ROM_AUDIT.md](ROM_AUDIT.md).

BIOS/ROM sources build with `rom/build.sh` (m68k-linux-gnu toolchain). The output
must be exactly 128 KB.

## 6. SDK, applications and storage

- `sdk/` — `altdos_sdk.h`, `sdk.ld`, `sdk_start.s`, `build_app.sh` and example
  applications (HELLO, JOYTEST, AYTRACK, NOTY, SCRIBE68). Applications link at
  `0x1C0000` (128 KB window) and are written to `disk/`.
- `disk/` — compiled `.BIN` applications, BASIC examples, `SYSTEM.CFG`, the AI
  bridge and `PROGRAMM/` (the folder the emulator lists as disk `A:`).
- `tape/` — `.TAP` images.
- `linux/` — `myspec68d` daemon source for the ARM side of the MiSTer board.

`disk/boot.vhd` is the 16 MB FAT16 disk image. It is intentionally not committed
(16 MB binary); the emulator opens it from `disk/boot.vhd` when present. The AI
configuration file `disk/ai/AI.CFG` is ignored by git; copy
`disk/ai/AI.CFG.example` to `disk/ai/AI.CFG` and fill in your own API settings.

## 7. Verification

- **Emulator:** builds cleanly with `emu/build.sh`; runs headless with
  `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy MYSPEC_QUIT_FRAME=<n>`.
- **ROM:** rebuilt to 131 072 bytes, `v0.15` string present.
- **RTL:** `iverilog -g2012` syntax check of the own modules, Verilator lint of the
  top level with HPS/TG68K stubs, OAM testbenches, and the new
  `tb_bootrom_ddr` (131 072 bytes, indices 0 and 1) pass in the working tree.
- **Not verified:** full Quartus Analysis/Fitter/Timing for the v0.15 RTL,
  M10K budget, DDR boot speed and real-hardware behaviour.

## 8. Release status and known gaps

- **No v0.15 bitstream.** The file `fpga/release/MySpectrum68.rbf` is the legacy
  v0.10 build and is kept only as a reference. It must not be presented or used
  as a v0.15 core. A new build requires a successful Quartus flow and hardware
  validation.
- The ROM boot testbench passes, but fitting and timing of the post-M10K design
  are unconfirmed (the audit's C1 remains open until a full Quartus run).
- Emulator/FPGA differences remain in OAM addressing and readback, slot 63,
  `VIDEO_BASE`/PAGE 1, `wide_scroll`, DMA, TEXT_RAM size, frame counters,
  AY/network/RTC/NVRAM and the chunk layer. See
  [CONSOLE_AUDIT.md](CONSOLE_AUDIT.md) and the compatibility table in
  [HARDWARE_SPEC.md](HARDWARE_SPEC.md).
- The v0.15 ROM does not change the game data files (Kolobok, external `.BIN`
  files are unchanged apart from the normal release rebuild).

## 9. Repository layout

```
rom/       ROM sources, linker script, build script and boot.rom
emu/       SDL2 emulator, Musashi, sound, chunk layer, test hooks
fpga/      Quartus project, RTL, MiSTer sys/, testbenches, legacy RBF
sdk/       C SDK, linker script and example applications
linux/     ARM bridge daemon source
hardware/  KiCad schematics, PCB and simulation testbenches
disk/      Compiled applications, BASIC examples, disk image (not committed)
tape/      Tape images
docs/      Architecture, hardware spec, audits, manuals, PDFs
```
