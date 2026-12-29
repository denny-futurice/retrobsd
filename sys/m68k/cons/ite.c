/*
 * ite: the terminal on a board's display and keyboard (D86).
 *
 * Output to the tty, and console output, goes through libvterm's state
 * layer (sys/m68k/vterm), whose callbacks draw on the display backend in
 * character cells (struct itedisplay in ite.h).  The backend is attached
 * by the board with ite_attach().  Keyboard input comes from itekbd.c
 * (D89) as characters, ite_char(), and keys, ite_key(), which libvterm
 * turns into the sequences of the terminal's modes; for the console,
 * cngetc() runs the keyboard driver's poll routine, from
 * ite_attach_kbd().
 *
 * Character set (06-graphics-console.md, E3): libvterm runs in UTF-8
 * mode.  Output bytes 0xa0-0xff are Latin-1 and are passed to it as
 * UTF-8, and the 8-bit controls 0x80-0x9f as their 7-bit ESC forms;
 * libvterm's replies are turned back from UTF-8 into bytes.  The rest
 * of the system is 7-bit, so normally only ASCII arrives.
 *
 * Rendering is synchronous, at the caller's priority, which for the tty
 * is spltty() (all interrupts on this port).  Output that arrives while
 * libvterm is busy, from a printf() inside a callback, is queued and
 * drawn when it returns.
 */
#include <sys/param.h>
#include <sys/conf.h>
#include <sys/user.h>
#include <sys/ioctl.h>
#include <sys/iteioctl.h>
#include <sys/proc.h>
#include <sys/signal.h>
#include <sys/tty.h>
#include <sys/systm.h>
#include <sys/kconfig.h>
#include <machine/cons/ite.h>
#include <machine/cons/itekbd.h>
#include "vterm.h"

#ifndef ITE_ARENA_SIZE
#define ITE_ARENA_SIZE  2048    /* libvterm's memory, see arena_malloc() */
#endif

struct tty itettys[NITE];

static struct ite {
    const struct itedisplay *disp;
    const struct itefont *font;
    void (*kbdpoll)(void);
    int mode, depth, rows, cols;
    VTerm *vt;
    VTermState *vts;
    /* The pen: libvterm's colours and attributes, then as drawn. */
    VTermColor fgc, bgc;
    int bold, underline, reverse, conceal;
    int fg, bg, erasebg, attr;
    /* The cursor: visible as libvterm says, and where it is drawn. */
    int curvisible, curshown, currow, curcol;
    /* Output that came while busy. */
    int busy, npend;
    unsigned char pend[128];
    /* Input while cngetc() waits: for it, not for the tty. */
    int polling, kbqhead, nkbq;
    unsigned char kbq[16];          /* ring: nkbq keys from kbqhead */
} ite;

/*
 * libvterm's memory: a bump allocator over a static arena.  libvterm
 * allocates when it is built and when it is resized, and frees only in
 * vterm_free(), so ite_attach() empties the whole arena instead.  It
 * uses 1004 bytes at 80x32 and 1188 at 160x120 (libvterm 0.3.3).
 */
static long arena[ITE_ARENA_SIZE / sizeof(long)];
static size_t arena_used;

static void *
arena_malloc(size_t size, void *data)
{
    char *p;

    size = (size + sizeof(long) - 1) & ~(sizeof(long) - 1);
    if (arena_used + size > sizeof(arena))
        panic("ite: arena full");
    p = (char *) arena + arena_used;
    arena_used += size;
    bzero(p, size);
    return p;
}

static void
arena_free(void *ptr, void *data)
{
}

static const VTermAllocatorFunctions arena_alloc = {
    arena_malloc, arena_free,
};

/*
 * The colours: the 16 ANSI colours, 4 bits a component, for displays
 * with 4 or more planes.  With fewer planes, black is pixel 0 and all
 * other colours the highest pixel value, in colour 7.
 */
static const unsigned short palette[16] = {
    0x000, 0xa00, 0x0a0, 0xa50, 0x00a, 0xa0a, 0x0aa, 0xaaa,
    0x555, 0xf55, 0x5f5, 0xff5, 0x55f, 0xf5f, 0x5ff, 0xfff,
};

static int
color_index(VTermColor *c, int fg)
{
    VTermColor rgb;
    int idx;

    if (fg && VTERM_COLOR_IS_DEFAULT_FG(c))
        return 7;
    if (! fg && VTERM_COLOR_IS_DEFAULT_BG(c))
        return 0;
    if (VTERM_COLOR_IS_INDEXED(c) && c->indexed.idx < 16)
        return c->indexed.idx;

    /* 256 colours and RGB: the nearest of the 16. */
    rgb = *c;
    vterm_state_convert_color_to_rgb(ite.vts, &rgb);
    idx = (rgb.rgb.red >= 0x80) | (rgb.rgb.green >= 0x80) << 1 | (rgb.rgb.blue >= 0x80) << 2;
    if (rgb.rgb.red >= 0xc0 || rgb.rgb.green >= 0xc0 || rgb.rgb.blue >= 0xc0)
        idx |= 8;
    else if (idx == 0 && (rgb.rgb.red >= 0x40 || rgb.rgb.green >= 0x40 || rgb.rgb.blue >= 0x40))
        idx = 8;
    return idx;
}

static int
pixel(int idx)
{
    if (ite.depth >= 4)
        return idx;
    return idx == 0 ? 0 : (1 << ite.depth) - 1;
}

/* Work out the drawn colours and attributes from the pen. */
static void
pen_update()
{
    int fg, bg, t;

    fg = color_index(&ite.fgc, 1);
    if (ite.bold && fg < 8)
        fg += 8;
    fg = pixel(fg);
    bg = pixel(color_index(&ite.bgc, 0));
    if (fg == bg && ite.depth < 4)
        fg = bg ^ ((1 << ite.depth) - 1);
    ite.erasebg = bg;
    if (ite.reverse) {
        t = fg;
        fg = bg;
        bg = t;
    }
    if (ite.conceal)
        fg = bg;
    ite.fg = fg;
    ite.bg = bg;
    ite.attr = (ite.bold ? ITE_ATTR_BOLD : 0) | (ite.underline ? ITE_ATTR_UNDERLINE : 0);
}

/*
 * The DEC Special Graphics characters 0x60-0x7e as libvterm gives them
 * (its encoding/DECdrawing.inc); glyph 1 is 0x60.  Those also in Latin-1
 * use the Latin-1 glyph.
 */
static const unsigned short decgraphics[31] = {
    0x25c6, 0x2592, 0x2409, 0x240c, 0x240d, 0x240a, 0x00b0, 0x00b1,
    0x2424, 0x240b, 0x2518, 0x2510, 0x250c, 0x2514, 0x253c, 0x23ba,
    0x23bb, 0x2500, 0x23bc, 0x23bd, 0x251c, 0x2524, 0x2534, 0x252c,
    0x2502, 0x2a7d, 0x2a7e, 0x03c0, 0x2260, 0x00a3, 0x00b7,
};

static int
glyph(uint32_t c)
{
    int g = '?', i;

    if ((c >= 0x20 && c < 0x7f) || (c >= 0xa0 && c <= 0xff)) {
        g = c;
    } else {
        for (i = 0; i < 31; i++)
            if (decgraphics[i] == c) {
                g = i + 1;
                break;
            }
    }
    if (g < ite.font->first || g > ite.font->last)
        g = '?';
    return g;
}

static void
cursor_off()
{
    if (ite.curshown) {
        ite.disp->cursor(0, ite.currow, ite.curcol);
        ite.curshown = 0;
    }
}

static void
cursor_on()
{
    VTermPos pos;

    if (ite.curvisible && ! ite.curshown) {
        vterm_state_get_cursorpos(ite.vts, &pos);
        ite.currow = pos.row;
        ite.curcol = pos.col;
        ite.disp->cursor(1, ite.currow, ite.curcol);
        ite.curshown = 1;
    }
}

/*
 * libvterm's state callbacks.
 */
static int
cb_putglyph(VTermGlyphInfo *info, VTermPos pos, void *user)
{
    ite.disp->putc(pos.row, pos.col, glyph(info->chars[0]), ite.fg, ite.bg, ite.attr);
    /* No double-width glyphs: the second cell is blank. */
    if (info->width == 2 && pos.col + 1 < ite.cols)
        ite.disp->putc(pos.row, pos.col + 1, ' ', ite.fg, ite.bg, ite.attr);
    return 1;
}

static void
erase(int top, int bottom, int left, int right)
{
    int row;

    if (left == 0 && right == ite.cols) {
        ite.disp->eraserows(top, bottom - top, ite.erasebg);
        return;
    }
    for (row = top; row < bottom; row++)
        ite.disp->erasecols(row, left, right - left, ite.erasebg);
}

static int
cb_erase(VTermRect rect, int selective, void *user)
{
    erase(rect.start_row, rect.end_row, rect.start_col, rect.end_col);
    return 1;
}

/*
 * Whole rows scroll here, with the backend's fast path if it has one;
 * anything else is left to libvterm, which calls moverect and erase.
 */
static int
cb_scrollrect(VTermRect rect, int downward, int rightward, void *user)
{
    int top = rect.start_row, height = rect.end_row - rect.start_row;
    int n = downward < 0 ? -downward : downward;

    if (rightward != 0 || rect.start_col != 0 || rect.end_col != ite.cols)
        return 0;
    if (n >= height) {
        ite.disp->eraserows(top, height, ite.erasebg);
        return 1;
    }
    if (ite.disp->scroll && ite.disp->scroll(top, rect.end_row - 1, downward, ite.erasebg))
        return 1;
    if (downward > 0) {
        ite.disp->copyrows(top + n, top, height - n);
        ite.disp->eraserows(rect.end_row - n, n, ite.erasebg);
    } else {
        ite.disp->copyrows(top, top + n, height - n);
        ite.disp->eraserows(top, n, ite.erasebg);
    }
    return 1;
}

/*
 * Part of a row moves along it (insert and delete characters), or
 * parts of rows move up or down within left and right margins (DECSLRM,
 * which the termcap entries do not use): those are erased instead,
 * as the interface has no rectangle copy.
 */
static int
cb_moverect(VTermRect dest, VTermRect src, void *user)
{
    int width = src.end_col - src.start_col;

    if (src.start_col == 0 && width == ite.cols) {
        ite.disp->copyrows(src.start_row, dest.start_row, src.end_row - src.start_row);
    } else if (src.start_row == dest.start_row && src.end_row == src.start_row + 1) {
        ite.disp->copycols(src.start_row, src.start_col, dest.start_col, width);
    } else {
        erase(dest.start_row, dest.end_row, dest.start_col, dest.end_col);
    }
    return 1;
}

static int
cb_setpenattr(VTermAttr attr, VTermValue *val, void *user)
{
    switch (attr) {
    case VTERM_ATTR_BOLD:
        ite.bold = val->boolean;
        break;
    case VTERM_ATTR_UNDERLINE:
        ite.underline = val->number != 0;
        break;
    case VTERM_ATTR_REVERSE:
        ite.reverse = val->boolean;
        break;
    case VTERM_ATTR_CONCEAL:
        ite.conceal = val->boolean;
        break;
    case VTERM_ATTR_FOREGROUND:
        ite.fgc = val->color;
        break;
    case VTERM_ATTR_BACKGROUND:
        ite.bgc = val->color;
        break;
    default:
        return 1;
    }
    pen_update();
    return 1;
}

/*
 * Terminal properties: only cursor visibility is kept.  The alternate
 * screen (DECSET 1047/1049) needs the screen contents saved, which ite
 * does not keep, so it is refused, as on a VT220.
 */
static int
cb_settermprop(VTermProp prop, VTermValue *val, void *user)
{
    switch (prop) {
    case VTERM_PROP_CURSORVISIBLE:
        ite.curvisible = val->boolean;
        return 1;
    case VTERM_PROP_ALTSCREEN:
        return 0;
    default:
        return 1;
    }
}

static int
cb_bell(void *user)
{
    if (ite.disp->bell)
        ite.disp->bell();
    return 1;
}

static const VTermStateCallbacks callbacks = {
    .putglyph = cb_putglyph,
    .scrollrect = cb_scrollrect,
    .moverect = cb_moverect,
    .erase = cb_erase,
    .setpenattr = cb_setpenattr,
    .settermprop = cb_settermprop,
    .bell = cb_bell,
};

/*
 * libvterm's replies (device attributes, cursor position and others)
 * and, later, keys, as typed input.  Replies are ASCII; in 8-bit
 * control mode (S8C1T) their C1 introducers are single bytes.
 */
static void
cb_output(const char *s, size_t len, void *user)
{
    while (len-- > 0)
        ite_input((unsigned char) *s++);
}

/* Bytes to libvterm, Latin-1 and 8-bit controls converted. */
static void
ite_write(const unsigned char *s, int n)
{
    char buf[64];
    int len = 0, c;

    while (n-- > 0) {
        c = *s++;
        if (c < 0x80) {
            buf[len++] = c;
        } else if (c < 0xa0) {
            buf[len++] = '\033';
            buf[len++] = c - 0x40;
        } else {
            buf[len++] = 0xc0 | c >> 6;
            buf[len++] = 0x80 | (c & 0x3f);
        }
        if (len > sizeof(buf) - 2) {
            vterm_input_write(ite.vt, buf, len);
            len = 0;
        }
    }
    if (len > 0)
        vterm_input_write(ite.vt, buf, len);
}

static void
ite_output(const unsigned char *s, int n)
{
    unsigned char buf[sizeof(ite.pend)];
    int len;

    if (! ite.vt)
        return;
    if (ite.busy) {
        while (n-- > 0 && ite.npend < sizeof(ite.pend))
            ite.pend[ite.npend++] = *s++;
        return;
    }
    ite.busy = 1;
    cursor_off();
    ite_write(s, n);
    while (ite.npend > 0) {
        len = ite.npend;
        bcopy(ite.pend, buf, len);
        ite.npend = 0;
        ite_write(buf, len);
    }
    cursor_on();
    if (ite.disp->sync)
        ite.disp->sync();
    ite.busy = 0;
}

/* Set the tty's window size from the display. */
static void
ite_winsize()
{
    struct winsize *ws = &itettys[0].t_winsize;

    ws->ws_row = ite.rows;
    ws->ws_col = ite.cols;
    ws->ws_xpixel = ite.disp->modes[ite.mode].width;
    ws->ws_ypixel = ite.disp->modes[ite.mode].height;
}

int
ite_attach(const struct itedisplay *disp, int mode, const struct itefont *font)
{
    struct VTermBuilder builder;
    VTermColor fg, bg;
    int cols, rows, i, n;

    if (mode < 0 || mode >= disp->nmodes)
        return EINVAL;
    if (disp->init(mode, font, &cols, &rows) != 0)
        return EIO;
    ite.disp = disp;
    ite.font = font;
    ite.mode = mode;
    ite.depth = disp->modes[mode].depth;
    ite.rows = rows;
    ite.cols = cols;
    ite.busy = ite.npend = 0;
    ite.curshown = 0;
    ite.curvisible = 1;

    if (ite.depth >= 4) {
        for (i = 0; i < 16; i++)
            disp->setcolor(i, palette[i] >> 8, palette[i] >> 4 & 15, palette[i] & 15);
    } else {
        n = (1 << ite.depth) - 1;
        disp->setcolor(0, 0, 0, 0);
        for (i = 1; i <= n; i++)
            disp->setcolor(i, palette[7] >> 8, palette[7] >> 4 & 15, palette[7] & 15);
    }

    /* A new libvterm in an empty arena. */
    arena_used = 0;
    bzero(&builder, sizeof(builder));
    builder.rows = rows;
    builder.cols = cols;
    builder.allocator = &arena_alloc;
    builder.outbuffer_len = 64;
    builder.tmpbuffer_len = 256;
    ite.vt = vterm_build(&builder);
    vterm_set_utf8(ite.vt, 1);
    vterm_output_set_callback(ite.vt, cb_output, 0);
    ite.vts = vterm_obtain_state(ite.vt);
    vterm_state_set_callbacks(ite.vts, &callbacks, 0);
    vterm_color_indexed(&fg, 7);
    vterm_color_indexed(&bg, 0);
    vterm_state_set_default_colors(ite.vts, &fg, &bg);

    ite.busy = 1;
    vterm_state_reset(ite.vts, 1);
    pen_update();
    cursor_on();
    if (disp->sync)
        disp->sync();
    ite.busy = 0;
    ite_winsize();
    return 0;
}

/*
 * The fonts (D87): options ITE_FONT8 and ITE_FONT16 name them, ITE_FONT
 * picks the console's (E7).
 */
#ifndef ITE_FONT
#define ITE_FONT        16
#endif
#ifndef ITE_FONT8
#define ITE_FONT8       itefont_font8x8
#endif
#ifndef ITE_FONT16
#define ITE_FONT16      itefont_spleen8x16
#endif
extern const struct itefont ITE_FONT8, ITE_FONT16;

/*
 * The early console (E2): the board attaches its display in mode "mode"
 * with the configured font, from board_startup(); from then on console
 * output is drawn.
 */
int
itecninit(const struct itedisplay *disp, int mode)
{
    return ite_attach(disp, mode, ITE_FONT == 8 ? &ITE_FONT8 : &ITE_FONT16);
}

void
ite_attach_kbd(void (*poll)(void))
{
    ite.kbdpoll = poll;
}

/*
 * A byte typed, or a reply: input to the tty once it is open, or to
 * cngetc() while it waits.
 */
void
ite_input(int c)
{
    struct tty *tp = &itettys[0];

    if (ite.polling) {
        if (ite.nkbq < sizeof(ite.kbq))
            ite.kbq[(ite.kbqhead + ite.nkbq++) % sizeof(ite.kbq)] = c;
    } else if (tp->t_state & TS_ISOPEN)
        ttyinput(c, tp);
}

/*
 * A character typed, Latin-1, with Meta as an ESC before it.  The tty
 * is 7-bit unless it passes 8 bits (PASS8): then the bell instead.
 */
void
ite_char(int c, int meta)
{
    if (c >= 0x80 && ! (itettys[0].t_flags & PASS8)) {
        if (ite.disp && ite.disp->bell)
            ite.disp->bell();
        return;
    }
    if (meta)
        ite_input('\033');
    ite_input(c);
}

/* Any other key, a VTermKey, as the terminal's modes send it. */
void
ite_key(int key, int mod)
{
    if (ite.vt)
        vterm_keyboard_key(ite.vt, key, mod);
}

/* Whether keys repeat: input to the open tty, not to cngetc(). */
int
ite_canrepeat()
{
    return (itettys[0].t_state & TS_ISOPEN) && ! ite.polling;
}

int
iteopen(dev_t dev, int flag, int mode)
{
    register struct tty *tp;
    register int unit = minor(dev);

    if (unit >= NITE || ! ite.vt)
        return ENXIO;

    tp = &itettys[unit];
    tp->t_oproc = itestart;
    if ((tp->t_state & TS_ISOPEN) == 0) {
        if (tp->t_ispeed == 0) {
            tp->t_ispeed = B9600;
            tp->t_ospeed = B9600;
        }
        ttychars(tp);
        tp->t_state = TS_ISOPEN | TS_CARR_ON;
        tp->t_flags = ECHO | XTABS | CRMOD | CRTBS | CRTERA | CTLECH | CRTKIL;
        ite_winsize();
    }
    if ((tp->t_state & TS_XCLUDE) && u.u_uid != 0)
        return EBUSY;

    return ttyopen(dev, tp);
}

/*ARGSUSED*/
int
iteclose(dev_t dev, int flag, int mode)
{
    register struct tty *tp = &itettys[minor(dev)];

    ttywflush(tp);
    ttyclose(tp);
    return 0;
}

/*ARGSUSED*/
int
iteread(dev_t dev, struct uio *uio, int flag)
{
    return ttread(&itettys[minor(dev)], uio, flag);
}

/*ARGSUSED*/
int
itewrite(dev_t dev, struct uio *uio, int flag)
{
    return ttwrite(&itettys[minor(dev)], uio, flag);
}

int
iteselect(dev_t dev, int rw)
{
    return ttyselect(&itettys[minor(dev)], rw);
}

/* Mode m with font f, as ITEIOCGMODE and ITEIOCGMODES report it. */
static void
ite_modeinfo(int m, const struct itefont *f, struct itemodeinfo *mi)
{
    const struct itemode *im = &ite.disp->modes[m];
    int i;

    bzero(mi, sizeof(*mi));
    mi->im_index = m;
    mi->im_font = f->height;
    for (i = 0; i < sizeof(mi->im_name) - 1 && im->name[i]; i++)
        mi->im_name[i] = im->name[i];
    mi->im_width = im->width;
    mi->im_height = im->height;
    mi->im_depth = im->depth;
    mi->im_cols = im->width / f->width;
    mi->im_rows = im->height / f->height;
}

/*
 * The mode ioctls (D93).  A switch makes a new terminal in the new mode
 * and clears the screen, all at spltty(), and a new size goes to the
 * tty's process group as SIGWINCH.  The backend checks the mode before
 * it changes the display, so a refused switch leaves it as it was.
 */
static int
ite_modeioctl(struct tty *tp, u_int cmd, struct itemodeinfo *mi)
{
    const struct itefont *f;
    int rows, cols, error, s;

    if (! ite.disp)
        return ENXIO;
    switch (mi->im_font) {
    case 0:  f = ite.font; break;
    case 8:  f = &ITE_FONT8; break;
    case 16: f = &ITE_FONT16; break;
    default: return EINVAL;
    }
    switch (cmd) {
    case ITEIOCGMODE:
        ite_modeinfo(ite.mode, ite.font, mi);
        return 0;
    case ITEIOCGMODES:
        if (mi->im_index < 0 || mi->im_index >= ite.disp->nmodes)
            return EINVAL;
        ite_modeinfo(mi->im_index, f, mi);
        return 0;
    }
    if (mi->im_index < 0 || mi->im_index >= ite.disp->nmodes)
        return EINVAL;
    s = spltty();
    rows = ite.rows;
    cols = ite.cols;
    error = ite_attach(ite.disp, mi->im_index, f);
    splx(s);
    if (error)
        return error == EIO ? EINVAL : error;
    if ((ite.rows != rows || ite.cols != cols) && tp->t_pgrp)
        gsignal(tp->t_pgrp, SIGWINCH);
    ite_modeinfo(ite.mode, ite.font, mi);
    return 0;
}

/*ARGSUSED*/
int
iteioctl(dev_t dev, u_int cmd, caddr_t addr, int flag)
{
    register int error;

    switch (cmd) {
    case ITEIOCGMODE:
    case ITEIOCSMODE:
    case ITEIOCGMODES:
        if (cmd == ITEIOCGMODE)
            ((struct itemodeinfo *) addr)->im_font = 0;
        return ite_modeioctl(&itettys[minor(dev)], cmd, (struct itemodeinfo *) addr);
    case ITEIOCSKMAP:
        return itekbd_setmap(*(caddr_t *) addr);
    case ITEIOCGKMAP:
        return itekbd_getmap(*(caddr_t *) addr);
    }
    error = ttioctl(&itettys[minor(dev)], cmd, addr, flag);
    if (error < 0)
        error = ENOTTY;
    return error;
}

/*
 * Start output: draw the whole output queue, the tty is never left
 * busy.  Each chunk is taken and drawn at spltty, and the caller's
 * priority is restored between chunks, so a long queue does not keep
 * interrupts masked throughout when the caller ran below spltty.
 */
void
itestart(register struct tty *tp)
{
    unsigned char buf[64];
    register int s, n;

    s = spltty();
    if (tp->t_state & (TS_TIMEOUT | TS_BUSY | TS_TTSTOP)) {
        splx(s);
        return;
    }
    while (tp->t_outq.c_cc > 0 &&
        ! (tp->t_state & (TS_TIMEOUT | TS_BUSY | TS_TTSTOP))) {
        n = q_to_b(&tp->t_outq, (char *) buf, sizeof(buf));
        ite_output(buf, n);
        splx(s);
        s = spltty();
    }
    ttyowake(tp);
    splx(s);
}

/* Console output, used by cnputc(); drawn once a display is attached. */
/*ARGSUSED*/
void
iteputc(dev_t dev, char c)
{
    ite_output((unsigned char *) &c, 1);
}

/* Console input, used by cngetc(): wait for a key. */
/*ARGSUSED*/
char
itegetc(dev_t dev)
{
    int c, s;

    if (! ite.kbdpoll)
        return 0;
    s = spltty();
    ite.polling++;
    while (ite.nkbq == 0)
        ite.kbdpoll();
    c = ite.kbq[ite.kbqhead];
    ite.kbqhead = (ite.kbqhead + 1) % sizeof(ite.kbq);
    ite.nkbq--;
    ite.polling--;
    splx(s);
    return c;
}

/*
 * Autoconfiguration: the display driver attaches the terminal with
 * ite_attach(), so the probe only reports it.
 */
static int
iteprobe(void *arg)
{
    struct conf_device *config = arg;

    if (config->dev_unit != 0 || ite.disp == 0)
        return 0;
    printf("ite0: %dx%d on %s\n", ite.cols, ite.rows,
        ite.disp->modes[ite.mode].name);
    return 1;
}

struct driver itedriver = {
    "ite", iteprobe,
};
