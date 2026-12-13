## Hi there 👋
# MySpectrum68 / ALT-DOS 68

**[🇬🇧 English](#english) | [🇷🇺 Русский](#русский)**

---

## English

### 🌌 What if Sinclair had built a 16/32-bit flagship ZX Spectrum?

**MySpectrum68** is a computer from a parallel reality — an alternate-history 16/32-bit evolution of the **ZX Spectrum** powered by a **Motorola 68000** processor and running its own disk operating system, **ALT-DOS 68**.

Instead of abandoning the Spectrum architecture, this timeline kept everything that made it iconic — the **original ZX Spectrum ROM fonts**, **classic `BORDER` colors**, **multicolor tape-loading stripes**, **NMI Magic button**, and **Sinclair BASIC** — and fused them with 4 MB of RAM, hardware sprites, DMA blitter, dual AY-3-8910 sound chips, and a native machine-code BASIC compiler.

> 💡 **Development Note:** World-building, system architecture, feature ideas, and testing by human — all C/Assembly code generated using **AI-assisted development**.

### ✨ Key Features

- **Parallel-Universe ZX Spectrum DNA:**
  - Authentic **ZX Spectrum `8×8` ROM bitmap font** (expanded with full **CP866** Cyrillic), bold **`16×16` double-width Spectrum mode**, and crisp **`8×16` Terminus** font (switchable on the fly via BIOS/BASIC).
  - `640×480` 256-color indexed framebuffer surrounded by a `32 px` **ZX-style border** (`704×544` full frame, 60 Hz) with full-screen tape-loading stripes.
  - **NMI Magic Menu (`F11`):** Hardware-style non-maskable interrupt popup menu inspired by classic Spectrum disk interfaces (Beta Disk / Multiface).
- **16/32-Bit Hardware Architecture:**
  - **Motorola 68000** CPU (Musashi core), 24-bit address bus, 256 KB Boot ROM (`boot.rom`), 4 MB RAM, and memory-mapped I/O (`0xF00000`).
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

### 📄 Hardware Specification
See [`HARDWARE_SPEC.md`](HARDWARE_SPEC.md) for the complete memory map and I/O register layout designed for porting this alternate-timeline machine to **MiSTer FPGA** or physical M68000 hardware.

---

## Русский

### 🌌 Каким был бы 16/32-битный ZX Spectrum из параллельной реальности?

**MySpectrum68** — компьютер из альтернативной истории: 16/32-битная эволюция легендарного **ZX Spectrum** на базе процессора **Motorola 68000** под управлением собственной дисковой операционной системы **ALT-DOS 68**.

В этой ветке реальности Sinclair не отказался от наследия Спектрума, а сохранил всё, за что его любили: **фирменные шрифты из ПЗУ ZX Spectrum**, **управление бордюром `BORDER`**, **полосы загрузки с кассеты на весь экран**, **магическую кнопку `NMI`** и **Sinclair BASIC** — объединив их с 4 МБ оперативной памяти, аппаратным блиттером, 64 спрайтами, двумя звуковыми чипами AY-3-8910 и встроенным компилятором BASIC в машинный код M68000.

> 💡 **Примечание о разработке:** Концепция мира, архитектура системы, постановка задач и тестирование выполнены человеком — весь программный код на C и ассемблере сгенерирован с помощью **ИИ**.

### ✨ Основные возможности

- **ДНК ZX Spectrum из параллельной вселенной:**
  - Оригинальный растровый шрифт **ZX Spectrum `8×8`** из ПЗУ (дополненный полной кириллицей **CP866**), крупный широкий режим **`16×16`** в духе Спектрума, а также чёткий **`8×16` Terminus** (переключаются на лету из BIOS и BASIC).
  - Экран `640×480` (256 цветов по палитре) в обрамлении классического **бордюра `32 px`** (полный кадр `704×544`, 60 Гц) с фирменными полосами загрузки с кассеты по всей ширине экрана.
  - **Магическое меню NMI (`F11`):** Аппаратное прерывание с вызовом системного меню из любой программы — дань уважения дисковым интерфейсам Beta Disk и Multiface.
- **16/32-битная аппаратная архитектура:**
  - Процессор **Motorola 68000** (ядро Musashi), 24-битная адресная шина, 256 КБ Boot ROM (`boot.rom`), 4 МБ ОЗУ и порты ввода-вывода в памяти (`0xF00000`).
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

### 📄 Аппаратная спецификация
Полная карта памяти и регистров ввода-вывода для переноса этого Спектрума из параллельной реальности на **MiSTer FPGA** или физическую плату на базе M68000 описана в файле [`HARDWARE_SPEC.md`](HARDWARE_SPEC.md).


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
