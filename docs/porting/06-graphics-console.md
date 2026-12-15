# M10 screen console: requirements

Requirements for the M10 task "Console on screen with keyboard input"
(`02-backlog.md`), before its architecture plan. Status: agreed
(2026-12-15). Part A holds the requirements, part B those derived from
them, part C the review of portability to the Atari, and part D the
questions resolved along the way. The architecture plan builds on this
list and is recorded as a decision (D86 onwards).

## A. Agreed requirements

### R1 Screen modes: PAL and NTSC, non-interlaced and interlaced
- Four hires modes:

  | Standard | Mode | Lines | 8x8 font | 8x16 font |
  |---|---|---|---|---|
  | PAL | non-interlaced | 640x256 | 80x32 | 80x16 |
  | PAL | interlaced | 640x512 | 80x64 | 80x32 |
  | NTSC | non-interlaced | 640x200 | 80x25 | 80x12 |
  | NTSC | interlaced | 640x400 | 80x50 | 80x25 |

  (The last two columns give the text grid, in columns x rows, for each font.)
- Each mode needs its own copper list. Interlace needs two copper lists,
  one for the long frame and one for the short frame, swapped at every
  vertical blank.
- The display window, DIW and DDF, and the beam timing follow PAL or
  NTSC.
- The A3000's built-in flicker fixer (Amber, on its 31 kHz output) makes
  interlace stable there; an A1200 flickers.
- Choosing the mode (agreed 2026-12-15):
  - PAL or NTSC is a Config option only; it is not detected.
  - The board's Config sets the default lines (interlaced or not) and
    depth.
  - An ioctl switches them while running and clears the screen.
  - The A3000's default is interlaced, 4 planes and the 8x16 font: 80x32
    on PAL, 80x25 on NTSC.

### R2 1 bitplane (black and white) and 4 bitplanes (16 colours)
- ECS hires allows up to 4 planes.
- Chip RAM per screen: from 32 KB (640x200x1) to 160 KB (640x512x4).
  This fits the A3000's 1-2 MB of chip RAM.
- With 4 hires planes, the display DMA takes the even chip-bus slots, so
  the blitter slows down. The CPU runs from fast RAM and is affected less.
- In the 1-plane mode, SGR colours fall back to reverse video. Bold and
  underline still work.
- The 4-plane mode has the 8 ANSI colours and the 8 bright ones; bold is
  drawn in the bright colour.

### R3 Terminal capability: what libvterm provides
- There is no new requirement for a strict VT220. libvterm covers VT100
  and VT220 and much of xterm, and the `xterm`, `xterm-color`, `ansi` and
  `vt100` entries in `etc/termcap` are acceptable as they are.
  `etc/termcap` gets no new entry.
- Not needed: ReGIS and Sixel.
- Character set:
  - 8-bit ISO Latin-1, with UTF-8 off, since the userland is 8-bit.
  - The DEC Special Graphics set for line drawing, through G0-G3.
  - The font covers these glyphs.
- Terminal replies (DA, DSR, CPR) go back into the tty input queue.
- Keys come out of libvterm's keyboard encoding, including the
  application cursor and keypad modes. The Amiga has F1-F10.

### R4 4.4BSD-Lite2's frame-buffer console (evaluated)
- **hp300:** `hp/dev/ite.c`, `ite_subr.c` and `hp300/dev/ite_*.c`.
  - The emulator is an HP 26xx terminal, not a VT, so its code is not
    used.
  - Its structure is the reference:
    - an emulator separate from the display, with display operations
      for init, putc, cursor, clear and scroll;
    - the font copied into frame-buffer memory that is not displayed;
    - glyph copies and scrolling done by the hardware window mover.
- **sparc:** `rcons` is a Sun/ANSI subset drawn in software; not used.
- **luna68k:** `bmc`/`bmd` is minimal; not used.
- **NetBSD:** `amiga/dev/ite.c` (VT200, BSD 3-clause) is the fallback
  if libvterm fails. `grfabs_cc.c` is the reference for the copper lists
  and the PAL/NTSC and interlace timing.

### R5 Rendering: glyph cache in chip RAM, blitter and copper (agreed)
- **Glyph cache:**
  - One 1-bit glyph set in chip RAM.
  - Colours come from the blitter minterm for each plane:
    - fg 1, bg 0: A
    - fg 0, bg 1: NOT A
    - both 1: all ones, with D only
    - both 0: zero, with D only
- **Drawing a character:**
  - 1 blit per character with 1 plane, 4 with 4 planes.
  - Columns 8 pixels wide are not word-aligned. Odd columns use the
    blitter shift and a masked read-modify-write through C.
  - Measure this against CPU writes to chip RAM. Keep the CPU path where
    it wins, for example for the cursor.
- **Scrolling:**
  - The copper scrolls by moving the bitplane pointers in the copper
    list; the bitplanes are a ring in chip RAM.
  - The blitter clears the new line, and also moves partial regions
    (scroll regions, insert or delete line).
- **Sharing the blitter:** it gets an owner or a queue, so that later
  users (the M18 chipset interface, D56; graphics) can share it.
- **Kernel messages:** `printf` and `panic` draw with interrupts off,
  waiting on the blitter by polling.

### R6 Fonts: 8x8 and 8x16, configurable
- Two fonts: one 8x8 and one 8x16. Both are linked into the kernel
  (about 6 KB, plus the same again as glyphs in chip RAM). The board's
  Config sets the default font, and the mode ioctl (R1) can switch it
  while running (agreed 2026-12-15).
- Converted from a source format (for example BDF or PSF) to a C array
  by a host tool, or committed as C.
- They cover 0x20-0x7e, 0xa0-0xff and the DEC Special Graphics glyphs.
- The licence must allow them in the tree: BSD or public domain, not the
  Topaz ROM font.
- The 8x16 font in the non-interlaced modes gives only 12 rows (NTSC) or
  16 rows (PAL), which is legal but cramped.

### R7 The whole terminal in the kernel (agreed)
- This fits the D66 no-MMU model and gives direct access to the custom
  chips.
- The screen is the console from the first `printf` on, before `init`
  and in `panic`.
- Budget:
  - The kernel region is 512 KB; the A3000 kernel uses about 125 KB
    today.
  - Emulator state goes in the kernel's BSS.
  - The bitplanes and the glyph cache go in chip RAM.

### R8 libvterm's state layer, with our own renderer (agreed)
- libvterm 0.3.3, MIT licence. It is a new kind of source next to D52,
  which the decision records.
- It is vendored and pinned, for example in `sys/m68k/vterm/`.
- Only the state layer is used (about 26 KB of text, measured with
  `-Os` on m68030). The screen layer would cost about 370 KB at 80x64.
- Its callbacks drive the renderer: `putglyph`, `moverect`/`scrollrect`,
  `erase`, `movecursor`, `setpenattr` and `settermprop`.
- Without a cell copy there is no scrollback, and a mode switch clears
  the screen.
- Scrollback is deferred (agreed 2026-12-15). The renderer interface
  (C2) leaves room for showing an older view, so that it can come later.
  Two ways are possible:
  - pixel scrollback in a chip RAM ring larger than the screen, moved by
    the copper (Amiga only; about 160 KB per extra screen at 640x512x4);
  - a portable history of characters and attributes, in memory outside
    the kernel region (about 160 bytes per line).
- What it needs from the kernel:
  - its allocator hooks backed by a static arena;
  - `memcpy`, `memmove`, `memset` and `strncmp`;
  - `snprintf`/`vsnprintf`, which the kernel lacks and which are added
    for it;
  - `abort` mapped to `panic`;
  - small shim headers for `-nostdinc`.
- No wcwidth table is needed, since UTF-8 is off.

## B. Derived requirements
- **D1 Amiga keyboard driver:**
  - CIA-A serial port, with the handshake.
  - Keymaps (agreed 2026-12-15):
    - US is built into the kernel.
    - The other layouts are keymap files loaded from userland through an
      ioctl (a `loadkeys`-style command, as with NetBSD's `kbd`), so
      they cost no kernel space.
    - Layouts to provide: UK, German, French, Swedish/Finnish, Danish,
      Norwegian, Italian, Spanish and Swiss, with the dead keys they
      need for accents.
    - The keymap format belongs to the shared glue (C2), so that the
      Atari keyboard uses it too.
  - Key repeat in software.
  - The Caps Lock LED.
  - The Ctrl-Amiga-Amiga reset warning.
- **D2 Console choice (agreed 2026-12-15):**
  - On the Amiga boards, the screen is always the console: kernel
    messages, `panic` and single-user mode.
  - The serial port is never the console. `/etc/ttys` either runs a login
    on it or leaves it free, for example for SLIP.
  - Until the screen console works, the serial port stays the console,
    as now.
  - `boot-a3000` then has to log in over the serial port and get the
    kernel messages some other way. The kernel keeps a message buffer
    (`subr_log.c`, `msgbuf.h`) but RetroBSD has no `dmesg`. The
    architecture plan decides how.
- **D3 Logins on the screen:**
  - a device node, for example `/dev/ttyv0`;
  - `etc/ttys` with an existing TERM (`xterm-color` or `vt100`);
  - `MAKEDEV` and `rootfs.manifest`.
- **D4 Cursor:** a block drawn with XOR, hidden while drawing. Blinking
  is optional.
- **D5 Bell:** a visual flash. A Paula beep waits for audio (M18).
- **D6 Taking the display:** the kernel takes the display over from
  AmigaOS after loadbsd (copper, DMACON, INTENA) and makes no AmigaOS
  calls.
- **D7 Code split (D64):** the layers and directories in part C, so that
  an Atari port reuses everything above the display and keyboard
  drivers. QEMU `virt` keeps its serial console.
- **D8 Tests, single-purpose (D62):**
  - the emulator glue against a fake renderer, on QEMU or the host;
  - the blitter and copper renderer on WinUAE, comparing chip RAM with
    an expected bitmap;
  - keyboard decoding fed with fake scan codes;
  - `boot-a3000` keeps using the serial console.

## C. Portability: an Atari port later (review)

The Amiga rendering above stays as it is. This part lists what has to be
kept out of the shared code, and the interfaces between them, so that a
later Atari board (the TT030 first, D61) can reuse the console layer.

### C1 How the Atari differs (TT030 Hardware Reference Manual, 11.8)

| | Amiga (OCS/ECS) | Atari TT030 |
|---|---|---|
| Modes | Programmable through the copper: PAL/NTSC, interlace, 1-4 hires planes | Fixed shifter modes: 640x480x4, 1280x960x1, and the ST modes 640x400x1, 640x200x2, 320x200x4 (plus 320x480x8) |
| Bitplane layout | One block per plane (non-interleaved), each with its own pointer | Planes interleaved word by word: 16 pixels are N consecutive words, one from each plane |
| Display memory | Chip RAM | ST RAM (the "dual-purpose" RAM); TT RAM is fast-only |
| Start of display | Bitplane pointers, reloaded by the copper (several times per frame if needed) | One video base register, any 8-byte boundary, loaded once at the start of each frame |
| Hardware help | Blitter and copper | None: no blitter on the TT (the Mega STE and Falcon have one) |
| Palette | COLORxx, 12-bit | ST palette 16 x 12-bit; TT palette 256 x 12-bit |
| Keyboard | CIA-A serial port, Amiga raw key codes | IKBD through the MC6850 ACIA, Atari scan codes |
| Bell | Paula (audio, M18) | YM2149 sound chip |

- **Scrolling (deferred to the Atari port):** the Atari can scroll by
  moving the video base, but its address counter does not wrap. The
  Amiga copper can split the screen into a ring of bitplanes; the Atari
  cannot. So the Atari needs a tall buffer, with a copy back to the top
  when the end is reached, or a CPU copy of the whole screen: 153,600
  bytes at 640x480x4 in ST RAM. The choice is made when the Atari port
  starts (agreed 2026-12-15).
- **Glyphs:** without a blitter, glyphs are drawn by the CPU. An 8-pixel
  column is one byte in each plane's word, so a character is byte
  writes, one per plane per scan line. The glyphs can stay in fast RAM.
- **Text grid:** the screen sizes differ: 80x60 or 80x30 at 640x480, and
  160x120 at 1280x960. So the shared code cannot assume 80 columns,
  PAL/NTSC, or depth 1 or 4.

### C2 Layers

The directory names below are agreed (2026-12-15).

1. **Emulator:** libvterm's state layer, vendored, the same for every
   board (R8). In `sys/m68k/vterm/`.
2. **Console glue (shared):**
   - the tty driver and the `cnputc` console;
   - the libvterm callbacks;
   - mapping SGR attributes to colour indexes, using the depth the
     backend reports: 1 is reverse video, 2 is 4 colours, 4 is 16, 8 is
     16 (or 256 later);
   - the cursor and its blink (through `timeout`);
   - the keyboard path from key events to libvterm keys;
   - the fonts (R6).

   It works in character cells only and never touches pixels. In
   `sys/m68k/cons/`.
3. **Renderer interface:** a table of operations on character cells.
   The hp300 `ite` switch and NetBSD's `wsdisplay` emulops are the
   models:
   - `init(mode)`, with a list of modes the backend offers (columns,
     rows, depth, name);
   - `putchar(row, col, glyph, fg, bg, attr)`;
   - `copyrows(src, dst, n)` and `eraserows(row, n, bg)`, plus a
     `scroll(top, bottom, n)` that the backend may speed up, for
     example with the copper;
   - `copycols` and `erasecols` on one row (insert and delete character);
   - `cursor(on, row, col)`;
   - `setpalette(index, r, g, b)` in 4 bits per gun, the precision both
     machines share;
   - `bell()`, which may do nothing;
   - `sync()`: wait until all drawing is finished. `panic` and the
     interrupt-off console call it.
4. **Shared CPU planar renderer:** one planar text renderer, with its
   memory layout given as numbers:
   - bytes per scan line;
   - the step from one plane to the next: the plane size on the Amiga,
     2 bytes on the Atari;
   - the step from one 16-pixel group to the next: 2 bytes on the Amiga,
     2 x depth on the Atari.

   It is the whole Atari renderer, plus the Atari scroll by video base
   and CPU copy. On the Amiga it is the fallback where the CPU beats the
   blitter (R5): the cursor, `panic` before the blitter is set up, and
   the reference picture the tests compare against. It can also be
   tested on the host with no hardware.
5. **Display backends:**
   - The Amiga backend uses the blitter, copper, chip RAM, PAL/NTSC and
     interlace (R1, R2, R5). The custom-chip code goes in
     `sys/m68k/amiga/` and is shared by the A3000 and A1200, as
     `sys/m68k/scsi/` is.
   - The Atari backend uses the shifter registers, ST RAM, the
     video-base scroll and the CPU planar renderer. It goes in
     `sys/m68k/atari/`.
   - Board files only name which backend and addresses they use.
6. **Keyboard drivers:**
   - Each one turns the board's scan codes into shared key events: a key
     code plus pressed or released.
   - The shared glue keeps the modifier state, key repeat and the keymap
     tables: one per keyboard family (Amiga, Atari), then a layout table
     (US first).
   - The keyboard drivers are the Amiga CIA-A driver and the Atari IKBD
     driver (ACIA); the ACIA is shared with the IKBD's mouse and joystick
     reports.

### C3 Build-time configuration (kconfig)
- `device cons`, or a similar name, selects the shared glue, the
  emulator and the CPU renderer.
- `device amifb` / `device amikbd` and later `device ttfb` / `device ikbd`
  select the backends. They are listed in the shared `files.kconf` with
  `optional`, like `ahsc`.
- The default font (R6) and the default mode (R1) are Config options,
  so that each board configuration chooses its own.
- `board.h` gains the hooks the glue needs: which backend is the early
  console, and the allocation of display memory (chip RAM or ST RAM).
  The allocation is part of the M18 chipset interface (D56).

### C4 What must not leak into the shared code
- The blitter, minterms, the copper, chip RAM, PAL/NTSC, interlace and
  the long/short frame swap.
- A fixed 80 columns or row count, a fixed depth, or a ring-buffer
  screen.
- Pixel addresses. The glue speaks cells and colour indexes only.
- Amiga raw key codes. Key events are shared codes, translated by the
  keyboard driver.

## D. Open questions (all resolved 2026-12-15)
1. Choosing the mode: resolved, see R1.
2. Choosing the font: resolved, see R6.
3. The default console: resolved, see D2 in part B.
4. Keyboard layouts: resolved, see D1 in part B.
5. Scrollback: resolved, see R8 (deferred).
