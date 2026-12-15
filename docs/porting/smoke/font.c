/*
 * Host test "font" (D86, E10): both ite fonts have a glyph for every
 * code the renderer can be given.  ite.c's glyph() passes 0x20-0x7e and
 * 0xa0-0xff unchanged, and the DEC Special Graphics characters as glyphs
 * 1-31, except those also in Latin-1 (7, 8, 30, 31).  A glyph counts as
 * present if it has a pixel set; only the spaces and the soft hyphen may
 * be blank.
 */
#include <stdio.h>
#include "../../../sys/m68k/cons/itedisp.h"

extern const struct itefont itefont_font8x8, itefont_spleen8x16;

static int failed;

static int
blank(const struct itefont *f, int g)
{
    const unsigned char *b = f->bits + (g - f->first) * f->height;
    int y;

    for (y = 0; y < f->height; y++)
        if (b[y])
            return 0;
    return 1;
}

static void
check(const char *name, const struct itefont *f, int height)
{
    int g;

    if (f->width != 8 || f->height != height || f->first > 1 || f->last < 0xff) {
        printf("FAIL %s: %dx%d, glyphs %d-%d\n", name, f->width, f->height, f->first, f->last);
        failed = 1;
        return;
    }
    for (g = 1; g <= 0xff; g++) {
        int wanted = (g >= 1 && g <= 31 && g != 7 && g != 8 && g != 30 && g != 31) ||
                     (g >= 0x20 && g <= 0x7e) || (g >= 0xa0 && g <= 0xff);
        int may_be_blank = g == 0x20 || g == 0xa0 || g == 0xad;

        if (wanted && ! may_be_blank && blank(f, g)) {
            printf("FAIL %s: glyph %d (0x%02x) is blank\n", name, g, g);
            failed = 1;
        }
    }
}

int
main(void)
{
    check("font8x8", &itefont_font8x8, 8);
    check("spleen8x16", &itefont_spleen8x16, 16);
    if (! failed)
        printf("font ok\n");
    return failed;
}
