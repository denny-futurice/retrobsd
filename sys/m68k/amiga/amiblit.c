/*
 * Blitter primitives for the text console (D86, D88, E5), see amiblit.h.
 * Amiga Hardware Reference Manual, chapter 6 (Blitter Hardware):
 *
 * - A character is one blit per plane, one word wide and a font height
 *   tall.  Channel A, without DMA, is the column mask: BLTADAT all ones,
 *   cut by BLTAFWM/BLTALWM to the high byte (even column) or the low byte
 *   (odd); the masks apply to A's data with or without DMA ("Blitter
 *   Hardware / Shifts and Masks", and the guidelines for copying an
 *   arbitrary region).  B is the glyph from the cache, shifted 8 for an
 *   odd column; C and D are the screen.  The minterm picks, where A is
 *   1, the plane's foreground bit for a glyph bit 1 and its background
 *   bit for 0, and keeps C where A is 0.
 * - Line copies are A to D, descending (BLTCON1 DESC, pointers at the
 *   last word) when the destination is after the source, so that an
 *   overlapping copy reads every word before it is written.
 * - Erases are D only (minterm 0 or ff), or C to D with A as the mask
 *   for a range of columns.
 * - A blit is at most 1024 lines (BLTSIZE); taller ones are split.
 * - The busy flag in DMACONR may not be set yet just after BLTSIZE is
 *   written: read a custom register once before testing it ("Blitter
 *   Done Flag").
 */
#include "../cons/itedisp.h"
#include "custom.h"
#include "amiblit.h"

#define MAXLINES        1024

/* Minterms with A the mask, B the glyph, C the screen, by (fg bit, bg bit). */
#define MT_KEEP         0x0a    /* A ? 0 : C */
#define MT_INVERSE      0x3a    /* A ? !B : C */
#define MT_GLYPH        0xca    /* A ? B : C */
#define MT_SET          0xfa    /* A ? 1 : C */
static const unsigned char putc_minterm[4] = { MT_KEEP, MT_INVERSE, MT_GLYPH, MT_SET };

#define MT_COPY         0xf0    /* D = A */
#define MT_ONES         0xff
#define MT_ZEROS        0x00

void
amiblit_wait()
{
    (void) CUSTOM(DMACONR);
    while (CUSTOM(DMACONR) & DMA_BBUSY)
        continue;
}

void
amiblit_cache(unsigned short *cache, const struct itefont *font)
{
    int g, y, h = font->height;
    const unsigned char *bits;

    for (g = 0; g < AMIBLIT_GLYPHS; g++) {
        bits = 0;
        if (g != 0 && g >= font->first && g <= font->last)
            bits = font->bits + (g - font->first) * h;
        for (y = 0; y < h; y++)
            *cache++ = bits ? bits[y] << 8 : 0;
    }
}

static int
interleaved(const struct amiblit *b)
{
    return b->stride == b->planestep * b->depth;
}

void
amiblit_putc(const struct amiblit *b, long y, int col, int glyph, int fg, int bg)
{
    unsigned char *d = b->base + y * b->stride + (col >> 1) * 2;
    int odd = col & 1, p;

    if (glyph < 0 || glyph >= AMIBLIT_GLYPHS)
        glyph = 0;
    for (p = 0; p < b->depth; p++, d += b->planestep) {
        amiblit_wait();
        CUSTOM(BLTCON0) = BLTCON0_USEB | BLTCON0_USEC | BLTCON0_USED |
            putc_minterm[(fg >> p & 1) << 1 | (bg >> p & 1)];
        CUSTOM(BLTCON1) = BLTCON1_BSH(odd ? 8 : 0);
        CUSTOM(BLTAFWM) = odd ? 0x00ff : 0xff00;
        CUSTOM(BLTALWM) = odd ? 0x00ff : 0xff00;
        CUSTOM(BLTADAT) = 0xffff;
        CUSTOM(BLTBMOD) = 0;
        CUSTOM(BLTCMOD) = b->stride - 2;
        CUSTOM(BLTDMOD) = b->stride - 2;
        CUSTOML(BLTBPTH) = (unsigned long) (b->glyphs + glyph * b->fh);
        CUSTOML(BLTCPTH) = (unsigned long) d;
        CUSTOML(BLTDPTH) = (unsigned long) d;
        CUSTOM(BLTSIZE) = BLTSIZE_HW(b->fh, 1);
    }
}

/* Copy h lines of bpr bytes, mod bytes apart, from s to d. */
static void
copy(const struct amiblit *b, unsigned char *s, unsigned char *d, long h, int mod)
{
    long line = b->bpr + mod, c, off;
    int desc = d > s;

    while (h > 0) {
        c = h > MAXLINES ? MAXLINES : h;
        amiblit_wait();
        CUSTOM(BLTCON0) = BLTCON0_USEA | BLTCON0_USED | MT_COPY;
        CUSTOM(BLTCON1) = desc ? BLTCON1_DESC : 0;
        CUSTOM(BLTAFWM) = 0xffff;
        CUSTOM(BLTALWM) = 0xffff;
        CUSTOM(BLTAMOD) = mod;
        CUSTOM(BLTDMOD) = mod;
        if (desc) {
            /* The last c lines, from their last word. */
            off = (h - c) * line + (c - 1) * line + b->bpr - 2;
            CUSTOML(BLTAPTH) = (unsigned long) (s + off);
            CUSTOML(BLTDPTH) = (unsigned long) (d + off);
        } else {
            CUSTOML(BLTAPTH) = (unsigned long) s;
            CUSTOML(BLTDPTH) = (unsigned long) d;
            s += c * line;
            d += c * line;
        }
        CUSTOM(BLTSIZE) = BLTSIZE_HW(c, b->bpr / 2);
        h -= c;
    }
}

void
amiblit_copylines(const struct amiblit *b, long src, long dst, long n)
{
    unsigned char *s = b->base + src * b->stride, *d = b->base + dst * b->stride;
    int p;

    if (n <= 0 || src == dst)
        return;
    if (interleaved(b)) {
        copy(b, s, d, n * b->depth, b->planestep - b->bpr);
        return;
    }
    for (p = 0; p < b->depth; p++, s += b->planestep, d += b->planestep)
        copy(b, s, d, n, b->stride - b->bpr);
}

/* Fill h lines of bpr bytes, mod bytes apart, at d with ones or zeros. */
static void
fill(const struct amiblit *b, unsigned char *d, long h, int mod, int ones)
{
    long c;

    while (h > 0) {
        c = h > MAXLINES ? MAXLINES : h;
        amiblit_wait();
        CUSTOM(BLTCON0) = BLTCON0_USED | (ones ? MT_ONES : MT_ZEROS);
        CUSTOM(BLTCON1) = 0;
        CUSTOM(BLTDMOD) = mod;
        CUSTOML(BLTDPTH) = (unsigned long) d;
        CUSTOM(BLTSIZE) = BLTSIZE_HW(c, b->bpr / 2);
        d += c * (b->bpr + mod);
        h -= c;
    }
}

void
amiblit_eraselines(const struct amiblit *b, long y, long n, int bg)
{
    unsigned char *d = b->base + y * b->stride;
    int all = (1 << b->depth) - 1, p;

    if (n <= 0)
        return;
    /* Every plane the same: interleaved, one blit for all of them. */
    if (interleaved(b) && (bg == 0 || (bg & all) == all)) {
        fill(b, d, n * b->depth, b->planestep - b->bpr, bg != 0);
        return;
    }
    for (p = 0; p < b->depth; p++, d += b->planestep)
        fill(b, d, n, b->stride - b->bpr, bg >> p & 1);
}

void
amiblit_erasecols(const struct amiblit *b, long y, long n, int col, int ncols, int bg)
{
    int x0 = col * 8, x1 = (col + ncols) * 8 - 1;
    int words = (x1 >> 4) - (x0 >> 4) + 1, mod = b->stride - words * 2, p;
    unsigned short fwm = 0xffff >> (x0 & 15), lwm = 0xffff << (15 - (x1 & 15));
    unsigned char *d0 = b->base + y * b->stride + (x0 >> 4) * 2, *d;
    long h, c;

    if (n <= 0 || ncols <= 0)
        return;
    for (p = 0; p < b->depth; p++, d0 += b->planestep) {
        for (h = n, d = d0; h > 0; h -= c, d += c * b->stride) {
            c = h > MAXLINES ? MAXLINES : h;
            amiblit_wait();
            CUSTOM(BLTCON0) = BLTCON0_USEC | BLTCON0_USED | ((bg >> p & 1) ? MT_SET : MT_KEEP);
            CUSTOM(BLTCON1) = 0;
            CUSTOM(BLTAFWM) = fwm;
            CUSTOM(BLTALWM) = lwm;
            CUSTOM(BLTADAT) = 0xffff;
            CUSTOM(BLTCMOD) = mod;
            CUSTOM(BLTDMOD) = mod;
            CUSTOML(BLTCPTH) = (unsigned long) d;
            CUSTOML(BLTDPTH) = (unsigned long) d;
            CUSTOM(BLTSIZE) = BLTSIZE_HW(c, words);
        }
    }
}
