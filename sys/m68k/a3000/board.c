/*
 * Board code for the Amiga 3000 (D72, D73): interrupt masking and
 * dispatch through Paula, memory size, udelay(), halt and reset.
 *
 * The sources with a handler are the serial transmit and receive
 * interrupts, the clock (CIA-B timer A), the SCSI (PORTS) and the
 * display's vertical blank.  The memory sizes and the E clock come from
 * loadbsd.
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
#ifdef AHSC_ENABLED
#   include <machine/a3000/ahsc.h>
#endif
#ifdef AMIFB_ENABLED
#   include <machine/amiga/chipmem.h>
#   include <machine/amiga/amifb.h>
#endif
#ifdef ITE_ENABLED
#   include <machine/cons/itedisp.h>
int itecninit(const struct itedisplay *disp, int mode);
#endif
#ifdef AMIKBD_ENABLED
#   include <machine/amiga/amikbd.h>
#endif

/*
 * The registers loadbsd started the kernel with, saved by startup.S:
 * d0-d7 then a0-a7.  d0 is the size of the fast RAM segment, a0 its
 * start, d1 the size of the chip RAM, d4 the E clock frequency, d7
 * loadbsd's flags (D75; NetBSD amiga/amiga/locore.s and
 * amiga/stand/loadbsd/startit.s).
 */
extern u_int bootregs[16];
#define BOOT_FASTSIZE   0
#define BOOT_CHIPSIZE   1
#define BOOT_ECLOCK     4
#define BOOT_HOWTO      7

/* loadbsd -v, NetBSD's AB_VERBOSE (sys/reboot.h): messages on serial too. */
#define BOOT_VERBOSE    0x20000

/* An A3000 has 1 or 2 MB of chip RAM, an ECS Agnus reaches 2 MB. */
#define CHIPMEM_MIN     0x40000
#define CHIPMEM_MAX     0x200000
#define CHIPMEM_DEFAULT 0x100000

u_int eclock = ECLOCK_PAL;      /* E clock frequency, Hz */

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

    /* For udelay() and the clock; a value far from PAL or NTSC is not one. */
    eclock = bootregs[BOOT_ECLOCK];
    if (eclock < 500000 || eclock > 1000000)
        eclock = ECLOCK_PAL;

#ifdef AMIFB_ENABLED
    {
        u_int chipsize = bootregs[BOOT_CHIPSIZE];

        if (chipsize < CHIPMEM_MIN || chipsize > CHIPMEM_MAX)
            chipsize = CHIPMEM_DEFAULT;
        chipmem_init(chipsize);
    }
#endif

    /*
     * Early setup for console devices.  The screen shows the console
     * output even while the serial port is the console (D88); while the
     * screen is the console, loadbsd -v copies it to the serial port
     * (D92).
     */
#if defined(SER_ENABLED) && CONS_MAJOR == UART_MAJOR
    serinit();
#elif defined(SER_ENABLED)
    if (bootregs[BOOT_HOWTO] & BOOT_VERBOSE) {
        serinit();
        cons_uartcopy = 1;
    }
#endif
#if defined(ITE_ENABLED) && defined(AMIFB_ENABLED)
    itecninit(&amifb_display, amifb_mode(ITE_LACE, ITE_DEPTH));
#endif
#if defined(ITE_ENABLED) && defined(AMIKBD_ENABLED)
    amikbd_cninit();
#endif
}

/*
 * The fast RAM the kernel runs from, sized by board_startup().  Other
 * blocks come from loadbsd in M18 (D70).
 */
int
board_ramblocks(struct ramblock *rb, int n)
{
    if (n > 0) {
        rb[0].rb_start = KERNEL_DATA_START;
        rb[0].rb_size = physmem;
    }
    return 1;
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
 *
 * EXTER (level 6) is CIA-B: its ICR is read once, since the read clears
 * every pending flag, and Paula's request is cleared after it, once the
 * CIA has released the interrupt line.  Timer A (the clock) is the only
 * CIA-B source enabled; the read also shows the flags of disabled
 * sources, such as timer B from udelay(), which are ignored.
 */
void
board_intr(struct trapframe *tf, int level)
{
    u_short pending;
    u_char icr;

    if (level > 6) {
        printf("*** stray interrupt, level %d\n", level);
        return;
    }
    pending = CUSTOM(INTREQR) & CUSTOM(INTENAR) & level_sources[level];
    if (pending & INT_EXTER) {
        icr = CIA(CIAB_BASE, CIA_ICR) & CIA_ICR_ALL;
        CUSTOM(INTREQ) = INT_EXTER;
        pending &= ~INT_EXTER;
        if (icr & CIA_ICR_TA)
            clockintr(tf);
    }
#ifdef SER_ENABLED
    if (pending & INT_RBF) {
        serintr(0);
        pending &= ~INT_RBF;
    }
    if (pending & INT_TBE) {
        serxint(0);
        pending &= ~INT_TBE;
    }
#endif
#ifdef AMIFB_ENABLED
    /* VERTB (level 3): the interlaced display's copper lists. */
    if (pending & INT_VERTB) {
        CUSTOM(INTREQ) = INT_VERTB;
        amifb_vbl();
        pending &= ~INT_VERTB;
    }
#endif
#if defined(AMIKBD_ENABLED) || defined(AHSC_ENABLED)
    /*
     * PORTS (level 2) is INT2: CIA-A, whose only source enabled is the
     * keyboard's serial port, and the SDMAC.  The ICR is read once, as
     * for CIA-B.  The request is cleared after the handlers, once both
     * have let go of the line; it also stays set from the SCSI commands
     * polled, and the keys taken by cngetc(), with the CPU at a higher
     * level.
     */
    if (pending & INT_PORTS) {
#ifdef AMIKBD_ENABLED
        icr = CIA(CIAA_BASE, CIA_ICR);
        if (icr & CIA_ICR_SP)
            amikbdintr();
#endif
#ifdef AHSC_ENABLED
        ahscintr();
#endif
        CUSTOM(INTREQ) = INT_PORTS;
        pending &= ~INT_PORTS;
    }
#endif
    if (pending) {
        printf("*** stray interrupt, level %d, INTREQ %04x\n", level, pending);
        CUSTOM(INTENA) = pending;
        CUSTOM(INTREQ) = pending;
    }
}

/*
 * Microsecond delay routine: CIA-B timer B in one-shot mode, polled
 * through its START bit (reading the ICR would clear the clock's
 * timer A flag).  At most 4 ms per run of the timer, which keeps
 * usec * eclock below 2^32.  Rounded up, so never short; each run also
 * costs a few E clock register accesses.
 */
#define UDELAY_STEP     4000

void
udelay(u_int usec)
{
    u_int n, count;

    while (usec > 0) {
        n = (usec > UDELAY_STEP) ? UDELAY_STEP : usec;
        usec -= n;
        count = (n * eclock + 999999) / 1000000;
        if (count == 0)
            continue;
        CIA(CIAB_BASE, CIA_CRB) &= CIA_CR_KEEP;
        CIA(CIAB_BASE, CIA_TBLO) = count;
        CIA(CIAB_BASE, CIA_TBHI) = count >> 8;
        CIA(CIAB_BASE, CIA_CRB) = (CIA(CIAB_BASE, CIA_CRB) & CIA_CR_KEEP) |
            CIA_CR_LOAD | CIA_CR_RUNMODE | CIA_CR_START;
        while (CIA(CIAB_BASE, CIA_CRB) & CIA_CR_START)
            continue;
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
