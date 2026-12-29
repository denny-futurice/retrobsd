/*
 * ite.c with libvterm (D86): output drawn on a fake display that logs
 * each call, then compared with the calls a terminal must make: text and
 * the cursor, colours and attributes, erasing, scrolling (by copying and
 * by the backend's fast path), inserting characters, DEC graphics,
 * Latin-1 and 8-bit controls, replies to the tty in 7- and 8-bit form,
 * the bell, a 1-plane display, output while drawing, a 160x120
 * terminal in libvterm's arena, and the mode ioctls (D93): the list, a
 * switch with its new size and SIGWINCH, and the requests refused.
 */
#include <sys/param.h>
#include <sys/conf.h>
#include <sys/tty.h>
#include <sys/systm.h>
#include <sys/errno.h>
#include <sys/iteioctl.h>
#include <sys/signal.h>
#include <machine/cons/ite.h>
#include "ktest.h"

static char tlog[1024];
static int loglen;
static int scroll_ok;
static int init_fail;
static int sigpgrp, signum;

static void
logc(int c)
{
    if (loglen < sizeof(tlog) - 1)
        tlog[loglen++] = c;
    tlog[loglen] = 0;
}

static void
logn(int n)
{
    char buf[12];
    int i = 0;

    if (n < 0) {
        logc('-');
        n = -n;
    }
    do {
        buf[i++] = '0' + n % 10;
        n /= 10;
    } while (n);
    while (i > 0)
        logc(buf[--i]);
}

/* Log an operation letter and its arguments: "P0,1,65,7,0,0;". */
static void
logop(int op, int n, int a, int b, int c, int d, int e, int f)
{
    int args[6] = { a, b, c, d, e, f }, i;

    logc(op);
    for (i = 0; i < n; i++) {
        if (i > 0)
            logc(',');
        logn(args[i]);
    }
    logc(';');
}

static const struct itemode modes[] = {
    { "test-4", 640, 256, 4 },
    { "test-1", 640, 200, 1 },
    { "big-1", 1280, 960, 1 },
};

static int
f_init(int mode, const struct itefont *font, int *cols, int *rows)
{
    if (init_fail)
        return EINVAL;
    *cols = modes[mode].width / font->width;
    *rows = modes[mode].height / font->height;
    logop('I', 1, mode, 0, 0, 0, 0, 0);
    return 0;
}

static void
f_putc(int row, int col, int glyph, int fg, int bg, int attr)
{
    logop('P', 6, row, col, glyph, fg, bg, attr);
    /* Output while drawing, as a printf() from a callback would make. */
    if (glyph == '!')
        iteputc(makedev(ITE_MAJOR, 0), 'x');
}

static void
f_copyrows(int src, int dst, int n)
{
    logop('R', 3, src, dst, n, 0, 0, 0);
}

static void
f_eraserows(int row, int n, int bg)
{
    logop('E', 3, row, n, bg, 0, 0, 0);
}

static void
f_copycols(int row, int src, int dst, int n)
{
    logop('M', 4, row, src, dst, n, 0, 0);
}

static void
f_erasecols(int row, int col, int n, int bg)
{
    logop('X', 4, row, col, n, bg, 0, 0);
}

static int
f_scroll(int top, int bottom, int n, int bg)
{
    logop('S', 4, top, bottom, n, bg, 0, 0);
    return scroll_ok;
}

static void
f_cursor(int on, int row, int col)
{
    logop('K', 3, on, row, col, 0, 0, 0);
}

static void
f_setcolor(int index, int r, int g, int b)
{
    logop('C', 4, index, r, g, b, 0, 0);
}

static void
f_bell()
{
    logop('B', 0, 0, 0, 0, 0, 0, 0);
}

static void
f_sync()
{
    logop('Y', 0, 0, 0, 0, 0, 0, 0);
}

static const struct itedisplay fake = {
    modes, 3, f_init, f_putc, f_copyrows, f_eraserows, f_copycols,
    f_erasecols, f_scroll, f_cursor, f_setcolor, f_bell, f_sync, 0,
};

static const unsigned char nobits[256 * 8];
static const struct itefont font = { 8, 8, 0x00, 0xff, nobits };

/* What the tty got: replies. */
static char input[64];
static int ninput;

static int
streq(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

static void
tclear()
{
    loglen = 0;
    tlog[0] = 0;
    ninput = 0;
    input[0] = 0;
}

static void
out(const char *s)
{
    while (*s)
        iteputc(makedev(ITE_MAJOR, 0), *s++);
}

/* Write s as one tty output, a single drawing pass. */
static void
twrite(const char *s)
{
    struct tty *tp = &itettys[0];

    while (*s)
        putc(*s++, &tp->t_outq);
    itestart(tp);
}

/* Check the log, and show it if it is wrong. */
static void
checklog(const char *what, const char *expect)
{
    if (! streq(tlog, expect)) {
        kputs("got ");
        kputs(tlog);
        kputs("\n");
    }
    check(what, streq(tlog, expect));
}

static void
step(const char *what, const char *s, const char *expect)
{
    tclear();
    twrite(s);
    checklog(what, expect);
}

int
main()
{
    struct tty *tp = &itettys[0];
    dev_t dev = makedev(ITE_MAJOR, 0);

    /* Not attached: no display, nothing drawn, no device. */
    out("lost");
    check("open unattached", iteopen(dev, 0, 0) == ENXIO);

    tclear();
    check("attach", ite_attach(&fake, 0, &font) == 0);
    checklog("attach log",
        "I0;C0,0,0,0;C1,10,0,0;C2,0,10,0;C3,10,5,0;C4,0,0,10;C5,10,0,10;"
        "C6,0,10,10;C7,10,10,10;C8,5,5,5;C9,15,5,5;C10,5,15,5;C11,15,15,5;"
        "C12,5,5,15;C13,15,5,15;C14,5,15,15;C15,15,15,15;E0,32,0;K1,0,0;Y;");

    check("open", iteopen(dev, 0, 0) == 0);
    check("winsize", tp->t_winsize.ws_row == 32 && tp->t_winsize.ws_col == 80 &&
        tp->t_winsize.ws_xpixel == 640 && tp->t_winsize.ws_ypixel == 256);

    step("text", "AB", "K0,0,0;P0,0,65,7,0,0;P0,1,66,7,0,0;K1,0,2;Y;");
    step("newline", "\r\n", "K0,0,2;K1,1,0;Y;");
    step("sgr", "\033[1;31;44mX\033[7mY\033[0mZ",
        "K0,1,0;P1,0,88,9,4,1;P1,1,89,4,9,1;P1,2,90,7,0,0;K1,1,3;Y;");
    step("underline", "\033[4mU\033[24m", "K0,1,3;P1,3,85,7,0,2;K1,1,4;Y;");
    step("erase line", "\033[2;3H\033[K", "K0,1,4;X1,2,78,0;K1,1,2;Y;");
    step("erase bce", "\033[44m\033[2K\033[m", "K0,1,2;E1,1,4;K1,1,2;Y;");
    step("erase screen", "\033[2J", "K0,1,2;E0,32,0;K1,1,2;Y;");
    step("scroll copy", "\033[2;5r\033[5;1H\n",
        "K0,1,2;S1,4,1,0;R2,1,3;E4,1,0;K1,4,0;Y;");
    step("scroll reset", "\033[r", "K0,4,0;K1,0,0;Y;");
    scroll_ok = 1;
    step("scroll fast", "\033[32;1H\n", "K0,0,0;S0,31,1,0;K1,31,0;Y;");
    step("reverse index", "\033[H\033M", "K0,31,0;S0,31,-1,0;K1,0,0;Y;");
    step("insert chars", "\033[2@", "K0,0,0;M0,0,2,78;X0,0,2,0;K1,0,0;Y;");
    step("delete chars", "\033[3P", "K0,0,0;M0,3,0,77;X0,77,3,0;K1,0,0;Y;");
    step("dec graphics", "\033(0lqk\033(B",
        "K0,0,0;P0,0,13,7,0,0;P0,1,18,7,0,0;P0,2,12,7,0,0;K1,0,3;Y;");
    step("latin1 c1", "\344\23332mG\2330m",
        "K0,0,3;P0,3,228,7,0,0;P0,4,71,2,0,0;K1,0,5;Y;");
    step("256 colour", "\033[38;5;196mR\033[38;2;0;0;128mB\033[m",
        "K0,0,5;P0,5,82,9,0,0;P0,6,66,4,0,0;K1,0,7;Y;");

    /* Replies go to the tty as typed input, in 7-bit and 8-bit form. */
    step("da", "\033[c", "K0,0,7;K1,0,7;Y;");
    check("da reply", streq(input, "\033[?1;2c"));
    step("cpr", "\033[6n", "K0,0,7;K1,0,7;Y;");
    check("cpr reply", streq(input, "\033[1;8R"));
    step("da 8-bit", "\033 G\033[c\033 F", "K0,0,7;K1,0,7;Y;");
    check("da 8-bit reply", streq(input, "\233?1;2c"));

    step("cursor hide", "\033[?25l", "K0,0,7;Y;");
    step("hidden text", "A", "P0,7,65,7,0,0;Y;");
    step("cursor show", "\033[?25h", "K1,0,8;Y;");
    step("bell", "\007", "K0,0,8;B;K1,0,8;Y;");
    step("alt screen refused", "\033[?1049h", "K0,0,8;K1,0,8;Y;");

    /* One plane: two colours, and the foreground never the background. */
    tclear();
    check("attach 1", ite_attach(&fake, 1, &font) == 0);
    checklog("attach 1 log", "I1;C0,0,0,0;C1,10,10,10;E0,25,0;K1,0,0;Y;");
    step("1-plane colours", "A\033[34;47mB\033[7mC\033[m",
        "K0,0,0;P0,0,65,1,0,0;P0,1,66,0,1,0;P0,2,67,1,0,0;K1,0,3;Y;");

    /* Output while drawing is drawn after it, in the same pass. */
    step("nested output", "!",
        "K0,0,3;P0,3,33,1,0,0;P0,4,120,1,0,0;K1,0,5;Y;");

    /* The largest terminal, 160x120, fits libvterm's arena. */
    tclear();
    check("attach big", ite_attach(&fake, 2, &font) == 0);
    check("big winsize", tp->t_winsize.ws_row == 120 && tp->t_winsize.ws_col == 160);
    step("big text", "\033[120;160Hz", "K0,0,0;P119,159,122,1,0,0;K1,119,159;Y;");

    /* The mode ioctls. */
    {
        struct itemodeinfo mi;

        bzero(&mi, sizeof(mi));
        check("gmode", iteioctl(dev, ITEIOCGMODE, (caddr_t) &mi, 0) == 0);
        check("gmode info", mi.im_index == 2 && streq(mi.im_name, "big-1") &&
            mi.im_width == 1280 && mi.im_height == 960 && mi.im_depth == 1 &&
            mi.im_font == 8 && mi.im_cols == 160 && mi.im_rows == 120);
        bzero(&mi, sizeof(mi));
        mi.im_index = 0;
        mi.im_font = 16;
        check("gmodes", iteioctl(dev, ITEIOCGMODES, (caddr_t) &mi, 0) == 0);
        check("gmodes info", streq(mi.im_name, "test-4") && mi.im_depth == 4 &&
            mi.im_font == 16 && mi.im_cols == 80 && mi.im_rows == 16);
        mi.im_index = 3;
        check("gmodes end", iteioctl(dev, ITEIOCGMODES, (caddr_t) &mi, 0) == EINVAL);

        /* A switch: a new terminal, its size, SIGWINCH to the group. */
        tp->t_pgrp = 42;
        tclear();
        bzero(&mi, sizeof(mi));
        mi.im_index = 0;
        mi.im_font = 16;
        check("smode", iteioctl(dev, ITEIOCSMODE, (caddr_t) &mi, 0) == 0);
        check("smode info", mi.im_index == 0 && mi.im_cols == 80 && mi.im_rows == 16);
        check("smode drawn", tlog[0] == 'I' && tlog[1] == '0' && tlog[2] == ';');
        check("smode winsize", tp->t_winsize.ws_row == 16 && tp->t_winsize.ws_col == 80 &&
            tp->t_winsize.ws_ypixel == 256);
        check("smode sigwinch", sigpgrp == 42 && signum == SIGWINCH);
        step("smode text", "[16;80Hz", "K0,0,0;P15,79,122,7,0,0;K1,15,79;Y;");

        /* The same size again: no signal; font 0 keeps the font. */
        signum = 0;
        mi.im_font = 0;
        check("smode same", iteioctl(dev, ITEIOCSMODE, (caddr_t) &mi, 0) == 0 &&
            mi.im_font == 16 && signum == 0);

        /* Refused: nothing drawn, the mode as it was. */
        tclear();
        mi.im_index = 3;
        check("smode bad mode", iteioctl(dev, ITEIOCSMODE, (caddr_t) &mi, 0) == EINVAL);
        mi.im_index = 1;
        mi.im_font = 12;
        check("smode bad font", iteioctl(dev, ITEIOCSMODE, (caddr_t) &mi, 0) == EINVAL);
        init_fail = 1;
        mi.im_font = 8;
        check("smode init fails", iteioctl(dev, ITEIOCSMODE, (caddr_t) &mi, 0) == EINVAL);
        init_fail = 0;
        checklog("refused log", "");
        bzero(&mi, sizeof(mi));
        check("refused mode", iteioctl(dev, ITEIOCGMODE, (caddr_t) &mi, 0) == 0 &&
            mi.im_index == 0 && mi.im_font == 16 && tp->t_winsize.ws_row == 16);
        check("other ioctl", iteioctl(dev, TIOCGETP, 0, 0) == ENOTTY);
    }

    report("itevterm");
    return 0;
}

/*
 * The tty layer, as far as ite.c uses it.
 */
void
ttyinput(int c, struct tty *tp)
{
    if (ninput < sizeof(input) - 1)
        input[ninput++] = c;
    input[ninput] = 0;
}

void
gsignal(int pgrp, int sig)
{
    sigpgrp = pgrp;
    signum = sig;
}

void ttychars(struct tty *tp) {}
int ttyopen(dev_t dev, struct tty *tp) { return 0; }
void ttyclose(struct tty *tp) {}
void ttywflush(struct tty *tp) {}
void ttyowake(struct tty *tp) {}
int ttread(struct tty *tp, struct uio *uio, int flag) { return 0; }
int ttwrite(struct tty *tp, struct uio *uio, int flag) { return 0; }
int ttyselect(struct tty *tp, int rw) { return 0; }
int ttioctl(struct tty *tp, u_int com, caddr_t data, int flag) { return -1; }
/* The keymap ioctls' itekbd.c, tested by itekbdmap. */
int itekbd_setmap(caddr_t uaddr) { return ENODEV; }
int itekbd_getmap(caddr_t uaddr) { return ENODEV; }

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
