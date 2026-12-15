/*
 * uae-blit: the console's blitter primitives (sys/m68k/amiga/amiblit.c)
 * draw the same pixels as the CPU renderer (sys/m68k/cons/planar.c,
 * itself tested on the host).  Two bitmaps in chip RAM start with the
 * same random bytes; each random operation is done by the blitter on one
 * and by planar.c on the other, and the two must then be equal.  Over
 * depths 1 and 4, both fonts, interleaved and separate planes (with
 * padding beyond the shown bytes, which must not change) and 16 or 80
 * columns.
 */
#include "uae.h"
#include "../../../../sys/m68k/cons/itedisp.h"
#include "../../../../sys/m68k/cons/planar.h"
#include "../../../../sys/m68k/amiga/custom.h"
#include "../../../../sys/m68k/amiga/amiblit.h"

extern const struct itefont itefont_font8x8, itefont_spleen8x16;

#define ROWS    6
#define OPS     300
#define MAXSIZE (80 * 4 * ROWS * 16)

static unsigned char blitmap[MAXSIZE + 64] __attribute__((aligned(8)));
static unsigned char cpumap[MAXSIZE + 64] __attribute__((aligned(8)));
static unsigned short glyphs[AMIBLIT_CACHE_SIZE(16) / 2];

static unsigned long seed = 1;

static unsigned rnd(unsigned n)
{
    seed = seed * 1103515245 + 12345;
    return (seed >> 16) % n;
}

struct conf {
    int bpr, depth, fh, interleaved, pad;
};

static const struct conf confs[] = {
    { 16, 1, 8, 1, 0 },
    { 16, 1, 16, 0, 4 },
    { 16, 4, 8, 1, 0 },
    { 16, 4, 8, 0, 4 },
    { 16, 4, 16, 1, 0 },
    { 16, 4, 16, 0, 2 },
    { 16, 1, 8, 0, 0 },
    { 80, 4, 16, 1, 0 },
    { 80, 1, 8, 0, 6 },
};

static int check(int n, const char *op, unsigned long size)
{
    const unsigned long *a = (const unsigned long *)blitmap;
    const unsigned long *b = (const unsigned long *)cpumap;
    unsigned long i;

    amiblit_wait();
    for (i = 0; i < size / 4; i++) {
        if (a[i] != b[i]) {
            fail("uae-blit", op, (unsigned long)n << 24 | i * 4);
            return 0;
        }
    }
    return 1;
}

static int run(int n, const struct conf *c)
{
    const struct itefont *font = c->fh == 8 ? &itefont_font8x8 : &itefont_spleen8x16;
    int lines = ROWS * c->fh, cols = c->bpr, max = (1 << c->depth) - 1;
    long stride, planestep;
    unsigned long size, i;
    struct amiblit b;
    struct planar p;
    int op, row, src, dst, k, col, fg, bg;

    if (c->interleaved) {
        stride = c->bpr * c->depth;
        planestep = c->bpr;
    } else {
        stride = c->bpr + c->pad;
        planestep = stride * lines;
    }
    size = planestep * c->depth;
    if (c->interleaved)
        size = stride * lines;
    size = (size + 3) & ~3UL;
    for (i = 0; i < size; i++)
        blitmap[i] = cpumap[i] = rnd(256);

    b.base = blitmap;
    b.stride = stride;
    b.planestep = planestep;
    b.bpr = c->bpr;
    b.depth = c->depth;
    b.fh = c->fh;
    b.glyphs = glyphs;
    amiblit_cache(glyphs, font);
    planar_init(&p, cpumap, c->bpr * 8, lines, c->depth, stride, planestep, 2, font);

    for (op = 0; op < OPS; op++) {
        /* Colours 0 and all ones half the time: the single-blit erases. */
        bg = rnd(2) ? (rnd(2) ? max : 0) : rnd(max + 1);
        switch (rnd(4)) {
        case 0:
            row = rnd(ROWS);
            col = rnd(cols);
            k = rnd(256);
            fg = rnd(max + 1);
            amiblit_putc(&b, (long)row * c->fh, col, k, fg, bg);
            planar_putc(&p, row, col, k, fg, bg, 0);
            if (!check(n, "putc", size))
                return 0;
            break;
        case 1:
            k = 1 + rnd(ROWS - 1);
            src = rnd(ROWS - k + 1);
            dst = rnd(ROWS - k + 1);
            amiblit_copylines(&b, (long)src * c->fh, (long)dst * c->fh, (long)k * c->fh);
            planar_copyrows(&p, src, dst, k);
            if (!check(n, "copyrows", size))
                return 0;
            break;
        case 2:
            k = 1 + rnd(ROWS);
            row = rnd(ROWS - k + 1);
            amiblit_eraselines(&b, (long)row * c->fh, (long)k * c->fh, bg);
            planar_eraserows(&p, row, k, bg);
            if (!check(n, "eraserows", size))
                return 0;
            break;
        default:
            row = rnd(ROWS);
            k = 1 + rnd(cols);
            col = rnd(cols - k + 1);
            amiblit_erasecols(&b, (long)row * c->fh, c->fh, col, k, bg);
            planar_erasecols(&p, row, col, k, bg);
            if (!check(n, "erasecols", size))
                return 0;
            break;
        }
    }
    return 1;
}

void start(void)
{
    int n;

    CUSTOM(DMACON) = SETCLR | DMA_DMAEN | DMA_BLTEN;
    for (n = 0; n < (int)(sizeof confs / sizeof confs[0]); n++)
        if (!run(n, &confs[n]))
            return;
    result = "uae-blit ok";
}
