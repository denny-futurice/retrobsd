/*
 * Blitter primitives for the text console (D86, D88, E5): character
 * cells, line copies and erases on bitplanes in chip RAM.  No kernel
 * headers, so that the WinUAE test uae-blit runs them against planar.c.
 *
 * The bitmap is described as for planar.c: a byte of plane p for pixel
 * line y and byte x is at base + p * planestep + y * stride + x, with
 * bpr bytes (even) of each plane shown per line.  Lines are pixel lines;
 * the caller maps character rows onto them.  Each call waits for the
 * blit before it, not for its own: amiblit_wait() before the CPU touches
 * the bitmap.
 */
#ifndef _MACHINE_AMIGA_AMIBLIT_H_
#define _MACHINE_AMIGA_AMIBLIT_H_

struct itefont;

struct amiblit {
    unsigned char *base;            /* plane 0, pixel line 0 */
    long stride;                    /* from one pixel line to the next */
    long planestep;                 /* from one plane to the next */
    int bpr;                        /* bytes per line of one plane, even */
    int depth;                      /* planes */
    int fh;                         /* font height */
    const unsigned short *glyphs;   /* the glyph cache, chip RAM */
};

/* The glyph cache: one word per glyph line, glyph in the high byte, glyphs 0-255. */
#define AMIBLIT_GLYPHS          256
#define AMIBLIT_CACHE_SIZE(fh)  (AMIBLIT_GLYPHS * (fh) * 2)

void amiblit_wait(void);
void amiblit_cache(unsigned short *cache, const struct itefont *font);
void amiblit_putc(const struct amiblit *b, long y, int col, int glyph, int fg, int bg);
void amiblit_copylines(const struct amiblit *b, long src, long dst, long n);
void amiblit_eraselines(const struct amiblit *b, long y, long n, int bg);
void amiblit_erasecols(const struct amiblit *b, long y, long n, int col, int ncols, int bg);

#endif
