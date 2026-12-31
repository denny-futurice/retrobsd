/*
 * Amiga display backend for ite (D86, D88; 06-graphics-console.md E5):
 * hires 640 wide, 256 or 512 lines (PAL) or 200 or 400 (NTSC, option
 * AMIGA_NTSC), 1 or 4 bitplanes, drawn by the blitter (amiblit.c) and the
 * CPU (planar.c), shown by the copper.
 *
 * The bitmap, in chip RAM, has its planes interleaved: each pixel line
 * is plane 0's 80 bytes, then plane 1's, and so on, so that a text row
 * is one block of memory.  It is a ring one text row taller than the
 * screen: scrolling the whole screen moves the row shown at the top
 * (fb.top) instead of the pixels, and the new row is drawn in the spare
 * one before it is shown.  Rows never straddle the end of the ring.
 *
 * Each field's copper list sets the display registers and the bitplane
 * pointers to the top row; if the ring ends inside the window, it waits
 * for that line and points the planes back at the start of the ring.
 * In interlace the even field shows the bitmap's even lines (the
 * modulo skips a line) and the odd field starts one line down; the
 * long frame (VPOSR LOF) shows line 0, as NetBSD's grfabs_cc.c does.
 * There are two sets of lists: a scroll writes the set not shown and
 * then switches to it.  The interlaced lists end by loading COP1LC with
 * the other field's list, so that they alternate even while the console
 * holds the interrupts off; the vertical blank interrupt puts the parity
 * right again if it slips.  All the lists are in one 1 KB block, so that
 * only COP1LCL ever changes, in one write.
 *
 * Amiga Hardware Reference Manual, chapter 2 (Coprocessor Hardware: the
 * WAIT positions, lines past 255, interlace) and chapter 3 (Playfield
 * Hardware: display window, data fetch, modulos, interlace); the
 * register values for the standard hires views are those of NetBSD's
 * amiga/dev/grfabs_cc.c (reference only, nothing copied).
 */
#include <sys/param.h>
#include <sys/user.h>
#include <sys/proc.h>
#include <sys/errno.h>
#include <sys/systm.h>
#include <sys/kernel.h>
#include <sys/callout.h>
#include <sys/kconfig.h>
#include <machine/cons/itedisp.h>
#include <machine/cons/planar.h>
#include <machine/amiga/custom.h>
#include <machine/amiga/chipmem.h>
#include <machine/amiga/amiblit.h>
#include <machine/amiga/amifb.h>

#ifdef AMIGA_NTSC
#define FB_STD          "ntsc"
#define FB_LINES        200
#define FB_BEAMCON0     0
#else
#define FB_STD          "pal"
#define FB_LINES        256
#define FB_BEAMCON0     BEAMCON0_PAL
#endif

#define FB_WIDTH        640
#define FB_BPR          (FB_WIDTH / 8)
#define FB_MAXDEPTH     4
#define FB_MAXFH        16
#define FB_MAXLINES     (2 * FB_LINES + FB_MAXFH)   /* interlace, and the spare row */

/* The standard view: window from line 0x2c, hires data fetch. */
#define DIW_V           0x2c
#define DIWSTRT_H       0x81
#define DIWSTOP_H       0xc1
#define DDF_START       0x3c
#define DDF_STOP        0xd4
#define WAIT_H          0x07    /* before the data fetch at 0x3c */

#define COP_LISTWORDS   128     /* one list, 256 bytes */
#define COP_BYTES       (4 * COP_LISTWORDS * 2)

static const struct itemode modes[] = {
    { FB_STD "-1",      FB_WIDTH, FB_LINES,     1 },
    { FB_STD "-4",      FB_WIDTH, FB_LINES,     4 },
    { FB_STD "-lace-1", FB_WIDTH, 2 * FB_LINES, 1 },
    { FB_STD "-lace-4", FB_WIDTH, 2 * FB_LINES, 4 },
};

static struct {
    unsigned char *bitmap;
    unsigned short *glyphs;
    unsigned short *cop;                /* the lists, [set][field] */
    volatile unsigned short *next[2][2];  /* each list's COP1LCL value */
    struct amiblit blit;
    struct planar planar;
    int lace, depth, fh;
    int rows, ring;                     /* rows shown, rows in the ring */
    int top;                            /* the ring row at the top */
    int set;                            /* the set of lists shown */
    int bell;
    unsigned short color0;
} fb;

#define LIST(s, f)      (fb.cop + ((s) * 2 + (f)) * COP_LISTWORDS)
#define LO(p)           ((unsigned short) (unsigned long) (p))

/* The ring row of screen row r. */
static int
phys(int r)
{
    return (fb.top + r) % fb.ring;
}

/* Its first pixel line. */
static long
line(int r)
{
    return (long) phys(r) * fb.fh;
}

int
amifb_mode(int lace, int depth)
{
    return (lace ? 2 : 0) + (depth > 1 ? 1 : 0);
}

static unsigned short *
pointers(unsigned short *c, unsigned long addr)
{
    int p;

    for (p = 0; p < fb.depth; p++, addr += FB_BPR) {
        *c++ = BPLPTH(p);
        *c++ = addr >> 16;
        *c++ = BPLPTL(p);
        *c++ = addr;
    }
    return c;
}

#define MOVE(c, r, v)   (*(c)++ = (r), *(c)++ = (v))

/* Write the copper list of set s for field f (1: the odd, short field). */
static void
build(int s, int f)
{
    unsigned short *c = LIST(s, f);
    long stride = fb.blit.stride;
    unsigned long base = (unsigned long) fb.bitmap + (f ? stride : 0);
    long shown = (long) fb.rows * fb.fh;            /* bitmap lines */
    long wrap = (long) fb.ring * fb.fh - (long) fb.top * fb.fh;
    int step = fb.lace ? 2 : 1;                     /* bitmap lines a display line */
    int mod = step * stride - FB_BPR, v;

    MOVE(c, BPLCON0, BPLCON0_HIRES | BPLCON0_BPU(fb.depth) | BPLCON0_COLOR |
        (fb.lace ? BPLCON0_LACE : 0));
    MOVE(c, BPLCON1, 0);
    MOVE(c, BPLCON2, 0);
    MOVE(c, DIWSTRT, DIW_V << 8 | DIWSTRT_H);
    MOVE(c, DIWSTOP, ((DIW_V + shown / step) & 0xff) << 8 | DIWSTOP_H);
    MOVE(c, DDFSTRT, DDF_START);
    MOVE(c, DDFSTOP, DDF_STOP);
    MOVE(c, BPL1MOD, mod);
    MOVE(c, BPL2MOD, mod);
    c = pointers(c, base + fb.top * fb.fh * stride);
    if (wrap < shown) {
        /* WAIT compares 8 bits of the line: past 255, wait for 255 first. */
        v = DIW_V + wrap / step;
        if (v > 255) {
            *c++ = COP_WAIT(255, 0xde);
            *c++ = COP_WAITMASK;
        }
        *c++ = COP_WAIT(v, WAIT_H);
        *c++ = COP_WAITMASK;
        c = pointers(c, base);
    }
    if (fb.lace) {
        *c++ = COP1LCL;
        fb.next[s][f] = c;
        *c++ = LO(LIST(s, ! f));
    }
    *c++ = COP_END;
    *c = COP_WAITMASK;
}

/* Show fb.top: write the other set of lists, then switch to it. */
static void
show()
{
    int s = ! fb.set;

    build(s, 0);
    if (fb.lace)
        build(s, 1);
    __asm__ volatile ("" : : : "memory");
    if (fb.lace) {
        /* After this field, the other field's list of the new set. */
        *fb.next[fb.set][0] = LO(LIST(s, 1));
        *fb.next[fb.set][1] = LO(LIST(s, 0));
        CUSTOM(COP1LCL) = LO(LIST(s, (CUSTOM(VPOSR) & VPOSR_LOF) ? 1 : 0));
    } else {
        CUSTOM(COP1LCL) = LO(LIST(s, 0));
    }
    fb.set = s;
}

/*
 * Vertical blank, interlace only: if the frame's list is not the one for
 * its field, restart the copper on the right one, while still in the
 * blank (as NetBSD's cc_lace_mode_vbl_handler).
 */
void
amifb_vbl()
{
    int vp;

    if (! fb.lace)
        return;
    vp = (CUSTOM(VPOSR) & 7) << 8 | CUSTOM(VHPOSR) >> 8;
    if (vp < 12) {
        CUSTOM(COP1LCL) = LO(LIST(fb.set, (CUSTOM(VPOSR) & VPOSR_LOF) ? 0 : 1));
        CUSTOM(COPJMP1) = 0;
    }
}

/* Chip RAM for the largest mode, once. */
static int
alloc()
{
    fb.cop = chipmem_alloc(COP_BYTES, COP_BYTES);
    fb.glyphs = chipmem_alloc(AMIBLIT_CACHE_SIZE(FB_MAXFH), 2);
    fb.bitmap = chipmem_alloc((long) FB_MAXLINES * FB_BPR * FB_MAXDEPTH, 8);
    if (! fb.cop || ! fb.glyphs || ! fb.bitmap) {
        fb.bitmap = 0;
        return ENOMEM;
    }
    return 0;
}

static int
fb_init(int mode, const struct itefont *font, int *cols, int *rows)
{
    const struct itemode *m = &modes[mode];
    long stride = (long) FB_BPR * m->depth;
    int n;

    if (font->width != 8 || font->height > FB_MAXFH || font->height % 2 != 0)
        return EINVAL;
    if (! fb.bitmap && alloc() != 0)
        return ENOMEM;

    /* The display off, the blitter on. */
    CUSTOM(INTENA) = INT_VERTB;
    CUSTOM(DMACON) = DMA_BPLEN | DMA_COPEN;
    CUSTOM(DMACON) = SETCLR | DMA_DMAEN | DMA_BLTEN;
    amiblit_wait();

    fb.lace = m->height > FB_LINES;
    fb.depth = m->depth;
    fb.fh = font->height;
    fb.rows = m->height / fb.fh;
    fb.ring = fb.rows + 1;
    fb.top = 0;
    fb.set = 0;
    fb.blit.base = fb.bitmap;
    fb.blit.stride = stride;
    fb.blit.planestep = FB_BPR;
    fb.blit.bpr = FB_BPR;
    fb.blit.depth = fb.depth;
    fb.blit.fh = fb.fh;
    fb.blit.glyphs = fb.glyphs;
    planar_init(&fb.planar, fb.bitmap, FB_WIDTH, fb.ring * fb.fh, fb.depth,
        stride, FB_BPR, 2, font);
    amiblit_cache(fb.glyphs, font);
    amiblit_eraselines(&fb.blit, 0, (long) fb.ring * fb.fh, 0);

    build(0, 0);
    if (fb.lace)
        build(0, 1);
    __asm__ volatile ("" : : : "memory");

    /* Sprites off: no data, disarmed. */
    for (n = 0; n < 8; n++) {
        CUSTOM(SPRDATA(n)) = 0;
        CUSTOM(SPRDATB(n)) = 0;
        CUSTOM(SPRPOS(n)) = 0;
        CUSTOM(SPRCTL(n)) = 0;
    }
    CUSTOM(BEAMCON0) = FB_BEAMCON0;
    CUSTOML(COP1LCH) = (unsigned long) LIST(0, 0);
    CUSTOM(DMACON) = SETCLR | DMA_DMAEN | DMA_BPLEN | DMA_COPEN | DMA_BLTEN;
    CUSTOM(COPJMP1) = 0;
    if (fb.lace) {
        CUSTOM(INTREQ) = INT_VERTB;
        CUSTOM(INTENA) = SETCLR | INT_VERTB;
    }
    *cols = FB_WIDTH / 8;
    *rows = fb.rows;
    return 0;
}

/*
 * Bold with fewer than 4 planes (thicker) and underline are drawn by the
 * CPU; everything else by the blitter.
 */
static void
fb_putc(int row, int col, int glyph, int fg, int bg, int attr)
{
    if ((attr & ITE_ATTR_UNDERLINE) || ((attr & ITE_ATTR_BOLD) && fb.depth < 4)) {
        amiblit_wait();
        planar_putc(&fb.planar, phys(row), col, glyph, fg, bg, attr);
        return;
    }
    amiblit_putc(&fb.blit, line(row), col, glyph, fg, bg);
}

/* A row at a time: rows next to each other on the screen may not be in the ring. */
static void
fb_copyrows(int src, int dst, int n)
{
    int i;

    if (dst < src) {
        for (i = 0; i < n; i++)
            amiblit_copylines(&fb.blit, line(src + i), line(dst + i), fb.fh);
    } else if (dst > src) {
        for (i = n - 1; i >= 0; i--)
            amiblit_copylines(&fb.blit, line(src + i), line(dst + i), fb.fh);
    }
}

static void
fb_eraserows(int row, int n, int bg)
{
    int i;

    for (i = 0; i < n; i++)
        amiblit_eraselines(&fb.blit, line(row + i), fb.fh, bg);
}

static void
fb_copycols(int row, int src, int dst, int n)
{
    amiblit_wait();
    planar_copycols(&fb.planar, phys(row), src, dst, n);
}

static void
fb_erasecols(int row, int col, int n, int bg)
{
    amiblit_erasecols(&fb.blit, line(row), fb.fh, col, n, bg);
}

/*
 * The whole screen only: move the top row of the ring, erase the new
 * rows, then show it.  Scrolling by one row draws only in the spare row.
 */
static int
fb_scroll(int top, int bottom, int n, int bg)
{
    int m = n < 0 ? -n : n;

    if (top != 0 || bottom != fb.rows - 1 || m == 0 || m >= fb.rows)
        return 0;
    if (n > 0) {
        fb.top = (fb.top + m) % fb.ring;
        fb_eraserows(fb.rows - m, m, bg);
    } else {
        fb.top = (fb.top + fb.ring - m) % fb.ring;
        fb_eraserows(0, m, bg);
    }
    show();
    return 1;
}

static void
fb_cursor(int on, int row, int col)
{
    amiblit_wait();
    planar_cursor(&fb.planar, phys(row), col);
}

static void
fb_setcolor(int index, int r, int g, int b)
{
    unsigned short v = r << 8 | g << 4 | b;

    if (index == 0) {
        fb.color0 = v;
        if (fb.bell)
            return;
    }
    CUSTOM(COLOR(index)) = v;
}

static void
bell_end(caddr_t arg)
{
    int s = spltty();

    fb.bell = 0;
    CUSTOM(COLOR(0)) = fb.color0;
    splx(s);
}

/* The background inverted for a tenth of a second; not before the clock runs. */
static void
fb_bell()
{
    if (fb.bell || ! callfree)
        return;
    fb.bell = 1;
    CUSTOM(COLOR(0)) = fb.color0 ^ 0xfff;
    timeout(bell_end, 0, hz / 10 > 0 ? hz / 10 : 1);
}

static void
fb_sync()
{
    amiblit_wait();
}

const struct itedisplay amifb_display = {
    modes, sizeof(modes) / sizeof(modes[0]),
    fb_init, fb_putc, fb_copyrows, fb_eraserows, fb_copycols, fb_erasecols,
    fb_scroll, fb_cursor, fb_setcolor, fb_bell, fb_sync, 0,
};

/*
 * Autoconfiguration: the board set the display up through itecninit();
 * the probe only reports it.
 */
static int
amifbprobe(void *arg)
{
    struct conf_device *config = arg;

    if (config->dev_unit != 0 || ! fb.bitmap)
        return 0;
    printf("amifb0: %s, %u kbytes of chip RAM, %u free\n", FB_STD,
        (unsigned) (chipmem_size() >> 10), (unsigned) (chipmem_free() >> 10));
    return 1;
}

struct driver amifbdriver = {
    "amifb", amifbprobe,
};
