/*
 * Console driver: forwards to the device CONS_MAJOR/CONS_MINOR.
 * Copied from sys/pic32/cons.c.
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
#include <machine/board.h>
#ifdef ITE_ENABLED
#   include <machine/cons/ite.h>
#endif

struct tty cnttys [1];

int cons_uartcopy;

/*
 * The character device that dev reaches: the console device for
 * /dev/console, dev itself otherwise.
 */
dev_t cndev(dev_t dev)
{
    if (cdevsw[major(dev)].d_open == cnopen)
        return makedev(CONS_MAJOR, CONS_MINOR);
    return dev;
}

int cnopen(dev_t cn, int flag, int mode)
{
    dev_t dev = makedev(CONS_MAJOR, CONS_MINOR);

    return cdevsw[CONS_MAJOR].d_open(dev, flag, mode);
}

int cnclose (dev_t cn, int flag, int mode)
{
    dev_t dev = makedev(CONS_MAJOR, CONS_MINOR);

    return cdevsw[CONS_MAJOR].d_close(dev, flag, mode);
}

int cnread(dev_t cn, struct uio *uio, int flag)
{
    dev_t dev = makedev(CONS_MAJOR, CONS_MINOR);

    return cdevsw[CONS_MAJOR].d_read(dev, uio, flag);
}

int cnwrite(dev_t cn, struct uio *uio, int flag)
{
    dev_t dev = makedev(CONS_MAJOR, CONS_MINOR);

    return cdevsw[CONS_MAJOR].d_write(dev, uio, flag);
}

int cnselect(dev_t cn, int rw)
{
    dev_t dev = makedev(CONS_MAJOR, CONS_MINOR);

    return cdevsw[CONS_MAJOR].d_select(dev, rw);
}

int cnioctl(dev_t cn, u_int cmd, caddr_t addr, int flag)
{
    dev_t dev = makedev(CONS_MAJOR, CONS_MINOR);

    return cdevsw[CONS_MAJOR].d_ioctl(dev, cmd, addr, flag);
}

/*
 * Put a symbol on console terminal.
 */
void cnputc(char c)
{
    if (cdevsw[CONS_MAJOR].r_write) {
        dev_t dev = makedev(CONS_MAJOR, CONS_MINOR);

        cdevsw[CONS_MAJOR].r_write(dev, c);
    } else {
        putc(c, &cdevsw[CONS_MAJOR].d_ttys[CONS_MINOR].t_outq);
        ttstart(&cdevsw[CONS_MAJOR].d_ttys[CONS_MINOR]);
        ttyflush(&cdevsw[CONS_MAJOR].d_ttys[CONS_MINOR],0);
    }
#if defined(ITE_ENABLED) && CONS_MAJOR != ITE_MAJOR
    /* The screen shows the console output too (E2). */
    iteputc(makedev(ITE_MAJOR, 0), c);
#endif
#if CONS_MAJOR != UART_MAJOR
    if (cons_uartcopy && cdevsw[UART_MAJOR].r_write)
        cdevsw[UART_MAJOR].r_write(makedev(UART_MAJOR, 0), c);
#endif
    if(c=='\n')
        cnputc('\r');
}

/*
 * Receive a symbol from console terminal.
 */
int cngetc()
{
    if (cdevsw[CONS_MAJOR].r_read) {
        dev_t dev = makedev(CONS_MAJOR, CONS_MINOR);

        return cdevsw[CONS_MAJOR].r_read(dev);
    } else {
        return getc(&cdevsw[CONS_MAJOR].d_ttys[CONS_MINOR].t_rawq);
    }
}
