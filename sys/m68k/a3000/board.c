/*
 * Board code for the Amiga 3000 (D72, D73): interrupt masking and
 * dispatch through Paula, memory size, udelay(), halt and reset.
 *
 * A skeleton for the bring-up (M9): no source has a handler yet except
 * the serial receive interrupt.  The memory size comes from loadbsd.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/kconfig.h>
#include <machine/frame.h>
#include <machine/board.h>
#include <machine/a3000/a3000.h>
#ifdef SER_ENABLED
#   include <sys/tty.h>
#   include <machine/a3000/ser.h>
#endif

/*
 * The registers loadbsd started the kernel with, saved by startup.S:
 * d0-d7 then a0-a7.  d0 is the size of the fast RAM segment, a0 its
 * start (D75).
 */
extern u_int bootregs[16];
#define BOOT_FASTSIZE   0

/* Paula's sources at each CPU level, 1 to 6. */
static const u_short level_sources[7] = {
    0, INT_LEVEL1, INT_LEVEL2, INT_LEVEL3, INT_LEVEL4, INT_LEVEL5, INT_LEVEL6,
};

void
board_startup()
{
    /*
     * Take the machine from whatever the firmware left: every interrupt
     * source and DMA channel off, pending requests cleared, the CIA
     * interrupts disabled and their pending flags read away.  Then the
     * master enable, so that a driver need only enable its source.
     */
    CUSTOM(INTENA) = INT_INTEN | INT_ALL;
    CUSTOM(DMACON) = DMA_ALL;
    CIA(CIAA_BASE, CIA_ICR) = CIA_ICR_ALL;
    CIA(CIAB_BASE, CIA_ICR) = CIA_ICR_ALL;
    (void) CIA(CIAA_BASE, CIA_ICR);
    (void) CIA(CIAB_BASE, CIA_ICR);
    CUSTOM(INTREQ) = INT_ALL;
    CUSTOM(INTENA) = SETCLR | INT_INTEN;

    /* An access to nothing gives a bus error, for badaddr(). */
    GARY_TOENB = GARY_TOENB_BERR;

    /*
     * The fast RAM segment loadbsd put the kernel at the start of; without
     * a size from it, up to the top of the motherboard RAM.
     */
    if (physmem == 0)
        physmem = bootregs[BOOT_FASTSIZE];
    if (physmem == 0)
        physmem = A3000_FASTRAM_END - KERNEL_DATA_START;

    /*
     * Early setup for console devices.
     */
#if defined(SER_ENABLED) && CONS_MAJOR == UART_MAJOR
    serinit();
#endif
}

void
board_identify()
{
    printf("cpu: MC68030, Amiga 3000, %u kbytes of RAM at %08x\n",
        physmem >> 10, KERNEL_DATA_START);

    /* Chip RAM is at 0. */
    if (badaddr((void *) GARY_NOTHING, 4) && ! badaddr((void *) 0, 4))
        printf("gary: bus error on timeout\n");
    else
        printf("gary: no bus error on timeout\n");
}

/*
 * Levels 1 to 6 are Paula's: run the handler of every source of the
 * level that is both enabled and requested.  A source without a handler
 * is disabled, so that it cannot interrupt again.  Level 7 is NMI.
 */
void
board_intr(struct trapframe *tf, int level)
{
    u_short pending;

    if (level > 6) {
        printf("*** stray interrupt, level %d\n", level);
        return;
    }
    pending = CUSTOM(INTREQR) & CUSTOM(INTENAR) & level_sources[level];
#ifdef SER_ENABLED
    if (pending & INT_RBF) {
        serintr(0);
        pending &= ~INT_RBF;
    }
#endif
    if (pending) {
        printf("*** stray interrupt, level %d, INTREQ %04x\n", level, pending);
        CUSTOM(INTENA) = pending;
        CUSTOM(INTREQ) = pending;
    }
}

/*
 * Microsecond delay routine.
 *
 * A busy loop until the clock task gives a timer to wait on: about
 * right for a 25 MHz 68030 running from its instruction cache, longer
 * with the cache off.
 */
#define LOOPS_PER_USEC  4

void
udelay(u_int usec)
{
    u_int n;

    while (usec > 0) {
        n = (usec > 1000000) ? 1000000 : usec;
        usec -= n;
        n *= LOOPS_PER_USEC;
        while (n-- > 0)
            __asm__ volatile ("");
    }
}

/*
 * Stop the CPU with interrupts masked.
 */
void
board_halt()
{
    for (;;)
        __asm__ volatile ("stop #0x2700");
}

/*
 * Restart the machine through the ROM, as exec's ColdReboot() does:
 * RESET puts the ROM back at 0 (the CIA-A overlay bit resets), and
 * the jump to 2 then runs the ROM's start code.  Both instructions are
 * fetched in one longword, before the reset takes the RAM away.
 */
void
board_reset()
{
    __asm__ volatile (
        "       movea.l #2, %%a0\n"
        "       .balign 4, 0x4e71\n"    /* nop */
        "       reset\n"
        "       jmp     (%%a0)\n"
        : : : "a0", "memory");
    for (;;)
        __asm__ volatile ("stop #0x2700");
}
