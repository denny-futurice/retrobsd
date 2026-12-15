/*
 * ite: the terminal on a board's display and keyboard (D86), shared by
 * all boards.  The board's display backend implements struct itedisplay
 * (06-graphics-console.md, part E4); libvterm interprets the output.
 */
#ifndef _ITE_H
#define _ITE_H

#define NITE 1

/*
 * A font: one byte per glyph line, bit 7 the leftmost pixel, glyphs
 * first..last in order.  Glyphs 0x01-0x1f are the DEC Special Graphics
 * characters 0x60-0x7e (glyph = character - 0x5f, as in the VT100), 0x20
 * and up Latin-1; the renderer draws glyph 0 as a blank.
 */
struct itefont {
    unsigned char width, height;    /* pixels; width 8 */
    unsigned char first, last;      /* glyphs present */
    const unsigned char *bits;      /* height bytes per glyph */
};

/* A display mode the backend offers. */
struct itemode {
    const char *name;               /* e.g. "pal-lace-4" */
    unsigned short width, height;   /* pixels */
    unsigned char depth;            /* bitplanes */
};

/* Attributes passed to putc(); colours are pixel values below 1 << depth. */
#define ITE_ATTR_BOLD       0x01
#define ITE_ATTR_UNDERLINE  0x02

/*
 * The display backend, in character cells.  Rows and columns count from
 * 0; copyrows() and copycols() must handle overlapping ranges.  scroll()
 * is an optional fast path for scrolling rows top..bottom (inclusive) up
 * by n (down for n < 0) and clearing the new rows; it returns 0 if it did
 * nothing, and the rows are then moved with copyrows() and eraserows().
 * cursor() shows (on = 1) or removes (on = 0) the cursor at a cell; ite
 * removes it before any other drawing.  bell, scroll and view may be
 * NULL.
 */
struct itedisplay {
    const struct itemode *modes;
    int nmodes;
    int  (*init)(int mode, const struct itefont *font, int *cols, int *rows);
    void (*putc)(int row, int col, int glyph, int fg, int bg, int attr);
    void (*copyrows)(int src, int dst, int n);
    void (*eraserows)(int row, int n, int bg);
    void (*copycols)(int row, int src, int dst, int n);
    void (*erasecols)(int row, int col, int n, int bg);
    int  (*scroll)(int top, int bottom, int n, int bg);
    void (*cursor)(int on, int row, int col);
    void (*setcolor)(int index, int r, int g, int b);   /* 4 bits each */
    void (*bell)(void);
    void (*sync)(void);
    int  (*view)(int lines);    /* scrollback, not used yet (R8) */
};

#ifdef KERNEL

/*
 * Attach a display, in mode "mode" of its list, with a font; returns 0 or
 * an error.  The keyboard's console input, cngetc(), comes from pollc,
 * which returns a character or -1; NULL until there is a keyboard.
 */
int ite_attach(const struct itedisplay *disp, int mode, const struct itefont *font);
void ite_attach_kbd(int (*pollc)(void));

/* Input from the keyboard to the tty, a byte at a time. */
void ite_input(int c);

int iteopen(dev_t dev, int flag, int mode);
int iteclose(dev_t dev, int flag, int mode);
int iteread(dev_t dev, struct uio *uio, int flag);
int itewrite(dev_t dev, struct uio *uio, int flag);
int iteselect(dev_t dev, int rw);
int iteioctl(dev_t dev, u_int cmd, caddr_t addr, int flag);
void itestart(struct tty *tp);
void iteputc(dev_t dev, char c);
char itegetc(dev_t dev);

extern struct tty itettys[NITE];

#endif

#endif
