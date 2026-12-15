/*
 * Host test "planar" (D86, E10): sys/m68k/cons/planar.c against a model
 * that keeps one byte per pixel.  Random operations go to both; after
 * each one, every pixel read back from the bitplanes must equal the
 * model's.  This runs for the Amiga layouts (separate and interleaved
 * planes) and the Atari layout, each also with padding at the end of the
 * lines, at depths 1, 2 and 4, with both fonts, and with an even and an
 * odd number of columns (the Atari layout then has half a group spare).  A few fixed checks pin
 * the exact byte addresses of each layout.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../../sys/m68k/cons/itedisp.h"
#include "../../../sys/m68k/cons/planar.h"

extern const struct itefont itefont_font8x8, itefont_spleen8x16;

#define MAXW 128                /* pixels: 16 columns; also run at 15 */
#define H 64                    /* 8 rows of 8x8, 4 of 8x16 */
#define PAD 6                   /* bytes of padding per line */

enum { AMIGA, AMIGA_INTERLEAVED, ATARI };
static const char *layoutname[] = { "amiga", "amiga-interleaved", "atari" };

static unsigned char mem[(MAXW / 8 + PAD) * H * 8 + 64];
static unsigned char model[H][MAXW];
static int W;
static struct planar p;
static int depth, failed;
static const char *what;
static unsigned long seed = 1;

static int
rnd(int n)
{
    seed = seed * 1103515245 + 12345;
    return (seed >> 16) % n;
}

static void
setup(int layout, int d, int pad, const struct itefont *f)
{
    int bpl = W / 8 + pad;      /* bytes per line in one plane */

    depth = d;
    memset(mem, 0x5a, sizeof mem);
    switch (layout) {
    case AMIGA:
        planar_init(&p, mem, W, H, d, bpl, (long) bpl * H, 2, f);
        break;
    case AMIGA_INTERLEAVED:
        planar_init(&p, mem, W, H, d, (long) bpl * d, bpl, 2, f);
        break;
    case ATARI:
        /* Every plane has its word in each group; pad by whole groups. */
        planar_init(&p, mem, W, H, d, ((W + 15) / 16 + pad / 2) * 2 * d, 2, 2 * d, f);
        break;
    }
    /* Start from a known screen in both. */
    planar_eraserows(&p, 0, p.rows, 0);
    memset(model, 0, sizeof model);
}

static int
readpixel(int x, int y)
{
    unsigned char *b = p.base + y * p.stride + (x >> 4) * p.groupstep + ((x >> 3) & 1);
    int pl, v = 0;

    for (pl = 0; pl < depth; pl++)
        v |= (b[pl * p.planestep] >> (7 - (x & 7)) & 1) << pl;
    return v;
}

static void
compare(void)
{
    int x, y;

    if (failed)
        return;
    for (y = 0; y < p.rows * p.font->height; y++)
        for (x = 0; x < W; x++)
            if (readpixel(x, y) != model[y][x]) {
                printf("FAIL planar: %s: pixel %d,%d is %d, expected %d\n",
                       what, x, y, readpixel(x, y), model[y][x]);
                failed = 1;
                return;
            }
}

/* The model's operations, written for clarity. */
static void
m_putc(int row, int col, int g, int fg, int bg, int attr)
{
    const struct itefont *f = p.font;
    int x, y, b;

    for (y = 0; y < f->height; y++) {
        b = (g >= f->first && g <= f->last && g != 0) ? f->bits[(g - f->first) * f->height + y] : 0;
        if ((attr & ITE_ATTR_BOLD) && depth < 4)
            b |= b >> 1;
        if ((attr & ITE_ATTR_UNDERLINE) && y == f->height - 1)
            b = 0xff;
        for (x = 0; x < 8; x++)
            model[row * f->height + y][col * 8 + x] = (b >> (7 - x) & 1) ? fg : bg;
    }
}

static void
m_copyrows(int src, int dst, int n)
{
    int h = p.font->height;

    memmove(model[dst * h], model[src * h], (size_t) n * h * MAXW);
}

static void
m_erasecols(int row, int col, int n, int bg)
{
    int y, h = p.font->height;

    for (y = row * h; y < (row + 1) * h; y++)
        memset(&model[y][col * 8], bg, n * 8);
}

static void
m_copycols(int row, int src, int dst, int n)
{
    int y, h = p.font->height;

    for (y = row * h; y < (row + 1) * h; y++)
        memmove(&model[y][dst * 8], &model[y][src * 8], n * 8);
}

static void
m_cursor(int row, int col)
{
    int x, y, h = p.font->height;

    for (y = row * h; y < (row + 1) * h; y++)
        for (x = col * 8; x < col * 8 + 8; x++)
            model[y][x] ^= (1 << depth) - 1;
}

static void
randomops(int count)
{
    int i, a, b, n, c = 1 << depth;

    for (i = 0; i < count && ! failed; i++) {
        switch (rnd(7)) {
        case 0:
        case 1: {
            int row = rnd(p.rows), col = rnd(p.cols), g = rnd(256);
            int fg = rnd(c), bg = rnd(c), attr = rnd(4);

            planar_putc(&p, row, col, g, fg, bg, attr);
            m_putc(row, col, g, fg, bg, attr);
            what = "putc";
            break;
        }
        case 2:
            a = rnd(p.rows);
            b = rnd(p.rows);
            n = 1 + rnd(p.rows - (a > b ? a : b));
            planar_copyrows(&p, a, b, n);
            m_copyrows(a, b, n);
            what = "copyrows";
            break;
        case 3:
            a = rnd(p.rows);
            n = 1 + rnd(p.rows - a);
            b = rnd(c);
            planar_eraserows(&p, a, n, b);
            for (; n > 0; n--, a++)
                m_erasecols(a, 0, p.cols, b);
            what = "eraserows";
            break;
        case 4: {
            int row = rnd(p.rows);

            a = rnd(p.cols);
            b = rnd(p.cols);
            n = 1 + rnd(p.cols - (a > b ? a : b));
            planar_copycols(&p, row, a, b, n);
            m_copycols(row, a, b, n);
            what = "copycols";
            break;
        }
        case 5: {
            int row = rnd(p.rows);

            a = rnd(p.cols);
            n = 1 + rnd(p.cols - a);
            b = rnd(c);
            planar_erasecols(&p, row, a, n, b);
            m_erasecols(row, a, n, b);
            what = "erasecols";
            break;
        }
        case 6:
            a = rnd(p.rows);
            b = rnd(p.cols);
            planar_cursor(&p, a, b);
            m_cursor(a, b);
            what = "cursor";
            break;
        }
        compare();
    }
}

/* Padding bytes must never be written. */
static void
checkpadding(int layout, int pad)
{
    int y, pl, i, lines = p.rows * p.font->height;

    if (pad == 0 || failed)
        return;
    for (y = 0; y < lines; y++)
        for (pl = 0; pl < (layout == ATARI ? 1 : depth); pl++)
            for (i = (layout == ATARI ? (p.cols + 1) / 2 * 2 * depth : W / 8);
                 i < (layout == ATARI ? p.stride : W / 8 + pad); i++)
                if (p.base[y * p.stride + pl * (layout == ATARI ? 0 : p.planestep) + i] != 0x5a) {
                    printf("FAIL planar: %s: padding written in line %d\n", layoutname[layout], y);
                    failed = 1;
                    return;
                }
}

/* Fixed addresses: glyph 'A' (8x8) in colour 5 on 2, row 1, column 3. */
static void
fixed(void)
{
    static const unsigned char a8[] = { 0x30, 0x78, 0xcc, 0xcc, 0xfc, 0xcc, 0xcc, 0x00 };
    const unsigned char *g = itefont_font8x8.bits + ('A' - itefont_font8x8.first) * 8;
    long off;

    if (memcmp(g, a8, 8) != 0) {
        printf("FAIL planar: font8x8 'A' is not the expected bitmap\n");
        failed = 1;
        return;
    }
    /* Amiga, separate planes of 16 bytes a line: column 3 is byte 3. */
    W = 128;
    setup(AMIGA, 4, 0, &itefont_font8x8);
    planar_putc(&p, 1, 3, 'A', 5, 2, 0);
    off = 8 * 16 + 3;
    if (mem[off] != a8[0] || mem[off + 1 * 16 * H] != (unsigned char) ~a8[0] ||
        mem[off + 2 * 16 * H] != a8[0] || mem[off + 3 * 16 * H] != 0) {
        printf("FAIL planar: amiga: 'A' not at byte %ld of each plane\n", off);
        failed = 1;
    }
    /*
     * Atari, 4 planes: column 3 is the low byte of the second group, whose
     * plane words are at 8, 10, 12, 14; a line is 8 groups of 8 bytes.
     */
    setup(ATARI, 4, 0, &itefont_font8x8);
    planar_putc(&p, 1, 3, 'A', 5, 2, 0);
    off = 8 * 64 + 8 + 1;
    if (mem[off] != a8[0] || mem[off + 2] != (unsigned char) ~a8[0] ||
        mem[off + 4] != a8[0] || mem[off + 6] != 0 || mem[off - 1] != 0) {
        printf("FAIL planar: atari: 'A' not at byte %ld of the group\n", off);
        failed = 1;
    }
}

/* All layouts, paddings, depths and fonts at one width; 0 if all pass. */
static int
sweep(int width)
{
    static const struct itefont *fonts[] = { &itefont_font8x8, &itefont_spleen8x16 };
    static const int depths[] = { 1, 2, 4 };
    int layout, d, f, pad;

    W = width;
    for (layout = AMIGA; layout <= ATARI; layout++)
        for (pad = 0; pad <= PAD; pad += PAD)
            for (d = 0; d < 3; d++)
                for (f = 0; f < 2; f++) {
                    setup(layout, depths[d], pad, fonts[f]);
                    randomops(3000);
                    checkpadding(layout, pad);
                    if (failed) {
                        printf("  in %s, %d columns, pad %d, depth %d, %dx%d\n",
                               layoutname[layout], p.cols, pad, depths[d], fonts[f]->width,
                               fonts[f]->height);
                        return 1;
                    }
                }
    return 0;
}

int
main(void)
{
    fixed();
    if (failed || sweep(128) || sweep(120))
        return 1;
    printf("planar ok\n");
    return 0;
}
