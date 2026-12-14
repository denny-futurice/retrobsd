/*
 * Paula serial port driver for the Amiga 3000, the serial tty major
 * (UART_MAJOR).  Based on sys/m68k/virt/gftty.c.
 *
 * For the bring-up (M9): output is polled, a byte at a time as soon as
 * it is queued, so the console works before interrupts and in a panic.
 * Input comes from the receive interrupt (level 5, RBF), enabled by the
 * first open; before that the console reads it by polling, with
 * sergetc().  9600 baud, 8 bits, no parity, one stop bit.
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

        /* Enable the receive interrupt, as gftty.c does on open. */
        CUSTOM(INTREQ) = INT_RBF;
        CUSTOM(INTENA) = SETCLR | INT_RBF;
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
    register int error;

    if (! tp->t_addr)
        return ENODEV;

    error = ttioctl(tp, cmd, addr, flag);
    if (error < 0)
        error = ENOTTY;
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
 * Start output: drain the whole output queue by polling, so the tty is
 * never left busy.  The transmit interrupt replaces this later.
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
    while (tp->t_outq.c_cc > 0)
        ser_put(getc(&tp->t_outq));
    ttyowake(tp);
    splx(s);
}

/*
 * Console output, used by cnputc().  Works before the probe.
 */
/*ARGSUSED*/
void
serputc(dev_t dev, char c)
{
    ser_put(c);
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
