/*
 * itekbdrep: key repeat in itekbd.c (D89), with timeout() stubbed.  A
 * key held repeats after half a second, then 30 times a second; its
 * release, or another key, stops it; modifiers do not; dead keys and
 * keys for a closed tty do not repeat.
 */
#include <sys/param.h>
#include <sys/conf.h>
#include <sys/tty.h>
#include <sys/systm.h>
#include <sys/kernel.h>
#include "kbdstub.h"

/* The clock: run the callout timeout() keeps. */
static void
tick()
{
    void (*f)(caddr_t) = callfun;

    if (f) {
        callfun = 0;
        ncallouts--;
        f(0);
    }
}

int
main()
{
    struct tty *tp = &itettys[0];
    dev_t dev = makedev(ITE_MAJOR, 0);

    check("attach", ite_attach(&kbd_display, 0, &kbd_font) == 0);
    check("open", iteopen(dev, 0, 0) == 0);

    tclear();
    itekbd_key(0x20, 0);
    check("delay", callfun != 0 && calltime == hz / 2);
    tick();
    check("rate", callfun != 0 && calltime == hz / 30);
    tick();
    tick();
    checkin("repeat", "aaaa");
    itekbd_key(0x20, 1);
    check("release stops", callfun == 0);

    /* Another key takes over; a modifier, or its release, does not. */
    tclear();
    itekbd_key(0x20, 0);
    itekbd_key(0x35, 0);
    check("one callout", ncallouts == 1);
    tick();
    itekbd_key(0x60, 0);
    tick();
    itekbd_key(0x20, 1);
    tick();
    itekbd_key(0x60, 1);
    itekbd_key(0x35, 1);
    check("next key stops", callfun == 0);
    checkin("next key", "abbBB");

    /* Cursor keys repeat, dead keys do not. */
    tclear();
    itekbd_key(0x4c, 0);
    tick();
    itekbd_key(0x4c, 1);
    checkin("cursor", "\033[A\033[A");
    itekbd_key(0x64, 0);
    itekbd_key(0x23, 0);
    check("dead", callfun == 0);
    itekbd_key(0x23, 1);
    itekbd_key(0x64, 1);
    tap(0x40);

    /* Without the tty open, no repeat. */
    tp->t_state &= ~TS_ISOPEN;
    untimeouts = 0;
    itekbd_key(0x20, 0);
    check("closed", callfun == 0);
    itekbd_key(0x20, 1);
    check("closed release", untimeouts == 0);

    report("itekbdrep");
    return 0;
}
