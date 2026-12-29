/*
 * uae-kbdreset: the reset warning in the keyboard driver's protocol part
 * (sys/m68k/amiga/amikbd.c, D96) on WinUAE's keyboard with resetwarning
 * on.  run.sh holds Ctrl-Amiga-Amiga through WinUAE's GDB stub, and the
 * keyboard sends code 0x78 twice (Amiga Hardware Reference Manual,
 * appendix G, node0178).  The first must be acknowledged as any code,
 * or WinUAE sends no second; the second must give the one reset warning
 * event and keep KDAT low (CIA-A serial port as output), and WinUAE must
 * not reset while it is held, here 2 seconds; when amikbd_release() lets
 * go, WinUAE resets.  A mark in chip RAM, which a keyboard reset keeps,
 * tells the test started again after the reset from the first start.
 */
#include "uae.h"
#include "../../../../sys/m68k/amiga/custom.h"
#include "../../../../sys/m68k/amiga/amikbd.h"

#define ECLOCK  709379
#define WAIT_MS 20000
#define HOLD_MS 2000
#define MARK    0x6b627273UL    /* "kbrs" */

/* Out of the test's .data, .bss and stack, at 0x100000 up. */
#define mark    ((volatile unsigned long *)0x80000)

/* CIA-B timer B, one-shot, as the kernel's udelay(). */
void udelay(unsigned int usec)
{
    unsigned int count = (usec * (ECLOCK / 1000) + 999) / 1000;

    CIA(CIAB_BASE, CIA_CRB) &= CIA_CR_KEEP;
    CIA(CIAB_BASE, CIA_TBLO) = count;
    CIA(CIAB_BASE, CIA_TBHI) = count >> 8;
    CIA(CIAB_BASE, CIA_CRB) = (CIA(CIAB_BASE, CIA_CRB) & CIA_CR_KEEP) |
        CIA_CR_LOAD | CIA_CR_RUNMODE | CIA_CR_START;
    while (CIA(CIAB_BASE, CIA_CRB) & CIA_CR_START)
        ;
}

static void delay_ms(int ms)
{
    while (ms-- > 0)
        udelay(1000);
}

void start(void)
{
    int ms, c = 0, n = 0, nwarn = 0, e = AMIKBD_NONE;

    if (mark[0] == MARK && mark[1] == ~MARK) {
        mark[0] = mark[1] = 0;
        result = "uae-kbdreset ok";
        return;
    }
    mark[0] = mark[1] = 0;
    CIA(CIAA_BASE, CIA_ICR) = CIA_ICR_ALL;
    amikbd_init();
    for (ms = 0; ms < WAIT_MS && e != AMIKBD_RESETWARN; ms++) {
        if (!(CIA(CIAA_BASE, CIA_ICR) & CIA_ICR_SP)) {
            udelay(1000);
            continue;
        }
        c = amikbd_rx();
        n++;
        nwarn = c == AMIKBD_RESET ? nwarn + 1 : 0;
        e = amikbd_event(c);
        if (c == AMIKBD_RESET && nwarn == 1 && (e != AMIKBD_NONE || amikbd_held)) {
            fail("uae-kbdreset", "first 0x78 not a plain code", e & 0xffffff);
            return;
        }
    }
    if (e != AMIKBD_RESETWARN) {
        fail("uae-kbdreset", "no reset warning", (unsigned long)n << 8 | c);
        return;
    }
    if (nwarn != 2) {
        fail("uae-kbdreset", "0x78 codes in a row", nwarn);
        return;
    }
    if (!amikbd_held || !(CIA(CIAA_BASE, CIA_CRA) & CIA_CRA_SPMODE)) {
        fail("uae-kbdreset", "KDAT not held", CIA(CIAA_BASE, CIA_CRA));
        return;
    }
    /* A reset while held starts the test with no mark: no reset warning. */
    delay_ms(HOLD_MS);
    mark[0] = MARK;
    mark[1] = ~MARK;
    amikbd_release();
    delay_ms(1000);
    mark[0] = mark[1] = 0;
    fail("uae-kbdreset", "no reset after release", CIA(CIAA_BASE, CIA_CRA));
}
