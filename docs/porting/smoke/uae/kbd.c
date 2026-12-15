/*
 * uae-kbd: the keyboard driver's protocol part (sys/m68k/amiga/amikbd.c,
 * D89) on WinUAE's keyboard, polled.  run.sh types through WinUAE's GDB
 * stub (monitor input sequence): a, Shift-b, Caps Lock and Del.  The
 * stub sends Caps Lock's code with the up flag on release, where the
 * keyboard sends one code a press, the up flag set as the LED goes off.
 * WinUAE sends the next code only after the handshake, so more than one
 * code proves it; the codes come decoded (inverted, rotated) as the
 * events expected, the power-up stream and the rest not counted.
 *
 * Built with -DKBD_MANUAL (UAE_KBD_MANUAL=1 in run.sh) it is a manual
 * check instead: each code typed in WinUAE's window is sent to the serial
 * port as it comes (the byte, and the key and its direction), and the
 * background colour changes with it; Esc ends it.
 */
#include "uae.h"
#include "../../../../sys/m68k/amiga/custom.h"
#include "../../../../sys/m68k/amiga/amikbd.h"

#define ECLOCK  709379
#define WAIT_MS 20000

#ifndef KBD_MANUAL
static const int want[] = {
    0x20, 0x20 | AMIKBD_UP,                         /* a */
    0x60, 0x35, 0x35 | AMIKBD_UP, 0x60 | AMIKBD_UP, /* Shift-b */
    0x62, 0x62 | AMIKBD_UP,                         /* Caps Lock */
    0x46, 0x46 | AMIKBD_UP,                         /* Del */
};
#define NWANT   (int)(sizeof want / sizeof want[0])

static unsigned char raw[64];
#endif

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

#ifdef KBD_MANUAL
#define KEY_ESC 0x45

static char *puthex(char *p, unsigned v)
{
    *p++ = "0123456789abcdef"[v >> 4 & 15];
    *p++ = "0123456789abcdef"[v & 15];
    return p;
}

static char *putstr(char *p, const char *s)
{
    while (*s)
        *p++ = *s++;
    return p;
}

void start(void)
{
    char line[32], *p;
    unsigned char c;
    int e = AMIKBD_NONE;

    CIA(CIAA_BASE, CIA_ICR) = CIA_ICR_ALL;
    amikbd_init();
    serputs("uae-kbd manual: type in the WinUAE window, Esc ends\r\n");
    do {
        if (!(CIA(CIAA_BASE, CIA_ICR) & CIA_ICR_SP))
            continue;
        c = amikbd_rx();
        e = amikbd_event(c);
        p = putstr(line, "code ");
        p = puthex(p, c);
        if (e >= 0) {
            p = putstr(p, " key ");
            p = puthex(p, e & ~AMIKBD_UP);
            p = putstr(p, e & AMIKBD_UP ? " up" : " down");
            CUSTOM(COLOR(0)) = e & AMIKBD_UP ? 0 : (e * 0x135) & 0xfff;
        }
        putstr(p, "\r\n")[0] = 0;
        serputs(line);
    } while (e != (KEY_ESC | AMIKBD_UP));
    result = "uae-kbd manual done";
}
#else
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
#endif
