/*
 * Clock for the Amiga 3000: CIA-B timer A in continuous mode is the hz
 * tick, through Paula's EXTER at level 6 (board_intr()), as in NetBSD's
 * amiga/dev/clock.c.  The time of day is in rtc.c.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/kernel.h>
#include <sys/user.h>
#include <sys/proc.h>
#include <machine/frame.h>
#include <machine/board.h>
#include <machine/a3000/a3000.h>

u_int clock_late_max;                   /* us, machdep.clock_late_max */
static volatile u_int ticks;            /* since clkstart(), for sc_msec() */
static u_int latch;                     /* timer A count after the underflow */

/*
 * Setup CIA-B timer A for `hz' timer interrupts per second.  The period
 * is rounded to the nearest E clock count: 3547 on PAL, 0.003% slow.
 */
void
clkstart()
{
    int s = splhigh();
    u_int period = (eclock + HZ / 2) / HZ;

    latch = period - 1;
    CIA(CIAB_BASE, CIA_CRA) &= CIA_CR_KEEP;
    CIA(CIAB_BASE, CIA_ICR) = CIA_ICR_TA;
    CIA(CIAB_BASE, CIA_TALO) = latch;
    CIA(CIAB_BASE, CIA_TAHI) = latch >> 8;
    CIA(CIAB_BASE, CIA_CRA) = (CIA(CIAB_BASE, CIA_CRA) & CIA_CR_KEEP) |
        CIA_CR_LOAD | CIA_CR_START;
    CIA(CIAB_BASE, CIA_ICR) = CIA_ICR_SETCLR | CIA_ICR_TA;
    CUSTOM(INTENA) = SETCLR | INT_EXTER;
    splx(s);
    printf("clock: CIA-B timer A, %d Hz from %u Hz E clock\n", HZ, eclock);
}

/*
 * The tick, from board_intr() at level 6, which has read and cleared
 * the CIA-B interrupt.  The timer reloads itself, so ticks do not drift.
 * The count since the reload is how late the tick is taken: the longest
 * is kept in clock_late_max (D100), but not for the first tick, held
 * off while main() boots at IPL 7.  It is only exact below one period:
 * a tick masked for longer reads modulo the period.  The high byte is
 * read again, in case the low byte wrapped in between.
 */
void
clockintr(struct trapframe *tf)
{
    u_int hi, lo, late;

    do {
        hi = CIA(CIAB_BASE, CIA_TAHI);
        lo = CIA(CIAB_BASE, CIA_TALO);
    } while (hi != CIA(CIAB_BASE, CIA_TAHI));
    late = (latch - (hi << 8 | lo)) * 1000 / (eclock / 1000);
    if (ticks != 0 && late > clock_late_max)
        clock_late_max = late;
    ticks++;
    hardclock((caddr_t) tf->tf_pc, tf->tf_sr);
}

/*
 * msec system call: milliseconds since the clock started, at tick
 * resolution.  Wraps after 2^32 ms, about 49.7 days.
 */
void
sc_msec()
{
    u.u_rval = ticks * (1000 / HZ);
}
