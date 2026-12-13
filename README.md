## Hi there 👋
# MySpectrum68 / ALT-DOS 68

**[🇬🇧 English](#english) | [🇷🇺 Русский](#русский)**

---

## English

### 🌌 A 16/32-bit ZX Spectrum from a Parallel Reality — Designed with MiSTer FPGA in Mind

**MySpectrum68** is a computer from an alternate timeline — a 16/32-bit evolution of the **ZX Spectrum** powered by a **Motorola 68000** processor and running its own disk operating system, **ALT-DOS 68**.

The system is architected with clean memory-mapped I/O and fixed hardware registers specifically so it can be ported cleanly to **MiSTer FPGA** (and physical M68000 boards) alongside its desktop SDL2 emulator. It preserves everything iconic about the Spectrum — the **original ZX Spectrum ROM fonts**, **classic `BORDER` colors**, **multicolor tape-loading stripes**, **NMI Magic button**, and **Sinclair BASIC** — fused with 4 MB RAM, hardware sprites, DMA blitter, dual AY-3-8910 sound chips, and a native machine-code BASIC compiler.

> 💡 **Development Note:** World-building, system architecture, feature ideas, and testing by human — all C/Assembly code generated using **AI-assisted development**.

### ✨ Key Features

- **FPGA-Ready Architecture (MiSTer FPGA Target):**
  - Strictly isolated memory-mapped I/O (`0xF00000–0xF0FFFF`), fixed `640×480` + `32 px` border video pipeline (`704×544` @ 60 Hz), and SD-card / tape abstraction ready for Verilog/SystemVerilog core implementation on **MiSTer FPGA**.
  - Complete hardware register map documented in [`HARDWARE_SPEC.md`](HARDWARE_SPEC.md).
- **Parallel-Universe ZX Spectrum DNA:**
  - Authentic **ZX Spectrum `8×8` ROM bitmap font** (expanded with full **CP866** Cyrillic), bold **`16×16` double-width Spectrum mode**, and crisp **`8×16` Terminus** font (switchable on the fly via BIOS/BASIC).
  - Classic `BORDER` control and full-screen multicolor tape-loading border stripes.
  - **NMI Magic Menu (`F11`):** Hardware-style non-maskable interrupt popup menu inspired by Beta Disk / Multiface interfaces.
- **16/32-Bit Hardware & Audio:**
  - **Motorola 68000** CPU (Musashi core), 24-bit address bus, 256 KB Boot ROM (`boot.rom`), 4 MB RAM.
  - Hardware **DMA blitter** (fast fill & block copy) and **64 hardware sprites** (`16×16` / `32×32`) with hardware mouse cursor.
  - **Dual AY-3-8910** PSG chips (6-channel stereo/mono sound) + classic Spectrum beeper.
- **ALT-DOS 68 & Native M68000 BASIC Compiler:**
  - **Extended Sinclair-style BASIC:** Interactive interpreter with high-res graphics (`PLOT`, `LINE`, `CIRCLE`), fixed-point math (`SIN`, `COS`), file I/O (`FOPEN`, `FPRINT`, `FCLOSE`), and a built-in **native M68000 compiler** (`COMPILE "APP.BIN"`).
  - **OB-Navigator v2.0:** Two-panel Norton/Volkov Commander-style file manager (`A:` SD/Disk & `T:` Virtual Tape `.TAP`/`.T68`).
- **Included Software Suite (`disk/`):**
  - **Scribe-68 (`SCRIBE68.BIN`):** WYSIWYG word processor with styled bitmap fonts (Bold, Italic, Underline, H1/H2 headers, lists, math blocks) and direct export to **LaTeX (`.TEX`)**, **Word (`.RTF`)**, and **`.PDF`**.
  - **CatEye-68 (`BROWSER.BIN`):** Lynx-style text web browser with HTTP/HTTPS support, encoding auto-detection (UTF-8 / CP1251 / KOI8-R), word-wrapping, and keyboard/mouse navigation.
  - **AYTrack & Noty (`AYTRACK.BIN`, `NOTY.BIN`):** Chiptune tracker and sheet music editor for dual AY-3-8910.
  - **Paint, Mesh, IRC & Games (`PAINT.BIN`, `MESH.BIN`, `IRC.BIN`, `MARIO.BIN`, `KOLOBOK.BIN`):** Graphics editor, 3D wireframe viewer, IRC client, and arcade games.

### 🎮 Emulator Hotkeys

| Key / Shortcut | Action |
| :--- | :--- |
| **`Alt + Enter`** | Toggle Fullscreen (with border-matched sidebars & hotkey OSD) |
| **`Alt + Shift`** / **`F1`** | Switch Keyboard Layout (`[EN]` / `[RU]` CP866) |
| **`F11`** | Trigger NMI Magic Menu |
| **`Ctrl + Backspace`** | Hardware Reset |
| **`Ctrl + V`** | Paste text from host clipboard |
| **`F8`** | Cycle window scale (`1×` / `2×` / `3×`) |

### 🛠 Building & Running (Linux / WSL2)

- **Prerequisites:** `gcc`, `libsdl2-dev`, `gcc-m68k-linux-gnu`, `binutils-m68k-linux-gnu`
- **Build ROM & Launch Emulator:** `./dbg.sh`
- **Build User Apps (SDK):** `cd sdk && ./build_app.sh scribe68.c SCRIBE68.BIN`

### 📄 Hardware Specification & MiSTer FPGA Porting
See [`HARDWARE_SPEC.md`](HARDWARE_SPEC.md) for the complete memory map, DMA/sprite registers, and I/O layout prepared for porting the core to **MiSTer FPGA** or physical M68000 hardware.

---

## Русский

### 🌌 16/32-битный ZX Spectrum из параллельной реальности — с прицелом на MiSTer FPGA

**MySpectrum68** — компьютер из альтернативной истории: 16/32-битная эволюция легендарного **ZX Spectrum** на базе процессора **Motorola 68000** под управлением собственной дисковой операционной системы **ALT-DOS 68**.

Архитектура системы изначально спроектирована с чёткой изоляцией портов ввода-вывода (`0xF00000`) и фиксированным видеоконвейером, чтобы прошивку (`boot.rom`) и весь софт можно было без переделок перенести на **MiSTer FPGA** (или физическую плату на M68000). В этой ветке реальности сохранено всё, за что любили Спектрум: **фирменные шрифты из ПЗУ ZX Spectrum**, **управление бордюром `BORDER`**, **полосы загрузки с кассеты на весь экран**, **магическая кнопка `NMI`** и **Sinclair BASIC** — в сочетании с 4 МБ ОЗУ, аппаратным блиттером, 64 спрайтами, двумя чипами AY-3-8910 и встроенным компилятором BASIC в машинный код.

> 💡 **Примечание о разработке:** Концепция мира, архитектура системы, постановка задач и тестирование выполнены человеком — весь программный код на C и ассемблере сгенерирован с помощью **ИИ**.

### ✨ Основные возможности

- **Готовность к переносу на MiSTer FPGA:**
  - Полностью изолированное адресное пространство ввода-вывода (`0xF00000–0xF0FFFF`), фиксированный видеорежим `640×480` + бордюр `32 px` (`704×544` @ 60 Гц) и абстракция SD-карты / кассеты, готовые для реализации ядра на Verilog/SystemVerilog под **MiSTer FPGA**.
  - Подробная карта регистров и памяти задокументирована в [`HARDWARE_SPEC.md`](HARDWARE_SPEC.md).
- **ДНК ZX Spectrum из параллельной вселенной:**
  - Оригинальный растровый шрифт **ZX Spectrum `8×8`** из ПЗУ (дополненный полной кириллицей **CP866**), крупный широкий режим **`16×16`** в духе Спектрума, а также чёткий **`8×16` Terminus** (переключаются на лету из BIOS и BASIC).
  - Классическое управление цветом `BORDER` и фирменные полосы загрузки с кассеты на всю ширину экрана.
  - **Магическое меню NMI (`F11`):** Аппаратное прерывание с вызовом системного меню из любой программы — в духе дисковых интерфейсов Beta Disk и Multiface.
- **16/32-битное железо и звук:**
  - Процессор **Motorola 68000** (ядро Musashi), 24-битная адресная шина, 256 КБ Boot ROM (`boot.rom`), 4 МБ ОЗУ.
  - Аппаратный **DMA-блиттер** (быстрая заливка и копирование блоков) и **64 аппаратных спрайта** (`16×16` / `32×32`) с аппаратным курсором мыши.
  - **Два звуковых чипа AY-3-8910** (6 каналов) и классический системный бипер.
- **ОС ALT-DOS 68 и встроенный компилятор BASIC:**
  - **Расширенный Sinclair BASIC:** Интерактивный интерпретатор с графикой высокого разрешения (`PLOT`, `LINE`, `CIRCLE`), математикой с фиксированной точкой (`SIN`, `COS`), файловым выводом (`FOPEN`, `FPRINT`, `FCLOSE`) и прямой компиляцией программ в машинный код `.BIN` (`COMPILE "APP.BIN"`).
  - **OB-Navigator v2.0:** Двухпанельный файловый менеджер в стиле Norton/Volkov Commander (`A:` диск/SD и `T:` виртуальная кассета `.TAP`/`.T68`).
- **Встроенный пакет программ (`disk/`):**
  - **Scribe-68 (`SCRIBE68.BIN`):** WYSIWYG-текстовый процессор с начертаниями шрифтов (жирный, курсив, подчёркивание, заголовки H1/H2, списки, блоки формул) и прямым экспортом в **LaTeX (`.TEX`)**, **Word (`.RTF`)** и **`.PDF`**.
  - **CatEye-68 (`BROWSER.BIN`):** Текстовый веб-браузер в стиле Lynx с поддержкой HTTP/HTTPS, автоопределением кодировок (UTF-8 / CP1251 / KOI8-R), переносом по словам и управлением с клавиатуры и мыши.
  - **AYTrack и Noty (`AYTRACK.BIN`, `NOTY.BIN`):** Чиптюн-трекер и нотный редактор для двух чипов AY-3-8910.
  - **Paint, Mesh, IRC и игры (`PAINT.BIN`, `MESH.BIN`, `IRC.BIN`, `MARIO.BIN`, `KOLOBOK.BIN`):** Графический редактор, 3D-просмотрщик моделей, IRC-клиент и аркадные игры.

### 🎮 Горячие клавиши эмулятора

| Клавиша / Комбинация | Действие |
| :--- | :--- |
| **`Alt + Enter`** | Полноэкранный режим (с боковыми панелями в цвет бордюра и подсказками) |
| **`Alt + Shift`** / **`F1`** | Переключение раскладки клавиатуры (`[EN]` / `[RU]` CP866) |
| **`F11`** | Вызов магического меню NMI |
| **`Ctrl + Backspace`** | Аппаратный сброс (Reset) |
| **`Ctrl + V`** | Вставка текста из буфера обмена |
| **`F8`** | Переключение масштаба окна (`1×` / `2×` / `3×`) |

### 🛠 Сборка и запуск (Linux / WSL2)

- **Зависимости:** `gcc`, `libsdl2-dev`, `gcc-m68k-linux-gnu`, `binutils-m68k-linux-gnu`
- **Сборка ПЗУ и запуск эмулятора:** `./dbg.sh`
- **Сборка программ из SDK:** `cd sdk && ./build_app.sh scribe68.c SCRIBE68.BIN`

### 📄 Аппаратная спецификация и перенос на MiSTer FPGA
Полная карта памяти, DMA/спрайтов и регистров ввода-вывода для переноса ядра на **MiSTer FPGA** или физическую плату на базе M68000 описана в файле [`HARDWARE_SPEC.md`](HARDWARE_SPEC.md).

<!--
**MySpectrum68/MySpectrum68** is a ✨ _special_ ✨ repository because its `README.md` (this file) appears on your GitHub profile.

Here are some ideas to get you started:

- 🔭 I’m currently working on ...
- 🌱 I’m currently learning ...
- 👯 I’m looking to collaborate on ...
- 🤔 I’m looking for help with ...
- 💬 Ask me about ...
- 📫 How to reach me: ...
- 😄 Pronouns: ...
- ⚡ Fun fact: ...
-->
