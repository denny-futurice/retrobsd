/*
 * Board code for the QEMU m68k "virt" machine (D72): bootinfo, the
 * Goldfish PICs, udelay() and virt-ctrl.  Moved from sys/m68k/machdep.c
 * and trap.c.
 *
 * Copyright (c) 1986 Regents of the University of California.
 * All rights reserved.  The Berkeley software License Agreement
 * specifies the terms and conditions for redistribution.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/kconfig.h>
#include <machine/frame.h>
#include <machine/board.h>
#include <machine/virt/virt.h>
#ifdef GFTTY_ENABLED
#   include <sys/tty.h>
#   include <machine/virt/gftty.h>
#endif
#ifdef VD_ENABLED
#   include <machine/virt/vd.h>
#endif

/* CPU and FPU type bits from the bootinfo records, 0 if absent. */
static unsigned bi_cputype, bi_fputype;

/*
 * Walk the bootinfo records QEMU left after the kernel image.
 * This must run before anything uses the memory past _end.
 * Only the first memory chunk counts: virt has one.
 */
static void
read_bootinfo()
{
    extern char _end[];
    struct bi_record *rec;

    rec = (struct bi_record*) (((unsigned) _end + 1) & ~1);
    while (rec->bi_tag != BI_LAST) {
        switch (rec->bi_tag) {
        case BI_CPUTYPE:
            bi_cputype = rec->bi_data[0];
            break;
        case BI_FPUTYPE:
            bi_fputype = rec->bi_data[0];
            break;
        case BI_MEMCHUNK:
            if (physmem == 0)
                physmem = rec->bi_data[1];
            break;
        }
        if (rec->bi_size < sizeof(*rec))
            break;
        rec = (struct bi_record*) ((char*) rec + rec->bi_size);
    }
}

void
board_startup()
{
    int level;

    /* Mask every interrupt source; drivers enable their own. */
    for (level = 1; level <= 6; level++)
        VIRT_REG(GF_PIC_ADDR(level, GF_PIC_DISABLE_ALL)) = 0;

    read_bootinfo();
    if (physmem == 0)
        physmem = USER_DATA_END - KERNEL_DATA_START;

    /*
     * Early setup for console devices.
     */
#if defined(GFTTY_ENABLED) && CONS_MAJOR == UART_MAJOR
    gfttyinit();
#endif
}

/*
 * The RAM from 0, sized by board_startup() from bootinfo's first memory
 * chunk.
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
    printf("cpu: MC68030 (bootinfo cpu %x fpu %x), %u kbytes of RAM\n",
        bi_cputype, bi_fputype, physmem >> 10);
}

/*
 * Levels 1 to 6 come from the Goldfish PICs: run the handler of every
 * pending source.  A source without a handler is disabled, so that it
 * cannot interrupt again.  Level 7 has no PIC.
 */
void
board_intr(struct trapframe *tf, int level)
{
    u_int pending;
    int src;

    if (level > 6) {
        printf("*** stray interrupt, level %d\n", level);
        return;
    }
    pending = VIRT_REG(GF_PIC_ADDR(level, GF_PIC_IRQ_PENDING));
    for (src = 1; pending; src++, pending >>= 1) {
        if (! (pending & 1))
            continue;
        if (level == VIRT_RTC_TICK_LEVEL && src == VIRT_RTC_TICK_SRC) {
            clockintr(tf);
            continue;
        }
#ifdef GFTTY_ENABLED
        if (level == VIRT_GF_TTY_LEVEL && src == VIRT_GF_TTY_SRC) {
            gfttyintr(0);
            continue;
        }
#endif
#ifdef VD_ENABLED
        if (vdintr(level, src))
            continue;
#endif
        printf("*** stray interrupt, level %d, source %d\n", level, src);
        VIRT_REG(GF_PIC_ADDR(level, GF_PIC_DISABLE)) = GF_PIC_BIT(src);
    }
}

/*
 * Microsecond delay routine.
 *
 * Busy-waits on the Goldfish RTC 1, which counts nanoseconds.  Only the
 * low word is used: the signed difference is valid for waits under 2 s,
 * so longer delays are done in one-second steps.
 */
void
udelay(u_int usec)
{
    volatile unsigned *rtc_low = &VIRT_REG(VIRT_RTC_TICK + GF_RTC_TIME_LOW);
    unsigned final, chunk;

    while (usec > 0) {
        chunk = (usec > 1000000) ? 1000000 : usec;
        usec -= chunk;
        final = *rtc_low + chunk * 1000;

        /* This comparison is valid only when using a signed type. */
        while ((int) (*rtc_low - final) < 0)
            continue;
    }
}

static void
virt_ctrl(unsigned cmd)
{
    VIRT_REG(VIRT_CTRL_BASE + VIRT_CTRL_CMD) = cmd;
}

/*
 * Restart the machine; QEMU reloads the kernel.
 */
void
board_reset()
{
    virt_ctrl(VIRT_CTRL_CMD_RESET);
    for (;;)
        __asm__ volatile ("stop #0x2700");
}

/*
 * Stop QEMU.  It exits asynchronously, so wait for it.
 */
void
board_halt()
{
    virt_ctrl(VIRT_CTRL_CMD_HALT);
    for (;;)
        __asm__ volatile ("stop #0x2700");
}
