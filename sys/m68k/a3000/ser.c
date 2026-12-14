/*
 * Paula serial port driver for the Amiga 3000, the serial tty major
 * (UART_MAJOR).  Based on sys/m68k/virt/gftty.c.
 *
 * Paula has a one-byte buffer each way and no FIFO.  The tty sends a
 * byte at a time from the transmit interrupt (level 1, TBE), as 2.11BSD's
 * dz.c does a buffer at a time; input comes from the receive interrupt
 * (level 5, RBF).  Both are enabled by the first open.  The console
 * (cnputc(), cngetc()) is polled, so that it works before interrupts and
 * in a panic; it may write between two tty bytes, which serxint() allows
 * for.  The speed is set from the tty's (serparam()); always 8 bits, no
 * parity, one stop bit, since Paula has no parity.  No modem lines.
 *
 * Copyright (c) 1986 Regents of the University of California.
 * All rights reserved.  The Berkeley software License Agreement
 * specifies the terms and conditions for redistribution.
 */
#include <sys/param.h>
#include <sys/conf.h>
#include <sys/user.h>
#include <sys/ioctl.h>
#include <sys/tty.h>
#include <sys/systm.h>
#include <sys/kconfig.h>
#include <machine/a3000/a3000.h>
#include <machine/a3000/ser.h>

struct tty serttys[NSER];

u_int seroverruns;              /* receive overruns, bytes lost */

/* The tty speeds Paula can do, bits per second; 0 for the others. */
static const u_int ser_bps[NSPEEDS] = {
    0, 0, 0, 150, 200, 300, 600, 1200,
    1800, 2400, 4800, 9600, 19200, 38400, 57600, 115200,
};

/*
 * The SERPER value for a tty speed, from the colour clock (five times
 * the E clock); 0 for a speed Paula cannot do.
 */
static u_int
ser_period(int speed)
{
    u_int bps, period;

    if (speed < 0 || speed >= NSPEEDS || ser_bps[speed] == 0)
        return 0;
    bps = ser_bps[speed];
    period = (eclock * 5 + bps / 2) / bps - 1;
    return (period > SERPER_MAX) ? 0 : period;
}

/*
 * Set the line's speed from the tty's.  Paula has one speed for both
 * directions.
 */
static void
serparam(struct tty *tp)
{
    u_int period = ser_period(tp->t_ospeed);

    if (period != 0)
        CUSTOM(SERPER) = period;
}

/*
 * Early setup, before the console is used: set the speed, keep the
 * interrupts off.
 */
void
serinit()
{
    CUSTOM(INTENA) = INT_TBE | INT_RBF;
    CUSTOM(SERPER) = SERPER_9600;
}

int
seropen(dev_t dev, int flag, int mode)
{
    register struct tty *tp;
    register int unit = minor(dev);

    if (unit >= NSER)
        return (ENXIO);

    tp = &serttys[unit];
    if (! tp->t_addr)
        return (ENXIO);

    tp->t_oproc = serstart;
    if ((tp->t_state & TS_ISOPEN) == 0) {
        if (tp->t_ispeed == 0) {
            tp->t_ispeed = B9600;
            tp->t_ospeed = B9600;
        }
        ttychars(tp);
        tp->t_state = TS_ISOPEN | TS_CARR_ON;
        tp->t_flags = ECHO | XTABS | CRMOD | CRTBS | CRTERA | CTLECH | CRTKIL;

        serparam(tp);

        /* Enable both interrupts; a stale TBE request is harmless. */
        CUSTOM(INTREQ) = INT_RBF;
        CUSTOM(INTENA) = SETCLR | INT_RBF | INT_TBE;
    }
    if ((tp->t_state & TS_XCLUDE) && u.u_uid != 0)
        return (EBUSY);

    return ttyopen(dev, tp);
}

/*ARGSUSED*/
int
serclose(dev_t dev, int flag, int mode)
{
    register struct tty *tp = &serttys[minor(dev)];

    if (! tp->t_addr)
        return ENODEV;

    ttywflush(tp);
    ttyclose(tp);
    return 0;
}

/*ARGSUSED*/
int
serread(dev_t dev, struct uio *uio, int flag)
{
    register struct tty *tp = &serttys[minor(dev)];

    if (! tp->t_addr)
        return ENODEV;

    return ttread(tp, uio, flag);
}

/*ARGSUSED*/
int
serwrite(dev_t dev, struct uio *uio, int flag)
{
    register struct tty *tp = &serttys[minor(dev)];

    if (! tp->t_addr)
        return ENODEV;

    return ttwrite(tp, uio, flag);
}

int
serselect(dev_t dev, int rw)
{
    register struct tty *tp = &serttys[minor(dev)];

    if (! tp->t_addr)
        return ENODEV;

    return ttyselect(tp, rw);
}

/*ARGSUSED*/
int
serioctl(dev_t dev, u_int cmd, caddr_t addr, int flag)
{
    register struct tty *tp = &serttys[minor(dev)];
    register struct sgttyb *sg;
    register int error;

    if (! tp->t_addr)
        return ENODEV;

    if (cmd == TIOCSETP || cmd == TIOCSETN) {
        sg = (struct sgttyb *) addr;
        if (sg->sg_ispeed != sg->sg_ospeed || ser_period(sg->sg_ospeed) == 0)
            return EINVAL;
    }
    error = ttioctl(tp, cmd, addr, flag);
    if (error < 0)
        return ENOTTY;
    if (cmd == TIOCSETP || cmd == TIOCSETN)
        serparam(tp);
    return error;
}

/*
 * Send a byte, waiting for the transmit buffer to empty.
 */
static void
ser_put(int c)
{
    while (! (CUSTOM(SERDATR) & SERDATR_TBE))
        continue;
    CUSTOM(SERDAT) = SERDAT_STOP | (c & 0xff);
}

/*
 * Start output: send the next byte and mark the line busy until the
 * transmit interrupt.  If the console's polled output holds the buffer,
 * send nothing: its byte raises TBE too, and serxint() starts again.
 */
void
serstart(register struct tty *tp)
{
    register int s;

    if (! tp->t_addr)
        return;

    s = spltty();
    if (tp->t_state & (TS_TIMEOUT | TS_BUSY | TS_TTSTOP)) {
        splx(s);
        return;
    }
    ttyowake(tp);
    if (tp->t_outq.c_cc > 0) {
        if (CUSTOM(SERDATR) & SERDATR_TBE)
            CUSTOM(SERDAT) = SERDAT_STOP | (getc(&tp->t_outq) & 0xff);
        tp->t_state |= TS_BUSY;
    }
    splx(s);
}

/*
 * Transmit interrupt: the buffer has moved to the shift register.  The
 * request is cleared before the buffer is looked at, so a byte the
 * console writes in between raises it again.
 */
void
serxint(int unit)
{
    register struct tty *tp = &serttys[unit];

    CUSTOM(INTREQ) = INT_TBE;
    if ((tp->t_state & TS_BUSY) && (CUSTOM(SERDATR) & SERDATR_TBE)) {
        tp->t_state &= ~TS_BUSY;
        ttstart(tp);
    }
}

/*
 * Console output, used by cnputc().  Works before the probe.  At
 * spltty, so that serxint() cannot fill the buffer between the wait
 * and the write.
 */
/*ARGSUSED*/
void
serputc(dev_t dev, char c)
{
    int s = spltty();

    ser_put(c);
    splx(s);
}

/*
 * Console input, used by cngetc(): wait for a byte and read it.
 */
/*ARGSUSED*/
char
sergetc(dev_t dev)
{
    u_short d;

    while (! ((d = CUSTOM(SERDATR)) & SERDATR_RBF))
        continue;
    CUSTOM(INTREQ) = INT_RBF;
    return d & 0xff;
}

/*
 * Receive interrupt: pass the byte to the tty.  Paula holds one byte;
 * clearing RBF frees the buffer for the next.
 */
void
serintr(int unit)
{
    register struct tty *tp = &serttys[unit];
    u_short d;

    d = CUSTOM(SERDATR);
    CUSTOM(INTREQ) = INT_RBF;
    if (d & SERDATR_OVRUN)
        seroverruns++;
    if (d & SERDATR_RBF)
        ttyinput(d & 0xff, tp);
}

/*
 * Test to see if device is present.
 * Return true if found and initialized ok.
 */
static int
serprobe(void *arg)
{
    struct conf_device *config = arg;
    int unit = config->dev_unit;

    if (unit < 0 || unit >= NSER)
        return 0;

    printf("ser%d: at %08x", unit, CUSTOM_BASE + SERDAT);
    if (CONS_MAJOR == UART_MAJOR && CONS_MINOR == unit)
        printf(", console");
    printf("\n");

    serttys[unit].t_addr = (caddr_t) (CUSTOM_BASE + SERDAT);
    return 1;
}

struct driver serdriver = {
    "ser", serprobe,
};
