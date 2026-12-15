/*
 * The CPU planar text renderer (D86, E4); see planar.h for the memory
 * layout.  Shared by the boards: the whole renderer on the Atari, and on
 * the Amiga the fallback before the blitter is set up and the reference
 * the blitter tests compare against.  No kernel headers, so that the
 * smoke test "planar" runs it on the host.
 */
#include "itedisp.h"
#include "planar.h"

/* The byte of plane 0 for pixel line y of the screen and column col. */
static unsigned char *
at(const struct planar *p, long y, int col)
{
    return p->base + y * p->stride + (col >> 1) * p->groupstep + (col & 1);
}

/* A 32-bit word that may alias the bytes of the bitplanes. */
typedef unsigned int __attribute__((__may_alias__)) word;

/* Copy n bytes, the areas possibly overlapping, a word at a time if aligned. */
static void
copy(unsigned char *dst, const unsigned char *src, long n)
{
    int aligned = (((unsigned long) dst | (unsigned long) src) & 3) == 0;

    if (dst < src) {
        if (aligned)
            for (; n >= 4; n -= 4, dst += 4, src += 4)
                *(word *) dst = *(const word *) src;
        while (n-- > 0)
            *dst++ = *src++;
    } else if (dst > src) {
        dst += n;
        src += n;
        aligned = (((unsigned long) dst | (unsigned long) src) & 3) == 0;
        if (aligned)
            for (; n >= 4; n -= 4)
                *(word *) (dst -= 4) = *(const word *) (src -= 4);
        while (n-- > 0)
            *--dst = *--src;
    }
}

static void
fill(unsigned char *dst, int v, long n)
{
    while (n-- > 0)
        *dst++ = v;
}

/*
 * With groupstep 2 a plane's columns are consecutive bytes, so a stretch
 * of columns in one plane is one run of bytes.
 */
static int
consecutive(const struct planar *p)
{
    return p->groupstep == 2;
}

void
planar_init(struct planar *p, unsigned char *base, int width, int height, int depth,
            long stride, long planestep, int groupstep, const struct itefont *font)
{
    p->base = base;
    p->stride = stride;
    p->planestep = planestep;
    p->groupstep = groupstep;
    p->depth = depth;
    p->font = font;
    p->cols = width / 8;
    p->rows = height / font->height;
}

void
planar_putc(const struct planar *p, int row, int col, int glyph, int fg, int bg, int attr)
{
    const struct itefont *f = p->font;
    const unsigned char *bits = 0;
    unsigned char *q, *dst;
    int y, pl, b;

    if (glyph >= f->first && glyph <= f->last && glyph != 0)
        bits = f->bits + (glyph - f->first) * f->height;
    q = at(p, (long) row * f->height, col);
    for (y = 0; y < f->height; y++, q += p->stride) {
        b = bits ? bits[y] : 0;
        /* Bold is a brighter colour with 4 planes; with fewer, thicker. */
        if ((attr & ITE_ATTR_BOLD) && p->depth < 4)
            b |= b >> 1;
        if ((attr & ITE_ATTR_UNDERLINE) && y == f->height - 1)
            b = 0xff;
        for (pl = 0, dst = q; pl < p->depth; pl++, dst += p->planestep) {
            if (fg >> pl & 1)
                *dst = (bg >> pl & 1) ? 0xff : b;
            else
                *dst = (bg >> pl & 1) ? ~b : 0;
        }
    }
}

void
planar_copyrows(const struct planar *p, int src, int dst, int n)
{
    int h = p->font->height, pl;
    long lines = (long) n * h, y, span;
    unsigned char *s, *d;

    if (n <= 0 || src == dst)
        return;
    if (consecutive(p)) {
        span = p->cols;
        for (pl = 0; pl < p->depth; pl++) {
            s = at(p, (long) src * h, 0) + pl * p->planestep;
            d = at(p, (long) dst * h, 0) + pl * p->planestep;
            if (span == p->stride) {
                copy(d, s, lines * span);
                continue;
            }
            if (dst < src) {
                for (y = 0; y < lines; y++)
                    copy(d + y * p->stride, s + y * p->stride, span);
            } else {
                for (y = lines - 1; y >= 0; y--)
                    copy(d + y * p->stride, s + y * p->stride, span);
            }
        }
        return;
    }

    /* Planes interleaved in each group: one run of all planes per line. */
    span = (long) ((p->cols + 1) / 2) * p->groupstep;
    s = at(p, (long) src * h, 0);
    d = at(p, (long) dst * h, 0);
    if (span == p->stride) {
        copy(d, s, lines * span);
    } else if (dst < src) {
        for (y = 0; y < lines; y++)
            copy(d + y * p->stride, s + y * p->stride, span);
    } else {
        for (y = lines - 1; y >= 0; y--)
            copy(d + y * p->stride, s + y * p->stride, span);
    }
}

void
planar_eraserows(const struct planar *p, int row, int n, int bg)
{
    long lines = (long) n * p->font->height;
    int pl;

    if (n <= 0)
        return;
    if (consecutive(p) && p->cols == p->stride) {
        for (pl = 0; pl < p->depth; pl++)
            fill(at(p, (long) row * p->font->height, 0) + pl * p->planestep,
                 (bg >> pl & 1) ? 0xff : 0, lines * p->stride);
        return;
    }
    for (; n > 0; n--, row++)
        planar_erasecols(p, row, 0, p->cols, bg);
}

void
planar_copycols(const struct planar *p, int row, int src, int dst, int n)
{
    int h = p->font->height, y, pl, i;
    unsigned char *line, *pb;

    if (n <= 0 || src == dst)
        return;
    for (y = 0; y < h; y++) {
        line = at(p, (long) row * h + y, 0);
        for (pl = 0; pl < p->depth; pl++) {
            pb = line + pl * p->planestep;
            if (consecutive(p)) {
                copy(pb + dst, pb + src, n);
            } else if (dst < src) {
                for (i = 0; i < n; i++)
                    pb[((dst + i) >> 1) * p->groupstep + ((dst + i) & 1)] =
                        pb[((src + i) >> 1) * p->groupstep + ((src + i) & 1)];
            } else {
                for (i = n - 1; i >= 0; i--)
                    pb[((dst + i) >> 1) * p->groupstep + ((dst + i) & 1)] =
                        pb[((src + i) >> 1) * p->groupstep + ((src + i) & 1)];
            }
        }
    }
}

void
planar_erasecols(const struct planar *p, int row, int col, int n, int bg)
{
    int h = p->font->height, y, pl, i, v;
    unsigned char *line, *pb;

    if (n <= 0)
        return;
    for (y = 0; y < h; y++) {
        line = at(p, (long) row * h + y, 0);
        for (pl = 0; pl < p->depth; pl++) {
            pb = line + pl * p->planestep;
            v = (bg >> pl & 1) ? 0xff : 0;
            if (consecutive(p)) {
                fill(pb + col, v, n);
            } else {
                for (i = col; i < col + n; i++)
                    pb[(i >> 1) * p->groupstep + (i & 1)] = v;
            }
        }
    }
}

/* Invert the cell in every plane: called again, it removes the cursor. */
void
planar_cursor(const struct planar *p, int row, int col)
{
    int h = p->font->height, y, pl;
    unsigned char *q = at(p, (long) row * h, col), *dst;

    for (y = 0; y < h; y++, q += p->stride)
        for (pl = 0, dst = q; pl < p->depth; pl++, dst += p->planestep)
            *dst = ~*dst;
}
