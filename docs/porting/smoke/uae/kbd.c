/*
 * uae-kbd: the keyboard driver's protocol part (sys/m68k/amiga/amikbd.c,
 * D89) on WinUAE's keyboard, polled.  run.sh types through WinUAE's GDB
 * stub (monitor input sequence): a, Shift-b, Caps Lock and Del.  The
 * stub sends Caps Lock's code with the up flag on release, where the
 * keyboard sends one code a press, the up flag set as the LED goes off.
 * WinUAE sends the next code only after the handshake, so more than one
 * code proves it; the codes come decoded (inverted, rotated) as the
 * events expected, the power-up stream and the rest not counted.
 */
#include "uae.h"
#include "../../../../sys/m68k/amiga/custom.h"
#include "../../../../sys/m68k/amiga/amikbd.h"

#define ECLOCK  709379
#define WAIT_MS 20000

static const int want[] = {
    0x20, 0x20 | AMIKBD_UP,                         /* a */
    0x60, 0x35, 0x35 | AMIKBD_UP, 0x60 | AMIKBD_UP, /* Shift-b */
    0x62, 0x62 | AMIKBD_UP,                         /* Caps Lock */
    0x46, 0x46 | AMIKBD_UP,                         /* Del */
};
#define NWANT   (int)(sizeof want / sizeof want[0])

static unsigned char raw[64];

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

void start(void)
{
    int nraw = 0, n = 0, ms, i, e;

    CIA(CIAA_BASE, CIA_ICR) = CIA_ICR_ALL;
    amikbd_init();
    for (ms = 0; ms < WAIT_MS && n < NWANT && nraw < (int)sizeof raw; ms++) {
        if (!(CIA(CIAA_BASE, CIA_ICR) & CIA_ICR_SP)) {
            udelay(1000);
            continue;
        }
        raw[nraw++] = amikbd_rx();
        e = amikbd_event(raw[nraw - 1]);
        if (e == AMIKBD_NONE)
            continue;
        if (e != want[n]) {
            fail("uae-kbd", "event", (unsigned long)n << 24 | (e & 0xffffff));
            return;
        }
        n++;
    }
    if (n < NWANT) {
        /* The codes received, the last four, and how many. */
        unsigned long v = nraw;

        for (i = nraw > 3 ? nraw - 3 : 0; i < nraw; i++)
            v = v << 8 | raw[i];
        fail("uae-kbd", n ? "too few keys" : "no keys", v);
        return;
    }
    result = "uae-kbd ok";
}
