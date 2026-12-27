# MySpectrum68 / ALT-DOS 68 — Hardware Specification (v0.15)

This is the authoritative memory-map and I/O contract for the v0.15 release.
It documents the **intended contract** and the known differences between the two
implementations. Details and evidence are in
[`docs/CONSOLE_AUDIT.md`](CONSOLE_AUDIT.md) and [`docs/ROM_AUDIT.md`](ROM_AUDIT.md).

> **FPGA build status (v0.15):** the v0.15 RTL (ROM booted from SD into DDR) passes
> `iverilog` elaboration of the own RTL, Verilator lint and the new boot-ROM
> testbench, but **Quartus has not been run** since the DDR changes. The published
> `fpga/release/MySpectrum68.rbf` is the legacy v0.10 bitstream and does **not**
> contain v0.15 features. Do not treat it as a v0.15 build.

## 1. Memory map (24-bit Motorola 68000 address bus)

| Range | Size | Contents | Emulator v0.15 | FPGA RTL v0.15 (unverified build) |
|---|---|---|---|---|
| `0x000000..0x01FFFF` | 128 KB | System Boot ROM (`boot.rom`, 65 536 × 16-bit words) | Loaded from `rom/boot.rom`; reads above the 128 KB image return 0 | Loaded from SD into DDR at reset through `hps_io`; CPU held in reset until loaded; no BRAM fallback |
| `0x020000..0x0FFFFF` | 896 KB | Reserved / expansion window | Reads 0 | Reserved |
| `0x100000..0x11FFFF` | 128 KB | System RAM: firmware `.data`/`.bss` and warm-boot `BiosConfig` (`0x11FE00..0x11FEFF`) | Backed by flat guest RAM | SRAM (M10K) |
| `0x120000..0x16AFFF` | 300 KB | VRAM PAGE 0: 640×480, 4 bpp packed, 16-colour palette (153 600 bytes used) | Backed by flat guest RAM | SRAM (M10K) |
| `0x170000..0x5FFFFF` | ~4.6 MB | Extended RAM (DDR3): application buffers, `.BIN` load area, browser cache, game assets | Flat guest RAM (`0x100000..0x5FFFFF` is one 5 MB array) | DDR3 SDRAM window; v0.15 corrects the address port to 23 bits (no more aliasing above `0x4FFFFF`) |
| `0x1F8000..0x1FFFFF` | 32 KB | System stack | Normal RAM in the flat array | SRAM (M10K), protected from DDR3 |
| `0xF00000..0xF0FFFF` | 64 KB | Memory-mapped I/O | Byte/word/long access into the I/O array | Decoded per register |
| `0xF10000..0xF11FFF` | 8 KB | TEXT_RAM, 4 096 × 16-bit cells (`[15:12]=BG, [11:8]=FG, [7:0]=char`) | **8 192 words** (`0xF10000..0xF13FFF`) | 4 096 words; mode 2 (80×60) overflows 4 096 cells |

Boot vectors: initial SSP = `0x001FFFFE`, Reset PC = `_start` (linked at
`0x00000080`), Level-7 autovector = `0x0000007C`. `boot.rom` is always exactly
131 072 bytes.

### 1.1 Boot procedure on FPGA

1. Place the current `rom/boot.rom` in the MiSTer game folder
   (`games/MySpectrum68/boot.rom`), or load it manually via OSD `F1,ROM`.
2. HPS streams the file through `hps_io`. `rtl/bootrom_ddr.v` assembles
   big-endian words and writes them to DDR physical addresses
   `0x000000..0x01FFFF`, pulling `ioctl_wait` while it writes.
3. The CPU stays in reset until the load finishes. Without `boot.rom` the
   CPU never leaves reset — there is no built-in ROM in v0.15.
4. Execution is from DDR with no instruction cache; the PC-relative
   performance impact has not yet been measured on hardware.

## 2. Video controller, text overlay and DMA (`0xF00000..0xF0001F`, `0xF00100..`)

| Address | Name | Access | Width | Description |
|---|---|---|---|---|
| `0xF00000` | `VIDEO_BASE` | R/W | 32-bit | Framebuffer base (firmware uses `0x120000`; PAGE 1 uses `0x220000`) |
| `0xF00004` | `BORDER_COLOR` | W | 8-bit (write as high byte of a 16-bit store) | Border colour index 0..15 |
| `0xF00005` | `TAPE_STRIPE` | W | 8-bit | Border activity stripes: 0=off, 1=pilot, 2=data blocks |
| `0xF00006` | `TEXT_MODE` | R/W | 16-bit | `[1:0]`: 0=off, 1=8×16 (80×30), 2=8×8 (80×60), 3=16×16 (40×30); bit 2=transparent background (colour 0) |
| `0xF00008` | `SCROLL_X` | W | 16-bit | Horizontal pixel scroll, wraps modulo 640 |
| `0xF0000A` | `SCROLL_Y` | W | 16-bit | Vertical pixel scroll, wraps modulo 480 |
| `0xF0000C` | `FRAME_CNT` | R | 16-bit | Low 16 bits of the 60 Hz frame counter |
| `0xF00028` | `FRAME_CNT32` | R | 32-bit | Full 32-bit 60 Hz frame counter |
| `0xF00010` | `DMA_SRC` | W | 32-bit | DMA source address |
| `0xF00014` | `DMA_DST` | W | 32-bit | DMA destination address |
| `0xF00018` | `DMA_LEN` | W | 32-bit | Transfer length in bytes |
| `0xF0001C` | `DMA_VAL` | W | 8-bit | Fill byte for mode 1 |
| `0xF0001E` | `DMA_MODE` | W / R | 8-bit | Write: 1=fill `DMA_DST` with `DMA_VAL`, 2=copy `DMA_SRC`→`DMA_DST`. Read: bit 1 = DMA disabled in MiSTer OSD |
| `0xF0001F` | `DMA_CTRL` | W / R | 8-bit | Write 1 = start; read bit 0 = busy |
| `0xF00100..0xF004FF` | `PALETTE_RAM` | R/W | 256 × 32-bit | 256-entry palette, `0x00RRGGBB` big-endian |
| `0xF00500..0xF006FF` | `OAM_RAM` | R/W | 64 × 8 bytes | Sprite table (`+0` X s16, `+2` Y s16, `+4` pattern 0..63, `+5` attr, `+6` visible). Attr: bit0 enable, bit1 32×32 (2× scaled pattern), bit2 H-flip, bit3 V-flip |
| `0xF00B00..0xF00B17` | `CHUNK_*` | R/W | block | Background chunk layer, emulator-only in v0.15 — see [`docs/CHUNKS.md`](CHUNKS.md) |

Notes:

- Sprite 63 is used as the mouse-cursor slot. The firmware/emulator treat it as
  an ordinary sprite; the FPGA top level drives it as a hardware cursor.
- Sprite patterns live at `0x1E0000` (64 × 128 bytes, 16×16 4bpp).
- Known differences: the emulator implements `VIDEO_BASE` and PAGE 1, the RTL
  does not. The emulator honours the `wide_scroll` 1024×512 mode via
  `CFG_VIDEO[3]`, the RTL does not, and `CFG_VIDEO[3..4]` are also used for
  window scale on the emulator side — see the console audit. The RTL has no
  `0xF0000C`/`0xF00028` and currently returns the frame counter at `0x08`/`0x0A`;
  the emulator returns scroll values there and updates `0x28` (the 16-bit view
  at `0x0C` is not reliably encoded). These are open compatibility issues.

## 3. Audio subsystem (`0xF00700..0xF0072F`)

| Address | Name | Access | Width | Description |
|---|---|---|---|---|
| `0xF00700` | `BEEP_FREQ` | W | 16-bit | System beeper frequency, Hz |
| `0xF00702` | `BEEP_LEN` | W | 16-bit | Beeper pulse duration, ms |
| `0xF00710..0xF0071F` | `AY1_REGS` | W | 16 × 8-bit | AY-3-8910 / YM2149F #1 registers R0..R15 |
| `0xF00720..0xF0072F` | `AY2_REGS` | W | 16 × 8-bit | AY-3-8910 / YM2149F #2 (TurboSound, 6 channels) |

The emulator implements both PSG chips and the beeper. The FPGA RTL v0.15
implements only the 1-bit beeper; AY registers and the network bridge are not
present in RTL.

## 4. Input, storage, network and system status (`0xF00900..0xF00FFF`)

| Address | Name | Access | Width | Description |
|---|---|---|---|---|
| `0xF00900` | `KEY_IN` | R | 8-bit | Keyboard FIFO character (0 = empty) |
| `0xF00901` | `MOUSE_BTN` | R | 8-bit | Mouse buttons: bit0 left, bit1 right, bit2 middle |
| `0xF00904` | `MOUSE_X` | R | 16-bit | Mouse X, 0..639 |
| `0xF00906` | `MOUSE_Y` | R | 16-bit | Mouse Y, 0..479 |
| `0xF00910` | `TAPE_NAME_PTR` | R/W | 32-bit | RAM pointer to ASCIIZ file name (typically `0x1A0000`) |
| `0xF00914` | `TAPE_BUF_PTR` | R/W | 32-bit | RAM data buffer pointer |
| `0xF00918` | `TAPE_LEN` | R/W | 32-bit | Transfer byte count / returned size (`0xFFFFFFFF` on error) |
| `0xF0091C` | `TAPE_CMD` | R/W | 16-bit | 1=save, 2=load, 3=list, 4=delete, 5=load image, 6=mkdir, 7=rename; status 1=busy, 0x00FF=done |
| `0xF0091F` | `DISK_DEV` | R/W | 8-bit | 0 = virtual tape (`T:`), 1 = disk/SD (`A:`) |
| `0xF00920..0xF0092F` | `NET_*` | R/W | block | Network bridge: `0x920` host ptr (u32), `0x924` port (u16), `0x926` buf ptr (u32), `0x92A` len/result (u32), `0x92E` status, `0x92F` command 1..8 (ping, TCP connect/send/recv/close, DNS, HTTP GET, ARP) |
| `0xF00930` | `JOY1_IN` | R | 16-bit | Joystick 1: bits 0..3 = right/left/down/up, 4..7 = A/B/X/Y, 8=Start, 9=Select, 10=L, 11=R |
| `0xF00932` | `JOY2_IN` | R | 16-bit | Joystick 2, same layout |
| `0xF00934` | `CFG_VIDEO` | R/W | 8-bit | bit0 scanlines, bit1 hide border, bit2 fullscreen, bits3..4 window scale (`0=2x, 1=1x, 2=3x`); `wide_scroll` also uses bit3 on the emulator — open conflict |
| `0xF00935` | `CFG_JOY1` | R/W | 8-bit | 0=Auto, 1=Gamepad, 2=Arrows, 3=QAOP, 4=WASD |
| `0xF00936` | `CFG_JOY2` | R/W | 8-bit | Same as `CFG_JOY1` |
| `0xF00940..0xF00947` | `RTC` | R | block | Year (u16), month, day, hour, minute, second, weekday |
| `0xF00950..0xF00953` | `SD_LBA` | W | 32-bit | VHD LBA split as high word at `0x950`, low word at `0x952` |
| `0xF00954` | `SD_CTRL` | W / R | 16-bit | Write 1 = transfer, 4 = write; read bit0 = busy, bit1 = mounted |
| `0xF00955` | `FPGA_ENV_STAT` | R | 8-bit | Low byte of the `0x954` read: `[7:5]=101` FPGA signature, `[4]=rom_from_sd`, `[1]=sd_mounted`, `[0]=sd_busy` |
| `0xF00A00..0xF00AFF` | `NVRAM` | R/W | 256 B | NVRAM (`0xAFE` last byte, `0xAFF` save trigger) |
| `0xF00C00..0xF00DFF` | `SD_BUF` | R/W | 512 B | VHD sector buffer |
| `0xF00E00..0xF00FFF` | `EXT_BUF` | R/W | 512 B | HPS/ARM daemon (`myspec68d`) filename and command bridge |

The emulator implements the AY chips, the network bridge, RTC, NVRAM and
`CFG_JOY1/2`. These registers are absent from the v0.15 FPGA RTL (see the console
audit). The VHD interface exists in both; the emulator serves it from
`disk/boot.vhd` when that file is present.

## 5. Compatibility summary (emulator vs FPGA RTL v0.15 sources)

| Area | Emulator | FPGA RTL |
|---|---|---|
| Boot ROM | `rom/boot.rom` | SD → DDR loader (no cache), Quartus not run |
| OAM readback / `SPCOL` | Yes | No (always false) |
| OAM slot 63 | Ordinary sprite + auto cursor move | Hardware cursor |
| `VIDEO_BASE`, PAGE 1 | Yes | No |
| `wide_scroll` 1024×512 | Yes | No |
| DMA | Fill/copy in flat 5 MB RAM | Limited source/destination, no VRAM→DDR |
| AY / network / RTC / NVRAM | Yes | No (beeper only) |
| TEXT_RAM | 8 192 words | 4 096 words; 80×60 overflows |
| Frame counters | `0x28` updated | Missing `0x0C`/`0x28`; counter returned at `0x08`/`0x0A` |
| Chunk layer (`0xF00B00`) | Yes | No |
| Text overlay alignment | Reference | Affected by M2 (one-pixel shift) |

This table is intentionally blunt: v0.15 is a **documentation and source
release**. The desktop emulator is the reference implementation; the FPGA RTL
for the new ROM loader still has to be compiled and validated on hardware.
