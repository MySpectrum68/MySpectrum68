# MySpectrum68 / ALT-DOS 68 — Hardware Specification (M68000 / MiSTer FPGA)

**[🇬🇧 English](#english) | [🇷🇺 Русский](#русский)**

---

## English

This document defines the complete memory map, video pipeline, DMA blitter, sprite engine, audio registers, and I/O ports of **MySpectrum68**, designed for direct implementation in Verilog/SystemVerilog on **MiSTer FPGA** or physical Motorola 68000 hardware.

### 1. CPU & Memory Map (24-Bit Address Bus)

- **CPU Core:** Motorola 68000 (Big-Endian, 16-bit data bus, 24-bit address bus, 12–16 MHz effective clock).
- **Interrupts:**
  - **Level 7 (NMI, Autovector `0x00007C`):** Triggered by the hardware `NMI` button (`F11` in emulator) to invoke the ROM NMI Magic Menu.

| Address Range | Size | Description |
| :--- | :--- | :--- |
| `0x000000 – 0x03FFFF` | 256 KB | **Boot ROM** (`boot.rom`). Initial SSP = `0x00200000`, Reset PC = `0x00000080`. |
| `0x100000 – 0x10FFFF` | 64 KB | System BIOS variables, `.bss` section, and low work RAM. |
| `0x110000 – 0x15AFFF` | 300 KB | **Primary VRAM** (`640 × 480`, 8-bit indexed color, 1 byte per pixel). |
| `0x180000 – 0x18FFFF` | 64 KB | Secondary / offscreen rendering buffer. |
| `0x1A0000 – 0x1BFFFF` | 128 KB | System I/O transfer buffers & CLI command argument (`0x1A0080`). |
| `0x1C0000 – 0x1DFFFF` | 128 KB | Executable `.BIN` program load area & compiled BASIC native code. |
| `0x1E0000 – 0x1E3FFF` | 16 KB | **Sprite Pattern RAM** (64 patterns × `16 × 16` pixels, 8-bit indexed). |
| `0x200000 – 0x4FFFFF` | 3 MB | User application RAM, stack, browser layout cache, and document buffers. |
| `0xF00000 – 0xF0FFFF` | 64 KB | **Memory-Mapped I/O (Peripheral Registers)**. |

### 2. Video Controller, Blitter & Sprites (`0xF00000 – 0xF006FF`)

- **Active Resolution:** `640 × 480` pixels, 256 colors (from 24-bit RGB palette).
- **Full Frame with Border:** `704 × 544` pixels @ 60 Hz (`32 px` ZX Spectrum-style border on all 4 sides).
- **Hardware Scroll & Stride:**
  - `0xF00020` (16-bit R/W): `SCROLL_X` — horizontal scroll offset in pixels.
  - `0xF00022` (16-bit R/W): `SCROLL_Y` — vertical scroll offset in pixels.
  - `0xF00024` (16-bit R/W): `VRAM_STRIDE` — scanline pitch in bytes (default `640`).

| Address | Width | Name | Description |
| :--- | :--- | :--- | :--- |
| `0xF00000` | 32-bit R/W | `VIDEO_BASE` | Framebuffer start address in RAM (default `0x00110000`). |
| `0xF00004` | 8-bit R/W | `BORDER_COLOR` | Border color index (`0..15` / `0..255`). |
| `0xF00005` | 8-bit R/W | `BORDER_STRIPE` | Tape loading stripe generator (`0` = solid, `1` = pilot cyan/red, `2` = data yellow/blue). |
| `0xF00008` | 32-bit R | `FRAME_TICK` | Vertical blanking (VSync) frame counter (increments at 60 Hz). |
| `0xF00010` | 32-bit W | `DMA_SRC` | Blitter source address. |
| `0xF00014` | 32-bit W | `DMA_DST` | Blitter destination address. |
| `0xF00018` | 32-bit W | `DMA_LEN` | Transfer length in bytes. |
| `0xF0001C` | 8-bit W | `DMA_VAL` | Fill byte value for `DMA_CMD = 1`. |
| `0xF0001F` | 8-bit W | `DMA_CMD` | Trigger DMA (`1` = Fill `DMA_DST` with `DMA_VAL`; `2` = Copy `DMA_SRC -> DMA_DST`). |
| `0xF00100 – 0xF004FF` | 256 × 32-bit W | `PALETTE_RAM` | 256 entries in `0x00RRGGBB` format. |
| `0xF00500 – 0xF006FF` | 64 × 8 bytes W | `SPRITE_OAM` | 64 hardware sprites (8 bytes each). Slot 63 is reserved for the OS mouse pointer. |

#### Sprite OAM Entry Format (8 Bytes per Sprite)
- **Bytes `0..1` (`int16`):** `X` position (`0..639` visible).
- **Bytes `2..3` (`int16`):** `Y` position (`0..479` visible).
- **Byte `4` (`uint8`):** `Pattern` index (`0..63`, points to `0x1E0000 + Pattern * 256`).
- **Byte `5` (`uint8`):** `Attributes` (`bit 0` = Enable, `bit 1` = 2× Scale `32×32`, `bit 2` = H-Flip, `bit 3` = V-Flip). Color index `0` is transparent.
- **Bytes `6..7` (`uint8`):** `Flags / Reserved` (`bit 0` of byte 6 = Auto-track hardware mouse `X/Y`).

### 3. Audio Subsystem (`0xF00700 – 0xF0072F`)

| Address | Width | Name | Description |
| :--- | :--- | :--- | :--- |
| `0xF00700` | 16-bit W | `BEEP_FREQ` | Beeper square-wave frequency in Hz. |
| `0xF00702` | 16-bit W | `BEEP_LEN` | Beeper duration in milliseconds (auto-decrements to 0). |
| `0xF00710 – 0xF0071F` | 16 × 8-bit W | `AY1_REGS` | Registers `R0..R15` of primary **AY-3-8910 / YM2149** PSG chip #1. |
| `0xF00720 – 0xF0072F` | 16 × 8-bit W | `AY2_REGS` | Registers `R0..R15` of secondary **AY-3-8910 / YM2149** PSG chip #2 (TurboSound). |

### 4. HID (Keyboard, Mouse, Gamepad) (`0xF00900 – 0xF00907`)

| Address | Width | Name | Description |
| :--- | :--- | :--- | :--- |
| `0xF00900` | 8-bit R | `KEY_IN` | Pops next ASCII / CP866 character from hardware FIFO (`0` if empty). |
| `0xF00901` | 8-bit R | `MOUSE_BTN` | Mouse buttons bitmask (`bit 0` = Left, `bit 1` = Right, `bit 2` = Middle). |
| `0xF00902` | 8-bit R | `JOY_PAD` | Digital gamepad / Kempston state (`bit 0`=Left, `1`=Right, `2`=Up, `3`=Down, `4`=Fire). |
| `0xF00904` | 16-bit R | `MOUSE_X` | Clamped mouse X coordinate (`0..639`). |
| `0xF00906` | 16-bit R | `MOUSE_Y` | Clamped mouse Y coordinate (`0..479`). |

### 5. Storage & Network Co-Processor Bridge (`0xF00910 – 0xF0092F`)

On **MiSTer FPGA**, these registers are serviced by the HPS ARM daemon over the `user_io` bridge (accessing the SD card and Linux network stack).

| Address | Width | Name | Description |
| :--- | :--- | :--- | :--- |
| `0xF00910` | 8-bit R/W | `DISK_DEV` | Active device (`0` = Virtual Tape `.TAP`/`.T68`, `1` = SD Card / Disk `A:`). |
| `0xF00914` | 32-bit R/W | `FILE_NAME_PTR` | Pointer to null-terminated relative file/directory path in RAM. |
| `0xF00918` | 32-bit R/W | `FILE_BUF_PTR` | Pointer to data buffer in RAM (also returns bytes read on `Load`). |
| `0xF0091C` | 8-bit W | `FILE_CMD` | `1`=Save, `2`=Load, `3`=List Dir, `4`=Delete, `6`=MkDir, `7`=Rename. |
| `0xF00920` | 32-bit R/W | `FILE_LEN` | File byte length (`0xFFFFFFFF` on error). Also `NET_HOST_PTR` for network ops. |
| `0xF00924` | 16-bit R/W | `NET_PORT` | TCP port or HTTP encoding mode (`0`=Auto, `1`=UTF-8, `2`=CP1251, `3`=KOI8-R). |
| `0xF00926` | 32-bit R/W | `NET_BUF_PTR` | Network payload buffer address in RAM. |
| `0xF0092A` | 32-bit R/W | `NET_LEN` | Payload byte length or ping latency in ms. |
| `0xF0092E` | 8-bit R | `NET_STATUS` | Operation status (`0`=Idle, `1`=Success, `0xFF`=Error). |
| `0xF0092F` | 8-bit W | `NET_CMD` | `1`=Ping, `2`=TCP Connect, `3`=Send, `4`=Recv, `5`=Close, `6`=DNS, `8`=HTTP/HTTPS Fetch & Parse. |

---

## Русский

Данный документ описывает полную карту памяти, видеоконвейер, DMA-блиттер, аппаратные спрайты, звуковые регистры и порты ввода-вывода **MySpectrum68**, спроектированные для прямой реализации на Verilog/SystemVerilog под **MiSTer FPGA** или физическую плату на базе Motorola 68000.

### 1. Процессор и карта памяти (24-битная адресная шина)

- **Ядро CPU:** Motorola 68000 (Big-Endian, 16-битная шина данных, 24-битная шина адреса, эффективная частота 12–16 МГц).
- **Прерывания:**
  - **Уровень 7 (NMI, автовектор `0x00007C`):** вызывается аппаратной кнопкой `NMI` (`F11` в эмуляторе) для открытия магического меню в ПЗУ.

| Диапазон адресов | Размер | Назначение |
| :--- | :--- | :--- |
| `0x000000 – 0x03FFFF` | 256 КБ | **Boot ROM** (`boot.rom`). Начальный SSP = `0x00200000`, Reset PC = `0x00000080`. |
| `0x100000 – 0x10FFFF` | 64 КБ | Системные переменные BIOS, секция `.bss` и рабочее ОЗУ нижних адресов. |
| `0x110000 – 0x15AFFF` | 300 КБ | **Основная VRAM** (`640 × 480`, 8-битный индексированный цвет, 1 байт на пиксель). |
| `0x180000 – 0x18FFFF` | 64 КБ | Вторичный / внеэкранный буфер рендеринга. |
| `0x1A0000 – 0x1BFFFF` | 128 КБ | Системные буферы ввода-вывода и аргумент командной строки (`0x1A0080`). |
| `0x1C0000 – 0x1DFFFF` | 128 КБ | Область загрузки исполняемых программ `.BIN` и скомпилированного кода BASIC. |
| `0x1E0000 – 0x1E3FFF` | 16 КБ | **Sprite Pattern RAM** (64 паттерна × `16 × 16` пикселей, 8-битный индекс). |
| `0x200000 – 0x4FFFFF` | 3 МБ | Пользовательская память приложений, стек, кэш браузера и буферы документов. |
| `0xF00000 – 0xF0FFFF` | 64 КБ | **Memory-Mapped I/O (порты периферии)**. |

### 2. Видеоконтроллер, блиттер и спрайты (`0xF00000 – 0xF006FF`)

- **Активное разрешение:** `640 × 480` пикселей, 256 цветов (из 24-битной RGB-палитры).
- **Полный кадр с бордюром:** `704 × 544` пикселей @ 60 Гц (`32 px` бордюр в стиле ZX Spectrum со всех 4 сторон).
- **Аппаратный скроллинг и шаг строки:**
  - `0xF00020` (16-бит R/W): `SCROLL_X` — горизонтальное смещение в пикселях.
  - `0xF00022` (16-бит R/W): `SCROLL_Y` — вертикальное смещение в пикселях.
  - `0xF00024` (16-бит R/W): `VRAM_STRIDE` — длина строки видеопамяти в байтах (по умолчанию `640`).

| Адрес | Разрядность | Имя | Описание |
| :--- | :--- | :--- | :--- |
| `0xF00000` | 32-бит R/W | `VIDEO_BASE` | Базовый адрес видеобуфера в ОЗУ (по умолчанию `0x00110000`). |
| `0xF00004` | 8-бит R/W | `BORDER_COLOR` | Индекс цвета бордюра (`0..15` / `0..255`). |
| `0xF00005` | 8-бит R/W | `BORDER_STRIPE` | Генератор полос загрузки с кассеты (`0` = сплошной, `1` = пилот-тон, `2` = данные). |
| `0xF00008` | 32-бит R | `FRAME_TICK` | Счётчик кадров вертикальной развёртки VSync (увеличивается с частотой 60 Гц). |
| `0xF00010` | 32-бит W | `DMA_SRC` | Адрес источника для блиттера. |
| `0xF00014` | 32-бит W | `DMA_DST` | Адрес приёмника для блиттера. |
| `0xF00018` | 32-бит W | `DMA_LEN` | Длина пересылки в байтах. |
| `0xF0001C` | 8-бит W | `DMA_VAL` | Байт-заполнитель для операции `DMA_CMD = 1`. |
| `0xF0001F` | 8-бит W | `DMA_CMD` | Запуск DMA (`1` = заполнить `DMA_DST` значением `DMA_VAL`; `2` = копировать `DMA_SRC -> DMA_DST`). |
| `0xF00100 – 0xF004FF` | 256 × 32-бит W | `PALETTE_RAM` | 256 записей палитры в формате `0x00RRGGBB`. |
| `0xF00500 – 0xF006FF` | 64 × 8 байт W | `SPRITE_OAM` | Таблица 64 аппаратных спрайтов (по 8 байт). Слот 63 зарезервирован под курсор мыши ОС. |

#### Формат записи спрайта в OAM (8 байт на спрайт)
- **Байты `0..1` (`int16`):** координата `X` (`0..639` видимая область).
- **Байты `2..3` (`int16`):** координата `Y` (`0..479` видимая область).
- **Байт `4` (`uint8`):** индекс паттерна (`0..63`, адрес `0x1E0000 + Pattern * 256`).
- **Байт `5` (`uint8`):** атрибуты (`бит 0` = Вкл, `бит 1` = Масштаб 2× `32×32`, `бит 2` = Отражение по горизонтали, `бит 3` = Отражение по вертикали). Индекс цвета `0` прозрачный.
- **Байты `6..7` (`uint8`):** флаги / резерв (`бит 0` байта 6 = автопривязка к аппаратным координатам мыши `X/Y`).

### 3. Звуковая подсистема (`0xF00700 – 0xF0072F`)

| Адрес | Разрядность | Имя | Описание |
| :--- | :--- | :--- | :--- |
| `0xF00700` | 16-бит W | `BEEP_FREQ` | Частота прямоугольного сигнала системного бипера в Гц. |
| `0xF00702` | 16-бит W | `BEEP_LEN` | Длительность импульса бипера в мс (автоматически уменьшается до 0). |
| `0xF00710 – 0xF0071F` | 16 × 8-бит W | `AY1_REGS` | Регистры `R0..R15` первого звукового чипа **AY-3-8910 / YM2149**. |
| `0xF00720 – 0xF0072F` | 16 × 8-бит W | `AY2_REGS` | Регистры `R0..R15` второго звукового чипа **AY-3-8910 / YM2149** (TurboSound). |

### 4. Устройства ввода: клавиатура, мышь, геймпад (`0xF00900 – 0xF00907`)

| Адрес | Разрядность | Имя | Описание |
| :--- | :--- | :--- | :--- |
| `0xF00900` | 8-бит R | `KEY_IN` | Извлекает очередной символ ASCII / CP866 из аппаратного FIFO (`0`, если очередь пуста). |
| `0xF00901` | 8-бит R | `MOUSE_BTN` | Битовая маска кнопок мыши (`бит 0` = ЛКМ, `бит 1` = ПКМ, `бит 2` = СКМ). |
| `0xF00902` | 8-бит R | `JOY_PAD` | Состояние геймпада / Kempston (`бит 0`=Влево, `1`=Вправо, `2`=Вверх, `3`=Вниз, `4`=Огонь). |
| `0xF00904` | 16-бит R | `MOUSE_X` | Координата X мыши (`0..639`). |
| `0xF00906` | 16-бит R | `MOUSE_Y` | Координата Y мыши (`0..479`). |

### 5. Мост накопителей и сетевого сопроцессора (`0xF00910 – 0xF0092F`)

На **MiSTer FPGA** эти регистры обслуживаются ARM-демоном HPS через интерфейс `user_io` (доступ к SD-карте и сетевому стеку Linux).

| Адрес | Разрядность | Имя | Описание |
| :--- | :--- | :--- | :--- |
| `0xF00910` | 8-бит R/W | `DISK_DEV` | Активное устройство (`0` = виртуальная кассета `.TAP`/`.T68`, `1` = SD-карта / диск `A:`). |
| `0xF00914` | 32-бит R/W | `FILE_NAME_PTR` | Указатель на относительный путь к файлу/папке в ОЗУ (ASCIIZ). |
| `0xF00918` | 32-бит R/W | `FILE_BUF_PTR` | Указатель на буфер данных в ОЗУ (при чтении также возвращает число считанных байт). |
| `0xF0091C` | 8-бит W | `FILE_CMD` | `1`=Сохранить, `2`=Загрузить, `3`=Список файлов, `4`=Удалить, `6`=Создать папку, `7`=Переименовать. |
| `0xF00920` | 32-бит R/W | `FILE_LEN` | Размер файла в байтах (`0xFFFFFFFF` при ошибке). Также `NET_HOST_PTR` для сетевых команд. |
| `0xF00924` | 16-бит R/W | `NET_PORT` | TCP-порт или режим кодировки HTTP (`0`=Авто, `1`=UTF-8, `2`=CP1251, `3`=KOI8-R). |
| `0xF00926` | 32-бит R/W | `NET_BUF_PTR` | Адрес сетевого буфера в ОЗУ. |
| `0xF0092A` | 32-бит R/W | `NET_LEN` | Длина сетевого пакета в байтах или время пинга в мс. |
| `0xF0092E` | 8-бит R | `NET_STATUS` | Статус операции (`0`=Ожидание, `1`=Успех, `0xFF`=Ошибка). |
| `0xF0092F` | 8-бит W | `NET_CMD` | `1`=Ping, `2`=TCP Connect, `3`=Send, `4`=Recv, `5`=Close, `6`=DNS, `8`=HTTP/HTTPS загрузка и парсинг. |
