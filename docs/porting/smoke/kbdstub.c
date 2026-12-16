/*
 * What the keyboard tests itekbd and itekbdrep link: a display that
 * only counts bells, the tty layer as far as ite.c uses it, with input
 * kept in a string, and timeout() that keeps the last callout and
 * counts those pending (D89).
 */
#include <sys/param.h>
#include <sys/conf.h>
#include <sys/tty.h>
#include <sys/systm.h>
#include "kbdstub.h"

char input[64];
int ninput, bells;
void (*callfun)(caddr_t);
int calltime, untimeouts, ncallouts;

static const struct itemode modes[] = {
    { "test-1", 640, 200, 1 },
};

static int
f_init(int mode, const struct itefont *font, int *cols, int *rows)
{
    *cols = modes[mode].width / font->width;
    *rows = modes[mode].height / font->height;
    return 0;
}

static void f_putc(int row, int col, int glyph, int fg, int bg, int attr) {}
static void f_copyrows(int src, int dst, int n) {}
static void f_eraserows(int row, int n, int bg) {}
static void f_copycols(int row, int src, int dst, int n) {}
static void f_erasecols(int row, int col, int n, int bg) {}
static int f_scroll(int top, int bottom, int n, int bg) { return 1; }
static void f_cursor(int on, int row, int col) {}
static void f_setcolor(int index, int r, int g, int b) {}
static void f_bell() { bells++; }

const struct itedisplay kbd_display = {
    modes, 1, f_init, f_putc, f_copyrows, f_eraserows, f_copycols,
    f_erasecols, f_scroll, f_cursor, f_setcolor, f_bell, 0, 0,
};

static const unsigned char nobits[256 * 8];
const struct itefont kbd_font = { 8, 8, 0x00, 0xff, nobits };

int
streq(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

void
tclear()
{
    ninput = 0;
    input[0] = 0;
    bells = 0;
}

/* Write s as tty output, for the terminal's modes. */
void
twrite(const char *s)
{
    struct tty *tp = &itettys[0];

    while (*s)
        putc(*s++, &tp->t_outq);
    itestart(tp);
}

/* Press and release a key. */
void
tap(int code)
{
    itekbd_key(code, 0);
    itekbd_key(code, 1);
}

/* Check the input, and show it if it is wrong. */
void
checkin(const char *what, const char *expect)
{
    char buf[8];
    int i;

    if (! streq(input, expect)) {
        kputs("got");
        for (i = 0; i < ninput; i++) {
            buf[0] = ' ';
            buf[1] = "0123456789abcdef"[(input[i] >> 4) & 15];
            buf[2] = "0123456789abcdef"[input[i] & 15];
            buf[3] = 0;
            kputs(buf);
        }
        kputs("\n");
    }
    check(what, streq(input, expect));
}

void
timeout(void (*fun)(caddr_t), caddr_t arg, int t)
{
    callfun = fun;
    calltime = t;
    ncallouts++;
}

void
untimeout(void (*fun)(caddr_t), caddr_t arg)
{
    if (fun == callfun && ncallouts > 0 && --ncallouts == 0)
        callfun = 0;
    untimeouts++;
}

void
ttyinput(int c, struct tty *tp)
{
    if (ninput < sizeof(input) - 1)
        input[ninput++] = c;
    input[ninput] = 0;
}

void gsignal(int pgrp, int sig) {}
void ttychars(struct tty *tp) {}
int ttyopen(dev_t dev, struct tty *tp) { return 0; }
void ttyclose(struct tty *tp) {}
void ttywflush(struct tty *tp) {}
void ttyowake(struct tty *tp) {}
int ttread(struct tty *tp, struct uio *uio, int flag) { return 0; }
int ttwrite(struct tty *tp, struct uio *uio, int flag) { return 0; }
int ttyselect(struct tty *tp, int rw) { return 0; }
int ttioctl(struct tty *tp, u_int com, caddr_t data, int flag) { return -1; }

/* A clist as a plain buffer. */
static char qbuf[256];
static int qhead, qtail;

int
putc(int c, struct clist *q)
{
    qbuf[qtail++ % sizeof(qbuf)] = c;
    q->c_cc++;
    return 0;
}

int
q_to_b(struct clist *q, char *cp, int cc)
{
    int n = 0;

    while (n < cc && q->c_cc > 0) {
        cp[n++] = qbuf[qhead++ % sizeof(qbuf)];
        q->c_cc--;
    }
    return n;
}
