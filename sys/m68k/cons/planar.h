/*
 * The CPU planar text renderer (D86, E4): the ite operations over
 * bitplanes in memory, for 8-pixel-wide fonts.  The memory layout is
 * given as numbers, so that one renderer serves both machines:
 *
 *   Amiga, separate planes:  planestep = stride * height, groupstep 2
 *   Amiga, interleaved:      planestep = bytes per line,  groupstep 2,
 *                            stride = bytes per line * depth
 *   Atari ST/TT:             planestep 2, groupstep = 2 * depth
 *
 * A byte of plane p for pixel line y and character column c is at
 * base + p * planestep + y * stride + (c / 2) * groupstep + (c % 2).
 */
#ifndef _PLANAR_H
#define _PLANAR_H

struct planar {
    unsigned char *base;            /* plane 0, pixel line 0 */
    long stride;                    /* from one pixel line to the next */
    long planestep;                 /* from one plane to the next */
    int groupstep;                  /* from one 16-pixel group to the next */
    int depth;                      /* planes, 1 to 8 */
    int rows, cols;                 /* in characters */
    const struct itefont *font;
};

void planar_init(struct planar *p, unsigned char *base, int width, int height, int depth,
                 long stride, long planestep, int groupstep, const struct itefont *font);
void planar_putc(const struct planar *p, int row, int col, int glyph, int fg, int bg,
                 int attr);
void planar_copyrows(const struct planar *p, int src, int dst, int n);
void planar_eraserows(const struct planar *p, int row, int n, int bg);
void planar_copycols(const struct planar *p, int row, int src, int dst, int n);
void planar_erasecols(const struct planar *p, int row, int col, int n, int bg);
void planar_cursor(const struct planar *p, int row, int col);

#endif
