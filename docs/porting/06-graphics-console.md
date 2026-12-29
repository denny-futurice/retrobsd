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
    - ~~Layouts to provide: UK, German, French, Swedish/Finnish, Danish,
      Norwegian, Italian, Spanish and Swiss, with the dead keys they
      need for accents.~~ (superseded by D95) Layouts: US and
      Finnish/Swedish, with the dead keys they need for accents.
    - The keymap format belongs to the shared glue (C2), so that the
      Atari keyboard uses it too.
  - Key repeat in software.
  - The Caps Lock LED.
  - The Ctrl-Amiga-Amiga reset warning: KDAT held while process 0
    syncs the disks (D96).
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

## E. Architecture (D86)

This part turns parts A to D into the drivers, interfaces and tasks. The
console driver keeps its historic BSD name, `ite` ("internal terminal
emulator", as in 4.4BSD hp300 and NetBSD amiga).

### E1 Pieces and where they live

| Piece | Files | kconfig | Shared or board |
|---|---|---|---|
| libvterm 0.3.3, state layer only | `sys/m68k/vterm/` (vendored, unchanged) plus `vterm_shim.h`, `vterm_kern.c` | `device ite` | shared |
| Console glue: tty, console, libvterm callbacks, colours, cursor, mode ioctl | `sys/m68k/cons/ite.c`, `sys/include/iteioctl.h` | `device ite` | shared |
| Keyboard glue: modifiers, dead keys, repeat, keymaps | `sys/m68k/cons/itekbd.c`, `itekbd.h`, built-in US map `kmap_us.c`, map format `sys/include/kmap.h` (D95) | `device ite` | shared |
| Fonts 8x8 and 8x16 | `sys/m68k/cons/fonts/font8x8.c`, `spleen8x16.c`, each a `struct itefont` | `device ite`; `options "ITE_FONT8=..."`, `"ITE_FONT16=..."` name the structs (D87) | shared |
| CPU planar renderer | `sys/m68k/cons/planar.c`, `planar.h`; renderer types in `itedisp.h` | `device ite` | shared |
| Amiga display: chip RAM, copper, blitter | `sys/m68k/amiga/amifb.c`, `amiblit.c` (the blits, D88), `chipmem.c`, `custom.h` | `device amifb` | Amiga chips |
| Amiga keyboard: CIA-A serial port | `sys/m68k/amiga/amikbd.c` | `device amikbd` | Amiga chips |
| Board glue: interrupts, early console | `sys/m68k/a3000/board.c` | | board |

- The Amiga custom-chip and CIA definitions are in
  `sys/m68k/amiga/custom.h`, so that the A1200 can use them too.
  `a3000.h` includes it.
- `sys/m68k/cons.c` (the `/dev/console` indirection) stays as it is. The
  new directory `sys/m68k/cons/` holds the screen console.

- **Fonts can be replaced:** each font is one C file that defines a
  `struct itefont` (width, height, first and last code point, and the
  bitmaps, one byte per glyph line), generated by a host script from a
  BDF file in `sys/m68k/cons/fonts/`. The DEC graphics glyphs are a
  separate BDF that the script merges into slots 0x01-0x1F of any font.
  Changing a font means adding its BDF, running `make` in `fonts/`,
  listing the C file in `files.kconf` and naming its `itefont_<name>` in
  the Config option; the code doesn't change. kconfig options with a
  value cannot select files, so the options name the struct and every
  listed font is linked (D87).

- **How the pieces connect,** on the A3000 as built in tasks 1-5. Solid
  arrows are output, dashed arrows keyboard input. Everything in
  `cons/` and `vterm/` is shared; a board supplies a `struct itedisplay`,
  a keyboard that calls `itekbd_key()`, and the setup in its `board.c`,
  so an Atari backend would replace the Amiga box and draw everything
  with `planar.c` (E4, E5). The scroll of the whole screen moves no
  pixels: the bitmap is a ring and `amifb` rewrites the copper list set
  not shown, then switches to it.

```mermaid
flowchart TD
    subgraph User["User space"]
        getty["getty / login / sh<br/>TERM=amigaterm-color"]
        dmesg["dmesg"]
    end

    subgraph MI["Machine-independent kernel"]
        printf["printf / log"]
        msgbuf["msgbuf<br/>subr_log.c"]
        tty["tty layer<br/>tty.c, line discipline"]
    end

    subgraph Cons["sys/m68k: console switch"]
        cons["cons.c<br/>/dev/console, cnputc<br/>CONS_MAJOR = ITE_MAJOR"]
        uart["a3000/ser.c<br/>Paula serial, /dev/tty0"]
    end

    subgraph ITE["sys/m68k/cons: board-independent terminal (D86)"]
        ite["ite.c<br/>/dev/ttye0, itestart, iteputc<br/>vterm callbacks to display ops"]
        vterm["libvterm<br/>sys/m68k/vterm<br/>parser, state, keyboard"]
        itekbd["itekbd.c<br/>modifiers, dead keys, repeat"]
        kmap["kmap_us.c or loaded map<br/>struct kmap"]
        fonts["fonts<br/>font8x8 / spleen8x16"]
        itedisp{{"struct itedisplay<br/>init, putc, copyrows, eraserows,<br/>copycols, erasecols, scroll,<br/>cursor, setcolor, bell, sync"}}
        planar["planar.c<br/>CPU bitplane rendering"]
    end

    subgraph Amiga["sys/m68k/amiga: Amiga backend"]
        amifb["amifb.c<br/>amifb_display, modes,<br/>ring buffer, amifb_vbl"]
        amiblit["amiblit.c<br/>glyph blits, line copy/erase"]
        chipmem["chipmem.c<br/>chip RAM allocator"]
        amikbd["amikbd.c<br/>CIA-A serial, handshake"]
    end

    subgraph HW["Hardware (chip RAM and custom chips)"]
        glyphs[("glyph cache")]
        bitmap[("bitplanes<br/>640x512, 4 planes")]
        copper["Copper lists<br/>double set, COP1LC switch"]
        blitter["Blitter"]
        denise["Display"]
        ciaa["CIA-A SDR<br/>keyboard"]
    end

    board["a3000/board.c<br/>itecninit, amikbd_cninit,<br/>interrupt dispatch, d7 boothowto"]

    getty -- "write" --> tty
    printf --> cons
    printf --> msgbuf
    msgbuf -- "/dev/klog" --> dmesg
    cons -- "cdevsw ITE_MAJOR" --> ite
    cons -. "cons_uartcopy (loadbsd -v)" .-> uart
    tty -- "itestart" --> ite
    ite -- "vterm_input_write" --> vterm
    vterm -- "state callbacks" --> ite
    ite --> itedisp
    fonts --> ite
    itedisp -- "implemented by" --> amifb
    amifb -- "blits" --> amiblit
    amifb -- "column ops, cursor" --> planar
    amifb --> chipmem
    chipmem --> glyphs
    chipmem --> bitmap
    chipmem --> copper
    amiblit --> blitter
    blitter -- "glyph cache to screen" --> bitmap
    glyphs --> blitter
    planar --> bitmap
    amifb -- "scroll: rewrite unseen set" --> copper
    copper -- "bitplane pointers" --> denise
    bitmap --> denise

    ciaa -. "level 2 interrupt" .-> board
    board -. "amikbdintr" .-> amikbd
    amikbd -. "itekbd_key(code, up)" .-> itekbd
    kmap -.-> itekbd
    itekbd -. "ite_char / ite_key" .-> ite
    ite -. "vterm_keyboard_*" .-> vterm
    vterm -. "output callback, ite_input" .-> tty
    tty -. "read" .-> getty

    board -- "attach at boot" --> ite
```

### E2 Device and console
- `ite` is a tty driver with character major 7. That slot is unused,
  left over from PIC32 USB serial (`UARTUSB_MAJOR`), and becomes
  `ITE_MAJOR`. Its node is `/dev/ttye0`, the name NetBSD amiga uses.
- Its `r_write` is the polled console output and `r_read` the polled
  keyboard input, so that `cnputc`/`cngetc` in `cons.c` work unchanged
  with `CONS_MAJOR=ITE_MAJOR`.
- Output from the tty, or from `cnputc`, goes into libvterm, whose
  callbacks call the renderer. The console path renders synchronously,
  with interrupts at `spltty`. `itestart` draws its queue 64 bytes at a
  time and returns to the caller's priority between chunks (D94).
  `panic` ends with `sync()`.
- Early console: `board_startup()` calls `itecninit()`. It picks the
  board's display and keyboard backends, sets up the default mode, and
  from then on `printf` draws on the screen.

### E3 libvterm in the kernel
- The library is copied unchanged from the 0.3.3 release: `vterm.c`,
  `parser.c`, `state.c`, `pen.c`, `encoding.c`, `keyboard.c`,
  `unicode.c`, `include/vterm.h` and `vterm_keycodes.h`. Left out:
  `screen.c`, `mouse.c`. Measured with `-Os`: 25 KB text, 0.5 KB data.
- `vterm_shim.h` replaces `stdio.h`, `stdlib.h`, `string.h`,
  `stdint.h`, `stdbool.h` and `stdarg.h` for `-nostdinc`.
  `vterm_kern.c` provides:
  - `vsnprintf`/`snprintf`, a small formatter for the replies (`%d`,
    `%s`, `%c`, `%x`);
  - `strncpy` and `abs`, which the kernel lacks;
  - `abort` as `panic`;
  - a stub `vterm_screen_free`.
  The `fprintf` calls are only under `DEBUG`.
- Allocation: `vterm_new_with_allocator`, with a bump allocator over a
  static arena in BSS (a few KB, sized for 160x120). A mode switch frees
  the whole arena and creates a new `VTerm`.
- Character set:
  - libvterm runs in UTF-8 mode. Without UTF-8 it decodes 0xA0-0xFF
    through a 94-character ASCII set and loses Latin-1. It has no Latin-1
    set to designate.
  - Output: the glue converts each byte from 0xA0 to 0xFF to its two-byte
    UTF-8 form, and each 8-bit C1 control (0x80-0x9F) to its 7-bit
    `ESC Fe` form.
  - Display: libvterm's code points then reach `putglyph`. The renderer
    maps U+0020-U+00FF straight to glyphs, and the DEC Special Graphics
    code points (U+2500 box drawing, U+25C6, U+2592 and others) to the
    font's slots 0x00-0x1F.
  - Input: the keyboard's Latin-1 characters go to the tty directly, but
    only when the tty has `PASS8`. Otherwise the key is dropped and the
    bell rings, so a stripped byte never appears as the wrong ASCII
    letter. Only special keys go through `vterm_keyboard_key`; its
    output, and the replies, are ASCII.
  - The rest of the system is 7-bit, checked when this plan was written:
    - The tty strips input to 7 bits without `PASS8`, strips output
      without `LITOUT` or `RAW`, and marks literal-next characters with
      bit 0200 in cooked mode.
    - `sh`, `csh` and `ed` use bit 0200 as a quote flag.
    - libc's `ctype` has classes only for ASCII. With m68k GCC's signed
      `char`, `isprint(*p)` on a byte at or above 0x80 reads before
      `_ctype_[]`.
    - Normally, then, only 7-bit text reaches the console, and line
      drawing uses the DEC graphics switch (`ESC ( 0`, SO/SI). The
      Latin-1 path above is kept so that the console is already right
      for `stty pass8 litout` and for an 8-bit-clean system later.
  - This needs no local change to libvterm. The vendored copy stays
    identical to the release.

### E4 Renderer interface (shared)
```c
struct itemode {                /* one entry per mode the backend offers */
    const char *name;           /* e.g. "pal-lace-4" */
    u_short width, height;      /* pixels */
    u_char depth;               /* bitplanes: 1, 2, 4 or 8 */
};
struct itedisplay {
    const struct itemode *modes;
    int nmodes;
    int  (*init)(int mode, const struct itefont *font, int *cols, int *rows);
    void (*putc)(int row, int col, int glyph, int fg, int bg, int attr);
    void (*copyrows)(int src, int dst, int n);
    void (*eraserows)(int row, int n, int bg);
    void (*copycols)(int row, int src, int dst, int n);
    void (*erasecols)(int row, int col, int n, int bg);
    int  (*scroll)(int top, int bottom, int n, int bg);  /* 0: not done */
    void (*cursor)(int on, int row, int col);
    void (*setcolor)(int index, int r, int g, int b);    /* 4 bits each */
    void (*bell)(void);                                  /* may be NULL */
    void (*sync)(void);
    int  (*view)(int lines);    /* scrollback, NULL until it exists (R8) */
};
```
- `attr` carries bold, underline and reverse. `scroll` is the fast path:
  copper scrolling on the Amiga, the video base later on the Atari. The
  glue falls back to `copyrows` and `eraserows` when it returns 0.
- `view` is the place left for scrollback (D, question 5).
- The CPU planar renderer `planar.c` implements every operation over
  memory described by: base address, bytes per scan line, plane step,
  and group step (C2, item 4). A backend can use it whole, as the Atari
  will, or call it for single operations.

### E5 Amiga display backend (`amifb`)
- **Chip RAM:** a bump allocator `chipmem_alloc(size, align)` over the
  chip RAM loadbsd reports in `d1` (NetBSD's register use; 1 or 2 MB on
  an A3000). No other kernel code uses chip RAM yet. The M18 chipset
  interface (D56) later replaces this allocator with a shared one.
- **Modes:** PAL is the default and NTSC is `options "AMIGA_NTSC"`. The
  modes are hires 640 wide, with 256 or 512 lines (PAL) or 200 or 400
  (NTSC), and 1 or 4 planes. They are given in `BPLCON0`, `DIWSTRT` and
  `DIWSTOP`, `DDFSTRT` and `DDFSTOP` and the modulos. The reference
  values are in NetBSD's `grfabs_cc.c` and the HRM.
- **Copper:**
  - The bitmap is a ring of interleaved planes, one text row taller
    than the screen (D88).
  - Each field's copper list sets the bitplane pointers to the top line
    of the ring.
  - It waits for the line where the ring wraps, then sets the pointers to
    the start of the ring.
  - Interlace has one list per field; each list loads `COP1LC` with the
    other's, and the `VERTB` handler (level 3) restarts the copper on the
    list matching the field's LOF bit if they slipped.
  - A scroll writes the second set of lists and switches `COP1LCL` to
    it, plus one blit to clear the new row.
- **Blitter:**
  - The glyph cache is one 1-bit plane in chip RAM, one word per glyph
    line with the glyph in the high byte.
  - A character is one blit per plane, one word wide and one font
    height tall. Channel A is the column mask: `BLTADAT` 0xFFFF with no
    DMA, and `BLTAFWM` 0xFF00 or 0x00FF. B is the glyph, shifted 8 for
    odd columns. C and D are the screen.
  - The minterm comes from the plane's fg and bg bits (R5).
  - Rows (`copyrows`, `eraserows`) and `erasecols` are wider blits;
    `copycols`, underline and bold below 4 planes go through `planar.c`
    (D88).
  - The first version waits for each blit by polling `DMACONR` BBUSY,
    with no blitter interrupt. A flag held at `splhigh` claims the
    blitter, for the later M18 users.
  - A character drawn by the blitter is measured against one drawn by
    the CPU through `planar.c` in M15, on real hardware (D90). Until
    then the blitter draws characters.
- **Cursor:** drawn with XOR through `planar.c`. A hardware sprite is a
  later option for the backend; it changes nothing above.
- **Colours:** the 16 ANSI colours go into `COLOR00`-`COLOR15`. In the
  1-plane mode colour 0 is black and colour 1 is the foreground.
- **Bell:** a short inversion of `COLOR00`, restored by `timeout`, once
  the callouts exist.

### E6 Keyboard
- **Key codes:** the shared key codes are the Amiga raw key codes,
  0x00-0x67, with the modifiers 0x60-0x67. They already number key
  positions rather than characters. The Atari IKBD driver will
  translate its scan codes into this set.
- **`amikbd`:**
  - The CIA-A serial port interrupt (`ICR` SP) arrives on PORTS (level
    2), shared with the SDMAC. `board_intr` reads the CIA-A `ICR` once
    and calls both handlers.
  - The byte is inverted and rotated right by one bit.
  - The handshake pulses KDAT low through `CRA` SPMODE for at least
    85 us, using `udelay`.
  - 0x78 is the reset warning, 0xF9-0xFE are protocol codes, and Caps
    Lock arrives as one press/release toggle.
  - On the second 0x78 in a row KDAT stays low; the interrupt has
    process 0 sync the disks (`schedsync`), then lets go and the
    keyboard resets the machine (D96).
- **`itekbd`:** for each key event it applies the modifiers and Caps Lock
  and looks up the keymap:
  - characters and dead keys go to the tty as Latin-1 bytes;
  - special keys (cursor, function, keypad and editing keys) become
    `VTermKey` and go through `vterm_keyboard_key`.
  Repeat runs on `timeout`, with a delay and a rate. The details
  (Meta, the reset warning, polled input) are in D89.
- **Keymap format:**
  - Four tables (plain, shift, alt, alt-shift) of `{mode, code}` pairs
    over the 0x68 key codes, plus a dead-key table. This is the shape of
    NetBSD amiga's `kbdmap`.
  - `mode` says whether `code` is a Latin-1 character, a dead key, a
    `VTermKey`, or a key with Caps Lock.
  - The format is bytes only, so there is no byte-order issue.
- **Loading keymaps (D95):**
  - US is compiled into the kernel.
  - `ITEIOCSKMAP` and `ITEIOCGKMAP` load and read a map; their argument
    is the map's address, since the map is larger than an ioctl's
    argument. The format is `<sys/kmap.h>`. A map with an invalid key
    is refused and leaves US.
  - A new command `loadkmap` loads a binary file from
    `/share/keymaps/<name>.kmap`; `loadkmap -s file` saves the map in
    use.
  - The maps are written as C tables (`sys/m68k/cons/kmap_xx.c`) and
    turned into those files by a host program, `src/share/keymaps`,
    during the build. There are two: `us` and `fi` (Finnish/Swedish).
  - They are written for this tree from the HRM's raw key code table and
    the published layouts, not copied from NetBSD's 4-clause keymaps
    (see E9).

### E7 Configuration and ioctls
- Config options, per board configuration:
  - `options "AMIGA_NTSC"` (otherwise PAL);
  - `options "ITE_LACE=1"`, `"ITE_DEPTH=4"` and `"ITE_FONT=16"`, the
    default mode and font.
  - The A3000 uses `ITE_LACE=1 ITE_DEPTH=4 ITE_FONT=16` (R1).
- ~~`ITEIOCSMODE` and `ITEIOCGMODE` (`struct itemodereq { lace, depth,
  font }`)~~ (superseded by D93) The mode ioctls in
  `sys/include/iteioctl.h` name a mode by its index in the backend's
  `modes` table, so they fit any backend (D93):
  - `struct itemodeinfo { im_index, im_font, im_name[16], im_width,
    im_height, im_depth, im_cols, im_rows }`, group `'Z'`;
  - `ITEIOCGMODE` reports the current mode and font, `ITEIOCGMODES`
    reports entry `im_index` (`EINVAL` past the end), `ITEIOCSMODE`
    switches to `im_index` with font `im_font` (8 or 16, 0 keeps the
    current one) and reports the new mode;
  - a switch clears the screen and sets the tty's `t_winsize`; if the
    size changed, `SIGWINCH` goes to its process group. A bad mode or
    font gives `EINVAL` and leaves the screen unchanged.
  - Anyone with `/dev/ttye0` open may switch, as with `stty`.
- `itemode` (with `itemode(1)`) works on its standard input: no
  argument prints the current mode, `-l` lists the modes, `itemode name
  [8|16]` switches.

### E8 Console on the screen and logins (D2, D92)
- The A3000 Configs set `CONS_MAJOR` to `ITE_MAJOR`: the screen and
  keyboard are the console, `/dev/ttye0` (major 7).
- The A3000 board tree has its own `etc/ttys`:
  - `console` runs getty `std.default` with TERM `amigaterm-color`.
  - `tty0` (the serial port) runs getty `std.9600`. The comment says to
    turn it `off` to leave the port free for SLIP.
- TERM: `xterm-color` refers to `xterm-r6`, which `etc/termcap` lacks, so
  `src/libtermlib/termcap/termcap.small` (installed as `/etc/termcap`)
  has new self-contained entries `amigaterm` and
  `amigaterm-color` (8 colours) for what libvterm and the Amiga keyboard
  do (D92).
- Kernel messages over the serial port:
  - The A3000 builds enable the kernel message buffer (`service log`,
    `/dev/klog`), started first in `main()`.
  - A new command `dmesg` reads `/dev/klog` without blocking and prints
    what is there. The 2.11BSD `dmesg` reads `/unix` through `nlist` and
    does not fit a kernel booted by loadbsd.
  - With loadbsd `-v` the kernel also copies the console output to the
    serial port (D92). `boot-a3000` boots with `-v`, logs in on the
    serial getty and checks `dmesg` too.

### E9 Sources and licences
| Source | Licence | Use |
|---|---|---|
| libvterm 0.3.3 (leonerd.org.uk) | MIT | vendored unchanged, `sys/m68k/vterm/` |
| Spleen 2.3.0 `spleen-8x16.bdf` (Frederic Cambus, github.com/fcambus/spleen; also NetBSD `sys/dev/wsfont/spleen8x16.h`) | BSD 2-clause | glyphs 0x20-0xFF of the 8x16 font; BDF and `LICENSE.spleen` unchanged in `fonts/` |
| font8x8 (Daniel Hepper, github.com/dhepper/font8x8 at `8e279d2`, from the IBM VGA fonts) | public domain | glyphs 0x20-0x7E and 0xA0-0xFF of the 8x8 font, converted to `fonts/font8x8.bdf` with the bit order reversed |
| DEC Special Graphics glyphs | ours | drawn for both fonts (lines, corners, tees, cross, diamond, checkerboard, scan lines) |
| NetBSD `amiga/dev/grfabs_cc.c`, `ite_cc.c`, `kbd.c` (BSD 3-clause) | reference | register values and sequences; rewritten, not copied |
| NetBSD `vt220*` fonts, `kbdmap.c`, `loadkmap` keymaps | BSD 4-clause (advertising clause) | not used, only for checking |
| 4.4BSD hp300 `ite` | reference | the structure only |

### E10 Tests (D62, single-purpose)
| Test | Where | Checks |
|---|---|---|
| `itevterm` | QEMU | libvterm and `ite.c` against a fake renderer that records its calls: text, cursor moves, scroll regions, SGR colours, DEC graphics, Latin-1 and C1 conversion, DA/CPR replies in the input queue; the mode ioctls: list, switch, winsize, `SIGWINCH` only on a size change, `EINVAL` without a change (D93) |
| `planar` | host | `planar.c` with the Amiga and the Atari layouts, against a pixel model and fixed byte addresses |
| `font` | host | both fonts have a glyph for every code point the renderer maps |
| `fontgen` | host | the committed font C files are what `bdf2font.awk` makes of the BDFs |
| `itekbd` | QEMU | fake raw key codes: US map, modifiers, Caps Lock, Meta, dead keys, `PASS8`, `VTermKey` sequences in normal and application mode, polled input (D89) through a ring that wraps (D94) |
| `itekbdmap` | QEMU | the Finnish map loaded through `ITEIOCSKMAP`: letters, Caps Lock, ISO keys, AltGr symbols, dead keys; `ITEIOCGKMAP`; a bad map refused, leaving US; `EFAULT` (D95) |
| `itekbdrep` | QEMU | key repeat: delay and rate, stop on release or another key, none before the tty is open (D89) |
| `uae-blit` | WinUAE ROM | `amiblit.c`'s blits (`putc` in each colour pair, overlapping row copies both ways, `eraserows`, `erasecols`) against `planar.c` on a second bitmap with the same random contents, at depths 1 and 4, both fonts, interleaved and separate planes (D88) |
| `uae-kbd` | WinUAE ROM | `amikbd`'s CIA-A receive and handshake decode keys typed through WinUAE's GDB stub (D89); `UAE_KBD_MANUAL=1` opens WinUAE's window and shows each key typed there, until Esc (D91) |
| `uae-kbdreset` | WinUAE ROM | Ctrl-Amiga-Amiga through the GDB stub with `resetwarning=true`: the first 0x78 acknowledged, KDAT held on the second, no reset while held, a reset on `amikbd_release()` (D96) |
| `boot-a3000` | WinUAE | boots with the screen as console and loadbsd `-v`, logs in on serial, `dmesg` shows the banner and `amikbd0`; types a root login on the screen through the GDB stub (`@keys`) and reads its TERM back over serial (D92); `itemode` lists and switches the mode through `/dev/ttye0`, and the screen's shell still runs afterwards (D93); `loadkmap -s` gives `us.kmap`, and with `fi` loaded keys typed by US position give the Finnish characters (D95) |

The copper display itself (modes, interlace, scroll) is checked by eye on
WinUAE, and on the owner's hardware in M18 (D97).

### E11 Tasks, in order
1. libvterm vendored, its shims, `vsnprintf`; `ite.c` with the fake
   renderer; test `vterm`.
2. Fonts and `planar.c`; tests `font` and `planar`.
3. `chipmem`, `amifb` (copper modes, blitter, scroll, colours) and
   `custom.h`; the early console through `itecninit`, still alongside
   the serial console; test `uae-blit`; a check by eye.
4. `amikbd` and `itekbd` with the US map; test `itekbd`; typing in
   WinUAE.
5. The screen as console on the A3000: Configs, `ttys`, `/dev/ttye0`
   (MAKEDEV, manifest), TERM, `log`, `dmesg`, and `boot-a3000` on the
   serial login.
6. The mode ioctl and `itemode`.
7. Keymaps: the ioctls, `loadkmap`, and the US and Finnish/Swedish
   layouts (D95); test `itekbdmap`.
8. The reset warning: KDAT held while process 0 syncs (D96); test
   `uae-kbdreset`.
