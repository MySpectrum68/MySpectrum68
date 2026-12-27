## Hi there 👋
# MySpectrum68 / ALT-DOS 68 — v0.15

**[🇬🇧 English](#english) | [🇷🇺 Русский](#русский)**

---

## English

### A 16/32-bit Motorola 68000 retro workstation — desktop emulator and MiSTer FPGA project

**MySpectrum68** is a computer from an alternate timeline: a 16/32-bit evolution
of the ZX Spectrum built around a **Motorola 68000** CPU, running its own disk
operating system **ALT-DOS 68**. The project has two implementations sharing the
same memory map and I/O contract:

- a **desktop emulator** in C/SDL2 (Musashi 68000 core) — the reference
  implementation of v0.15;
- a **MiSTer FPGA core** for the Intel Cyclone V `5CSEBA6U23I7` (TG68K CPU).

### ⚠️ Release status of v0.15

- **The desktop emulator is the working v0.15 implementation.** It builds from
  `emu/` and boots the included 128 KB `rom/boot.rom`.
- **No v0.15 bitstream is published.** The v0.15 FPGA RTL moves the boot ROM from
  BRAM to DDR loaded from the SD card, and passes its standalone testbench,
  Verilator lint and `iverilog` checks — but **Quartus has not been run** on the
  changed design. Fitter, timing, M10K budget and real-board behaviour are
  unverified.
- `fpga/release/MySpectrum68.rbf` is the **legacy v0.10 bitstream**. It is kept
  only for reference and must not be used as a v0.15 core.

### ✨ What's new in v0.15

- **Boot ROM from SD into DDR** (`fpga/rtl/bootrom_ddr.v`): HPS streams
  `boot.rom`, the CPU is held in reset until loading completes, and the ROM is
  executed from DDR (indices 0 and 1 are both supported).
- **23-bit DDR address path** — fixes aliasing of addresses above `0x4FFFFF`
  (audit item H8). This also makes the `LOAD_BUF` range up to `0x5EFFFF` usable.
- **ROM audit fixes** across Classic BASIC, the M68000 compiler, the file
  system, sprite handling, OB-Navigator and network applications; see
  [docs/ROM_AUDIT.md](docs/ROM_AUDIT.md).
- **Chunk background layer** in the emulator (`0xF00B00`, sizes 16–256 px, world
  scrolling, transparency) with a built-in **Chunk Demo** — see
  [docs/CHUNKS.md](docs/CHUNKS.md). RTL implementation is still on the roadmap.
- **Portable build and run scripts**: `emu/build.sh`, `emu/start.sh`,
  `rom/build.sh`, `sdk/build_app.sh`. The emulator finds the checkout root from
  its own executable path or `MYSPEC_ROOT`.
- The ROM version string now reports **`v0.15`** (`v0.15 EMU/SD`, `v0.15 FPGA/SD`, …).
- Documentation for v0.15: [HARDWARE_SPEC.md](HARDWARE_SPEC.md),
  [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md),
  [docs/CONSOLE_AUDIT.md](docs/CONSOLE_AUDIT.md),
  [docs/ROM_AUDIT.md](docs/ROM_AUDIT.md), plus the BASIC manuals and the
  Concept Manual in `docs/`.
- The leaked API key file `disk/ai/AI.CFG` has been removed from git and is
  ignored; use `disk/ai/AI.CFG.example` as a template.

### 🖥️ Desktop emulator

- Motorola 68000 (Musashi), 128 KB boot ROM, flat 5 MB guest RAM
  (`0x100000..0x5FFFFF`), 300 KB chunky VRAM (640×480, 4 bpp) with a 256-colour
  palette.
- Hybrid graphics: chunky VRAM, hardware text-attribute overlay (8×16, 8×8,
  16×16), 64 OAM sprites, `VIDEO_BASE`, PAGE 1, `wide_scroll` 1024×512,
  `SCROLL_X`/`SCROLL_Y`, and the chunk background layer.
- General DMA fill/copy, dual AY-3-8910 (TurboSound), 1-bit beeper.
- Keyboard, mouse, two joysticks, PS/2-style input; VHD disk access via
  `disk/boot.vhd`; network bridge (ping, TCP, DNS, HTTP), RTC, NVRAM and joystick
  configuration.
- Headless testing hooks: `MYSPEC_KEYS`, `MYSPEC_SHOTS`, `MYSPEC_QUIT_FRAME`.

### 🔌 FPGA core (source level)

- TG68K CPU, 128 KB system SRAM, 32 KB stack, 300 KB VRAM, DDR3 extended RAM,
  VHD controller, OSD, MiSTer framework (`fpga/sys/`).
- Boot ROM loader from SD to DDR (new in v0.15, not yet built into a bitstream).
- The current RTL implements the beeper but **not** the AY chips, network bridge,
  RTC/NVRAM or `CFG_JOY1/2`. OAM readback/`SPCOL`, `VIDEO_BASE`/PAGE 1,
  `wide_scroll`, full DMA, the 8 192-word TEXT_RAM window, the frame counters at
  `0x0C`/`0x28` and the chunk layer are also not implemented or differ from the
  emulator. The complete table is in [HARDWARE_SPEC.md](HARDWARE_SPEC.md) and
  [docs/CONSOLE_AUDIT.md](docs/CONSOLE_AUDIT.md).

### 🧰 Built-in software

- Classic Sinclair-style BASIC with graphics, sound, file I/O and a native
  M68000 compiler (`COMPILE`), plus full-screen Modern BASIC.
- **OB-Navigator v2.0** dual-panel file manager (`A:` disk, `T:` virtual tape).
- **CatEye-68** text browser, **Meshtastic** client, **IRC**, **AI Assistant**.
- **ArtStudio-68**, **Kolobok 68**, **Super Mario**, **Super Mario+**,
  **Chunk Demo** (menu *Programs…*).
- External applications in `disk/`: Scribe-68, AYTrack, Noty, Paint, Hello,
  JoyTest and the AI bridge.

### 🚀 Quick start

Requirements for the emulator: a C compiler, SDL2 development files, `make` is not
required, plus `python3` for the AI bridge.

```bash
# Debian/Ubuntu example
sudo apt install build-essential libsdl2-dev
./emu/build.sh
./emu/start.sh
```

The emulator loads `rom/boot.rom` automatically. Put `disk/boot.vhd` (16 MB FAT16
image, not stored in git) into `disk/` to enable the VHD disk. `disk/PROGRAMM/`
is the directory listed as `A:` by OB-Navigator.

Build the ROM and SDK applications (needs `gcc-m68k-linux-gnu` and
`binutils-m68k-linux-gnu`):

```bash
./rom/build.sh                     # -> rom/boot.rom, exactly 131072 bytes
./sdk/build_app.sh hello.c HELLO.BIN
```

AI bridge configuration:

```bash
cp disk/ai/AI.CFG.example disk/ai/AI.CFG
# edit URL / MODEL / KEY
```

For the FPGA, open `fpga/MySpectrum68.qpf` with a Quartus Prime installation that
supports Cyclone V, and place the current `boot.rom` in
`games/MySpectrum68/boot.rom` on the MiSTer SD card (or load it through OSD
`F1,ROM`). **You must build and validate the bitstream yourself in this release** —
no ready-to-run v0.15 RBF is supplied. Without `boot.rom` the v0.15 core stays in
reset.

### 📚 Documentation

- [HARDWARE_SPEC.md](HARDWARE_SPEC.md) — memory map, registers, emulator/FPGA
  compatibility table.
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — platform and software architecture.
- [docs/CONSOLE_AUDIT.md](docs/CONSOLE_AUDIT.md) — FPGA/console audit, DDR ROM
  loader details and open defects.
- [docs/ROM_AUDIT.md](docs/ROM_AUDIT.md) — ROM audit and fixes.
- [docs/CHUNKS.md](docs/CHUNKS.md) — chunk background layer.
- [docs/BASIC_MANUAL_RU.md](docs/BASIC_MANUAL_RU.md),
  [docs/BASIC_MANUAL_EN.md](docs/BASIC_MANUAL_EN.md) — BASIC manuals.
- `docs/` also contains the Concept Manual and schematic/pinout PDFs.

---

## Русский

### 16/32-битная рабочая станция на Motorola 68000 — эмулятор и проект ядра MiSTer FPGA

**MySpectrum68** — компьютер из параллельной вселенной: 16/32-битное развитие
ZX Spectrum на процессоре **Motorola 68000** с собственной дисковой ОС
**ALT-DOS 68**. Проект существует в двух реализациях с общей картой памяти и
контрактом ввода-вывода:

- **настольный эмулятор** на C/SDL2 (ядро Musashi 68000) — эталонная
  реализация v0.15;
- **ядро MiSTer FPGA** для Intel Cyclone V `5CSEBA6U23I7` (процессор TG68K).

### ⚠️ Статус релиза v0.15

- **Рабочая реализация v0.15 — настольный эмулятор.** Он собирается из `emu/` и
  загружает включённый `rom/boot.rom` (128 КБ).
- **Битстрим v0.15 не опубликован.** RTL v0.15 переносит Boot ROM из BRAM в
  DDR с загрузкой с SD-карты и проходит автономный тест загрузчика, Verilator
  lint и проверки `iverilog`, но **Quartus для изменённого дизайна не
  запускался**. Fitter, тайминги, бюджет M10K и поведение на плате не проверены.
- `fpga/release/MySpectrum68.rbf` — **старый битстрим v0.10**. Он оставлен
  только как справка, его нельзя использовать как ядро v0.15.

### ✨ Что нового в v0.15

- **Boot ROM с SD в DDR** (`fpga/rtl/bootrom_ddr.v`): HPS передаёт `boot.rom`,
  CPU удерживается в сбросе до конца загрузки, ROM исполняется из DDR
  (поддержаны индексы 0 и 1).
- **23-битная адресация DDR** — исправлено заворачивание адресов выше
  `0x4FFFFF` (дефект H8), стал доступен `LOAD_BUF` до `0x5EFFFF`.
- **Исправления аудита ROM**: Classic BASIC, компилятор M68000, файловая
  система, спрайты, OB-Navigator и сетевые приложения — см.
  [docs/ROM_AUDIT.md](docs/ROM_AUDIT.md).
- **Фоновый чанковый слой** в эмуляторе (`0xF00B00`, размеры 16–256 px, скролл
  мира, прозрачность) и встроенная демонстрация **Chunk Demo** — см.
  [docs/CHUNKS.md](docs/CHUNKS.md). Реализация в RTL — следующий этап.
- **Переносимые скрипты сборки и запуска**: `emu/build.sh`, `emu/start.sh`,
  `rom/build.sh`, `sdk/build_app.sh`. Эмулятор находит корень проекта по пути к
  своему исполняемому файлу или через `MYSPEC_ROOT`.
- ROM теперь показывает версию **`v0.15`** (`v0.15 EMU/SD`, `v0.15 FPGA/SD`, …).
- Документация v0.15: [HARDWARE_SPEC.md](HARDWARE_SPEC.md),
  [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md),
  [docs/CONSOLE_AUDIT.md](docs/CONSOLE_AUDIT.md),
  [docs/ROM_AUDIT.md](docs/ROM_AUDIT.md), руководства по BASIC и Concept Manual
  в `docs/`.
- Файл с утёкшим API-ключом `disk/ai/AI.CFG` удалён из git и добавлен в
  `.gitignore`; используйте `disk/ai/AI.CFG.example` как шаблон.

### 🖥️ Настольный эмулятор

- Motorola 68000 (Musashi), 128 КБ Boot ROM, плоская гостевая память 5 МБ
  (`0x100000..0x5FFFFF`), 300 КБ chunky VRAM (640×480, 4 бит/пиксель) и палитра
  на 256 цветов.
- Гибридная графика: chunky VRAM, аппаратный текстово-атрибутный слой (8×16,
  8×8, 16×16), 64 OAM-спрайта, `VIDEO_BASE`, PAGE 1, `wide_scroll` 1024×512,
  `SCROLL_X`/`SCROLL_Y`, чанковый фоновый слой.
- DMA fill/copy, два чипа AY-3-8910 (TurboSound), 1-битный бипер.
- Клавиатура, мышь, два джойстика; VHD-доступ через `disk/boot.vhd`; сетевой
  мост (ping, TCP, DNS, HTTP), RTC, NVRAM и настройка джойстиков.
- Отладочные переменные для headless-тестов: `MYSPEC_KEYS`, `MYSPEC_SHOTS`,
  `MYSPEC_QUIT_FRAME`.

### 🔌 Ядро FPGA (уровень исходников)

- CPU TG68K, 128 КБ SRAM, 32 КБ стек, 300 КБ VRAM, DDR3, VHD-контроллер, OSD,
  фреймворк MiSTer (`fpga/sys/`).
- Загрузчик Boot ROM с SD в DDR (новое в v0.15, в битстрим пока не собран).
- Текущий RTL реализует бипер, но **не** реализует AY-чипы, сетевой мост,
  RTC/NVRAM и `CFG_JOY1/2`. Также отсутствуют или расходятся с эмулятором:
  чтение OAM/`SPCOL`, `VIDEO_BASE`/PAGE 1, `wide_scroll`, полный DMA, окно
  TEXT_RAM на 8 192 слова, счётчики кадров `0x0C`/`0x28` и чанковый слой.
  Полная таблица — в [HARDWARE_SPEC.md](HARDWARE_SPEC.md) и
  [docs/CONSOLE_AUDIT.md](docs/CONSOLE_AUDIT.md).

### 🧰 Встроенное ПО

- Classic BASIC в стиле Sinclair с графикой, звуком, файловыми операциями и
  нативным компилятором M68000 (`COMPILE`), а также полноэкранный Modern BASIC.
- **OB-Navigator v2.0** — двухпанельный файловый менеджер (`A:` диск,
  `T:` виртуальная кассета).
- **CatEye-68** (текстовый браузер), **Meshtastic**, **IRC**, **AI Assistant**.
- **ArtStudio-68**, **Kolobok 68**, **Super Mario**, **Super Mario+**,
  **Chunk Demo** (меню *Programs…*).
- Внешние программы в `disk/`: Scribe-68, AYTrack, Noty, Paint, Hello, JoyTest,
  AI-мост.

### 🚀 Быстрый старт

Для эмулятора нужны компилятор C и заголовки SDL2 (плюс `python3` для
AI-моста):

```bash
# пример для Debian/Ubuntu
sudo apt install build-essential libsdl2-dev
./emu/build.sh
./emu/start.sh
```

Эмулятор сам загружает `rom/boot.rom`. Чтобы работал VHD-диск, положите
`disk/boot.vhd` (16 МБ FAT16, в git не хранится) в `disk/`. Каталог
`disk/PROGRAMM/` — это папка, которую OB-Navigator показывает как `A:`.

Сборка ROM и программ SDK (нужны `gcc-m68k-linux-gnu` и
`binutils-m68k-linux-gnu`):

```bash
./rom/build.sh                     # -> rom/boot.rom, ровно 131072 байта
./sdk/build_app.sh hello.c HELLO.BIN
```

Настройка AI-моста:

```bash
cp disk/ai/AI.CFG.example disk/ai/AI.CFG
# прописать URL / MODEL / KEY
```

Для FPGA откройте `fpga/MySpectrum68.qpf` в Quartus Prime с поддержкой
Cyclone V и положите актуальный `boot.rom` на SD-карту MiSTer в
`games/MySpectrum68/boot.rom` (либо загрузите через OSD `F1,ROM`).
**В этом релизе битстрим нужно собрать и проверить самостоятельно** — готового
RBF v0.15 нет. Без `boot.rom` ядро v0.15 останется в сбросе.

### 📚 Документация

- [HARDWARE_SPEC.md](HARDWARE_SPEC.md) — карта памяти, регистры, таблица
  совместимости эмулятора и FPGA.
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — архитектура платформы и ПО.
- [docs/CONSOLE_AUDIT.md](docs/CONSOLE_AUDIT.md) — аудит FPGA, детали загрузчика
  ROM из DDR и открытые дефекты.
- [docs/ROM_AUDIT.md](docs/ROM_AUDIT.md) — аудит и исправления ROM.
- [docs/CHUNKS.md](docs/CHUNKS.md) — чанковый фоновый слой.
- [docs/BASIC_MANUAL_RU.md](docs/BASIC_MANUAL_RU.md),
  [docs/BASIC_MANUAL_EN.md](docs/BASIC_MANUAL_EN.md) — руководства по BASIC.
- В `docs/` также лежат Concept Manual и PDF со схемами и распиновкой.

---

MySpectrum68 / ALT-DOS 68 — (C) 2026 Kondrashkin Research Ltd.
