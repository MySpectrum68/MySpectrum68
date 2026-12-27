ALT-DOS 68 BASIC — Comprehensive Programmer's Reference Manual
ALT-DOS 68 BASIC is an extended 32-bit BASIC dialect for the Motorola 68000 processor (MySpectrum68 platform). It combines classic Sinclair ZX Spectrum 48K/128K BASIC, structured Sinclair QL SuperBASIC constructs, Laser BASIC / Beta BASIC graphics and sprite extensions, the ALT-DOS 68 (FAT16) filesystem, a TCP/IP networking stack, and a built-in native M68000 machine code compiler (COMPILE).
1. Editor Modes & Controls
The firmware provides two built-in BASIC environments:
Classic BASIC — classic ZX Spectrum command-line interface. At the bottom of the screen is a dynamically expanding command window (automatically growing upward from 1 to 6 lines / 238 characters as you type long statements), with the program listing displayed above. Statements entered without a line number execute immediately; lines starting with a number (10 PRINT "HI") are stored in the program.
Modern BASIC — full-screen text editor supporting mouse navigation, selection, clipboard copy/paste (Ctrl+C/Ctrl+V), Cyrillic (CP866), and function keys:
F1 — Quick Help overlay
F2 — Save program to Disk A: (DSAVE)
F3 — Load program from Disk A: (DLOAD)
F4 — Clear program in memory (NEW)
F5 — Run program (RUN)
F6 — Save program to Virtual Tape T: (SAVE)
F7 — Load program from Virtual Tape T: (LOAD)
F8 — Compile program into a native M68000 .BIN executable (COMPILE)
Esc — Break / interrupt running program (BREAK)
2. Data Types & Variables
Numeric Variables: 32-bit 16.16 fixed-point numbers (range -32768.0000 to +32767.9999, precision 1/65536 ≈ 0.000015). Long variable names consisting of letters, digits, and underscores are supported (SCORE, PLAYER_X, SPEED2).
String Variables: end with $ (NAME$, CMD$, A$), up to 255 characters long, with full CP866 Cyrillic and Latin support.
Arrays: 1D and 2D numeric arrays (DIM A(100), DIM MAP(20, 15)). Indexing starts at 0 (N + 1 elements allocated).
String Slicing: classic Sinclair substring extraction syntax: A$(start TO end) (1-based character indexing).
3. Screen, Text & Color Control
The display consists of two independent hardware layers:
Graphics Layer (640 × 480, 256 colors) — pixel framebuffer located at 0x120000 or 0x220000.
Text Overlay Layer (TEXT_RAM) — rendered on top of the graphics layer. When PAPER 0 is active, character backgrounds are transparent so underlying graphics remain visible; when PAPER 1..15 is set, cells are filled with an opaque background color.
Statement	Syntax	How It Works & Usage Examples
CLS	CLS	Clears both the 640×480 graphics layer and the TEXT_RAM overlay using the current PAPER color, and resets the text cursor to (0, 0).
BORDER	BORDER c	Sets the screen border color (0..15) around the active 640×480 display area (standard ZX Spectrum palette: 0 = black, 1 = blue, 2 = red, 3 = magenta, 4 = green, 5 = cyan, 6 = yellow, 7 = white).
INK	INK c	Sets the foreground color (0..15) for all subsequent text (PRINT, CHAR) and graphics drawing commands (PLOT, DRAW, LINE, CIRCLE, BOX).
PAPER	PAPER c	Sets the text background color (0..15) and screen fill color for CLS. Setting PAPER 0 makes text backgrounds transparent, allowing text to be printed over graphics without erasing artwork.
STRIP	STRIP c	(Sinclair QL) Sets the background strip color (0..15) directly behind printed characters, allowing highlighted text banners over graphics.
BRIGHT	BRIGHT n	Controls ZX Spectrum high-brightness mode: n = 1 adds +8 to current INK and PAPER values (selecting bright palette colors 8..15); n = 0 restores normal brightness (0..7).
INVERSE	INVERSE n	When n = 1, swaps the current INK and PAPER values for inverse video text output.
OVER	OVER n	Sets ZX Spectrum overprint mode (0 = normal overwrite, 1 = overprint onto existing screen contents).
FLASH	FLASH n	Sets text flash attribute (1 = enable flashing, 0 = disable).
SPECTRUM	SPECTRUM	(ZX Spectrum 128K) Immediately switches the display to the classic ZX Spectrum 48K/128K appearance: white border, white paper, black ink, large 16×16 font, and clears the screen (BORDER 7: PAPER 7: INK 0: FONT 3: CLS).
FONT	FONT m	Switches the text grid mode and clears the screen: FONT 1 = 80×30 (8×16 font), FONT 2 = 80×50 (compact 8×8 font), FONT 3 = classic 40×30 (large 16×16 font).
CSIZE	CSIZE w, h	(Sinclair QL) Switches character size mid-screen without clearing the display: CSIZE 0, 0 selects 8×8, CSIZE 1, 0 selects 8×16, and CSIZE 1, 1 selects 16×16.
PRINT	PRINT [AT r,c;] [TAB n;] expr [; or ,]	Outputs strings and numbers to the text overlay. AT r, c moves the cursor to row r (0..29 or 0..49) and column c (0..39 or 0..79). TAB n advances to column n. A trailing semicolon ; suppresses the newline; a comma , inserts tab spacing.
CHAR	CHAR x, y, text$	(Beta BASIC) Draws text$ at arbitrary pixel coordinates (x, y) (x = 0..639, y = 0..479), independent of the character grid. Ideal for graph labels and custom UI elements.
CURSOR	CURSOR x, y	(Sinclair QL) Moves the text print cursor to the specified pixel coordinates (x, y).
WINDOW	WINDOW x, y, w, h	Restricts PRINT text output to a rectangular window at (x, y) with width w and height h pixels. Calling WINDOW with no arguments restores full-screen 640×480 output.
INPUT	INPUT ["prompt";] var	Displays an optional prompt string and waits for keyboard input terminated by Enter. Stores text into string variables (INPUT A$) or parses integer and decimal numbers (3.14, -12.5) into numeric variables (INPUT X).
3. Screen, Text & Color Control
Экспортировать в Таблицы
4. Graphics, Hardware Scroll & Video Pages
Graphics screen resolution: 640 × 480 pixels, 256 colors (32-bit ARGB hardware palette located at 0xF00100..0xF004FF).
Statement	Syntax	How It Works & Usage Examples
PLOT	PLOT x, y	Plots a single pixel of INK color at (x, y) (0..639, 0..479) and updates the internal plot cursor used by subsequent DRAW commands.
DRAW	DRAW dx, dy [, angle]	Draws a line in INK color from the last PLOT position by relative offset (dx, dy) pixels and updates the plot cursor. If an optional angle (in degrees) is supplied, draws a curved arc between the start and end points.
LINE	LINE x1, y1 TO x2, y2	Draws a straight line in INK color between absolute coordinates (x1, y1) and (x2, y2). A comma is also accepted instead of TO: LINE 10, 10, 200, 150.
CIRCLE	CIRCLE x, y, r	Draws a circle centered at (x, y) with radius r pixels in INK color. When FILL 1 is active, draws a solid filled disk.
BOX	BOX x1, y1, x2, y2	Draws a rectangle outline in INK color between opposite corners (x1, y1) and (x2, y2). When FILL 1 is active, draws a solid filled rectangle.
FILL	FILL x, y or FILL 0 / 1	Dual-mode command: when given two coordinates (FILL 320, 240), flood-fills the enclosed region starting at (x, y) with INK color; when given one argument (FILL 1 or FILL 0), enables or disables automatic interior filling for CIRCLE and BOX.
PAN	PAN dx	(Sinclair QL / Hardware) Smooth hardware horizontal scroll of the entire graphics screen by dx pixels (updates SCROLL_X register at 0xF00008 with wrap-around 0..639). Executes at full 60 fps with zero CPU pixel copying.
SCROLL	SCROLL dy	(Sinclair QL / Hardware) Smooth hardware vertical scroll of the entire graphics screen by dy pixels (updates SCROLL_Y register at 0xF0000A with wrap-around 0..479).
HWSCROLL	HWSCROLL x, y	Sets exact absolute hardware scroll offsets SCROLL_X = x (0..639) and SCROLL_Y = y (0..479). Calling HWSCROLL 0, 0 resets screen alignment.
WSCROLL	WSCROLL x1, y1, x2, y2, dx, dy	(Laser BASIC) Scrolls an arbitrary rectangular screen window (x1, y1)-(x2, y2) by dx pixels horizontally and dy pixels vertically, filling vacated edges with PAPER. Allows scrolling a playfield without moving a score HUD.
PAGE	PAGE p or PAGE draw, view	(SAM / Mega BASIC) Controls double buffering via the hardware VIDEO_BASE register (0xF00000). PAGE 0 displays the primary video page (0x120000), while PAGE 1 switches to the shadow page (0x220000) for flicker-free animation.
VIEW	VIEW "filename"	Loads and displays an image file from Disk A: (supports .BMP, ZX Spectrum .SCR, .PCX, .GIF, .JPG) and waits for a keypress.
4. Graphics, Hardware Scroll & Video Pages
Экспортировать в Таблицы
5. Hardware Sprites & Audio
The video controller provides 64 independent hardware sprites (attribute table at 0xF00500, 16×16 pattern RAM at 0x1E0000). The audio subsystem includes a system beeper (0xF00700), dual 3-channel AY-3-8910 / YM2149 chips (TurboSound, 0xF00710 and 0xF00720), and an 8-channel DMA PCM sampler (0xF00800).
Statement	Syntax	How It Works & Usage Examples
SPRITE	SPRITE n, x, y [, pat]	Enables hardware sprite n (0..63), places it at screen coordinates (x, y) (negative values are supported for smooth off-screen entry), and assigns pattern pat (0..255).
SPRATTR	SPRATTR n, flags	Sets sprite n attribute bitmask: bit 0 (1) = sprite enable, bit 1 (2) = 32×32 magnified size instead of 16×16, bit 2 (4) = horizontal mirror, bit 3 (8) = vertical mirror.
SPRCLR	SPRCLR	Immediately disables all 64 hardware sprites.
SPCOL(s1, s2)	IF SPCOL(0, 1) THEN ...	(Laser BASIC) Built-in collision detection function for active sprites s1 and s2. Returns 1 if their bounding boxes overlap, or 0 otherwise.
BEEP	BEEP dur, pitch	Plays a tone on the system beeper for dur seconds (supports fractional values such as BEEP 0.1, 12) at pitch semitones relative to Middle C (0 = C4, 12 = C5, -12 = C3).
PLAY (MML)	PLAY "MML1" [, "MML2", "MML3"]	(ZX Spectrum 128K) Plays up to three concurrent music channels on the AY-3-8910 using MML notation: O4 = octave (1..7), T120 = tempo, L4 = note length, C D E F G A B = notes (#/+ sharp, - flat), R = rest, V15 = volume.
PLAY (AY)	PLAY chip, ch, note [, vol]	Direct low-level control of channel ch (0..2) on AY chip chip (0 or 1): sets frequency by note number note (0..95) and volume vol (0..15, 0 mutes channel).
SOUND	SOUND chip, reg, val	Directly writes byte val (0..255) into register reg (0..15) of AY sound chip chip (0 or 1) for noise generators, hardware envelopes, and sound effects.
SAMPLE	SAMPLE ch, addr, len, rate, vol [, loop]	Triggers hardware playback of an 8-bit unsigned PCM sample from RAM at addr, byte length len, sample rate rate Hz (e.g. 11025 or 22050), and volume vol (0..127) on channel ch (0..7). Setting loop = 1 loops the sample continuously.
SMPSTOP	SMPSTOP ch	Stops PCM playback on channel ch (0..7). Passing -1 (SMPSTOP -1) stops all 8 channels simultaneously.
5. Hardware Sprites & Audio
Экспортировать в Таблицы
6. Control Flow, Loops & Procedures
Statement	Syntax	How It Works & Usage Examples
IF ... THEN ... ELSE	IF cond THEN stmt [: stmt] or block IF ... ELSE ... ENDIF	Supports three forms: 1) short ZX Spectrum jump (IF X = 5 THEN 100 jumps to line 100); 2) single-line (IF X > 0 THEN PRINT "OK" ELSE PRINT "NO"); 3) multi-line structured block IF cond THEN ... ELSE ... ENDIF.
FOR ... TO ... STEP / NEXT	FOR I = 1 TO 10 [STEP 2] ... NEXT I	Counter loop supporting fractional and negative step increments (e.g., FOR A = 10 TO 0 STEP -0.5).
WHILE ... ENDWHILE	WHILE cond ... ENDWHILE	Pre-condition loop: executes body while cond evaluates to true.
REPEAT ... UNTIL	REPEAT ... UNTIL cond	Post-condition loop: executes body at least once and exits when cond becomes true.
EXIT	EXIT	(Sinclair QL) Immediately exits the innermost active loop (FOR, WHILE, or REPEAT) and transfers execution past NEXT / ENDWHILE / UNTIL without using GOTO.
SELECT / CASE / ENDSELECT	SELECT ON X / CASE 1, 2 / CASE ELSE / ENDSELECT	(Sinclair QL) Structured multi-branch selection matching expression X. Each CASE accepts a single value or comma-separated list (CASE 13, 32). CASE ELSE (or CASE REMAINDER) executes when no case matches.
GOTO / GOSUB / RETURN	GOTO 100, GOSUB 500, RETURN	GOTO performs an unconditional jump to the target line number. GOSUB calls a subroutine pushing the return address onto a 32-level stack; RETURN resumes execution after the call.
ON ... GOTO / GOSUB	ON X GOTO 100, 200, 300	Computed branch: jumps to 100 when X = 1, 200 when X = 2, 300 when X = 3. ON X GOSUB ... works identically for subroutines.
DEF PROC / ENDPROC / LOCAL	DEF PROC DRAW_HERO(X, Y) / LOCAL T / ENDPROC	(Sinclair QL) Defines a named procedure with formal parameters. Inside a procedure, LOCAL T, K saves the previous values of variables T and K and automatically restores them upon ENDPROC (enabling safe recursion). Invoke via PROC DRAW_HERO(100, 50) or DRAW_HERO(100, 50).
DEF FN / FN	DEF FN HYP(A, B) = SQR(A*A + B*B)	Defines a single-line user function. Evaluated inside any numeric expression via LET C = FN HYP(3, 4).
DATA / READ / RESTORE	DATA 10, 20, "HERO", READ X, Y, N$, RESTORE [line]	Stores inline constants in program lines. READ sequentially assigns values to variables. RESTORE resets the read pointer to the start of the program or to a specific line (RESTORE 500).
SWAP	SWAP A, B or SWAP A$, B$	Swaps the contents of two numeric or two string variables in place.
PAUSE / WAIT	PAUSE frames, WAIT addr, mask [, xor]	PAUSE n suspends execution for n frames (1/50 sec; interrupted by any keypress; PAUSE 0 waits indefinitely for a key). WAIT polls memory byte addr until ((PEEK(addr) XOR xor) AND mask) is non-zero.
6. Control Flow, Loops & Procedures
Экспортировать в Таблицы
7. Built-in Functions
Mathematical Functions:
SIN(x), COS(x), TAN(x) — trigonometric functions (x in radians).
ATN(x), ASN(x), ACS(x) — inverse trigonometric functions (arctangent, arcsine, arccosine).
EXP(x), LN(x) — exponential 
𝑒
𝑥
𝑒
𝑥
⁠ and natural logarithm 
l
n
(
𝑥
)
⁠.
SQR(x) — square root; ABS(x) — absolute value; INT(x) — floor integer part; SGN(x) — sign (-1, 0, or 1).
RND(n) — pseudo-random number generator (0 or no arg returns fractional [0..1), n > 0 returns integer 1..n, n < 0 seeds the generator with n).
PI — constant 
𝜋
≈
3
.
1
4
1
5
9
⁠; MOD — integer modulo (10 MOD 3 = 1); ^ — exponentiation (2 ^ 8 = 256).
String Functions:
LEN(A$) — string length in characters.
CODE(A$) — numeric character code (0..255 in CP866) of the first character.
CHR$(n) — returns a single-character string for code n (0..255).
STR$(n) — converts numeric value n to a string.
VAL(A$) — evaluates numeric value of a string (e.g., VAL("3.14") = 3.14).
VAL$(A$) — evaluates a string expression contained within a string.
INKEY$ — non-blocking keyboard scan: returns the pressed key character or "" if no key is pressed.
SCREEN$(r, c) — reads the character located in TEXT_RAM at row r, column c.
INSTR(hay$, ndl$) — searches for substring ndl$ inside hay$ and returns the 1-based index of the first match, or 0 if not found.
Screen, Input & M68000 Hardware:
POINT(x, y) — returns 1 if pixel (x, y) differs from current PAPER, or 0 if it matches the background.
ATTR(r, c) — returns the attribute byte (PAPER << 4 | INK) at character cell (r, c).
JOY(1) / JOY(2) — returns the 16-bit button bitmask for gamepad 1 or 2 (bits: 0 = Right, 1 = Left, 2 = Down, 3 = Up, 4 = A/Fire, 5 = B, 6 = X, 7 = Y, 8 = Start).
MOUSEX, MOUSEY, MOUSEB — current screen coordinates of the mouse pointer (0..639, 0..479) and mouse button bitmask (1 = left button, 2 = right button).
PEEK(addr), DPEEK(addr), LPEEK(addr) — direct memory read of a byte (8-bit), word (16-bit), or longword (32-bit) from M68000 address space.
IN(port) — reads an I/O port (IN(254) returns the current keycode).
USR(addr) / USR("A") — calls machine code at addr or returns the font glyph address for character "A".
8. System, Disk, Tape & Network Commands
Command	Syntax	How It Works & Usage Examples
DIR / CAT	DIR, CAT	DIR lists files on Disk A: (FAT16). CAT lists all .TAP files on Virtual Tape T:.
DSAVE / DLOAD	DSAVE "GAME", DLOAD "GAME"	Saves and loads BASIC programs as .BAS files on Disk A:.
SAVE / LOAD	SAVE "GAME", LOAD "GAME"	Saves and loads BASIC programs from Virtual Tape T: (.TAP files).
MERGE / DMERGE	DMERGE "LIB.BAS"	Merges lines from the specified file into the active program in memory without deleting existing lines (useful for loading procedure libraries).
BLOAD	BLOAD "SPRITES.BIN", addr	Loads a binary file from Disk A: directly into M68000 RAM starting at addr (e.g., BLOAD "SPR.BIN", 1966080 loads sprite patterns into 0x1E0000).
FOPEN / FPRINT / FCLOSE	FOPEN "REPORT.TXT", FPRINT A$, FCLOSE	Creates a text file on Disk A:, writes formatted strings and numbers via FPRINT (using standard PRINT syntax), and flushes the file to disk on FCLOSE.
ERA / TYPE	ERA "OLD.BAS", TYPE "NOTES.TXT"	ERA (alias DEL) deletes a file from Disk A:. TYPE prints the contents of a text file to the screen.
RENUM / DELETE	RENUM [start, step], DELETE l1 TO l2	(Beta BASIC) RENUM 10, 10 renumbers all program lines in memory. DELETE 100 TO 250 removes lines 100 through 250.
POKE / DPOKE / LPOKE	POKE a, v, DPOKE a, v, LPOKE a, v	Direct write of a byte (8-bit), word (16-bit), or longword (32-bit) to physical M68000 RAM or memory-mapped I/O address a.
OUT / CALL	OUT 254, 2, CALL addr	OUT writes a byte to an I/O port (port 254 controls BORDER color). CALL transfers execution to M68000 machine code at addr.
COMPILE	COMPILE "MYGAME.BIN"	Built-in native compiler: translates the current BASIC program into pure Motorola 68000 machine code at 0x1C0000 and writes a standalone .BIN executable to Disk A:.
PING / NSLOOKUP / ARP	PING "8.8.8.8", NSLOOKUP "ya.ru", ARP	Built-in TCP/IP network diagnostic utilities: ICMP echo (PING), DNS hostname resolution (NSLOOKUP), and ARP neighbor table inspection (ARP).
COPY	COPY	Captures the full 640×480 graphics framebuffer (307,200 bytes) to SCRDUMP.RAW on Disk A:.
OBNAV / PAINT / MESH / IRC	OBNAV, PAINT ["PIC.BMP"], MESH, IRC	Launches built-in system applications (OB-Navigator file manager, CatEye-68 graphics editor, Meshtastic client, or IRC client) directly from the BASIC command prompt.
8. System, Disk, Tape & Network Commands
Экспортировать в Таблицы
9. Complete Example Program
basic
10 SPECTRUM : BORDER 1 : PAPER 0 : INK 7 : CLS
20 FILL 1 : INK 2 : CIRCLE 320, 240, 80
30 FILL 0 : INK 14 : BOX 40, 40, 600, 440
40 INK 10 : CHAR 210, 20, "ALT-DOS 68 BASIC M68000"
50 FOR I = 1 TO 60
60   PAN 4 : SCROLL 2
70   PAUSE 1
80 NEXT I
90 HWSCROLL 0, 0
100 BEEP 0.1, 12 : BEEP 0.1, 16 : BEEP 0.2, 24

Используйте код с осторожностью.
