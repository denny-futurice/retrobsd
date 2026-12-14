/*
 * Clock for the Amiga 3000.  A stub for the board skeleton (M9): there
 * is no tick yet, so nothing that sleeps with a timeout wakes up.  The
 * "early polled console and clock" task replaces it with a CIA timer
 * through Paula's level 6 (or 2) interrupt.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/kernel.h>
#include <sys/user.h>
#include <sys/proc.h>
#include <machine/frame.h>

static volatile u_int ticks;            /* since clkstart(), for sc_msec() */

void
clkstart()
{
    printf("clock: no tick yet on the A3000\n");
}

/*
 * The tick, from board_intr() once a timer is set up.
 */
void
clockintr(struct trapframe *tf)
{
    ticks++;
    hardclock((caddr_t) tf->tf_pc, tf->tf_sr);
}

/*
 * msec system call: milliseconds since the clock started, at tick
 * resolution.
 */
void
sc_msec()
{
    u.u_rval = ticks * (1000 / HZ);
}

/*
 * Set the time of day.  No RTC driver yet: take the root filesystem time.
 */
void
inittodr(time_t base)
{
    time.tv_sec = base;
    time.tv_usec = 0;
    lbolt = 0;
}
