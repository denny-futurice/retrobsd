/*
 * The Amiga keyboard (D89).  The keyboard shifts each code into CIA-A's
 * serial port, which interrupts at level 2 (INT_PORTS, shared with the
 * A3000's SDMAC); the computer then acknowledges with a pulse on KDAT,
 * by switching the serial port to output for at least 85 microseconds.
 * Amiga Hardware Reference Manual, appendix G (node0173-017B), and
 * chapter 8, "The Keyboard" (node0198-019D).
 *
 * The codes come inverted (KDAT is active low) and rotated one bit left,
 * the up flag sent last: 6-5-4-3-2-1-0-7.  Bit 7 of a key's code is
 * the up flag; Caps Lock sends only when pressed, its up flag set when
 * the LED goes off.  Codes 0x78 and 0xf9-0xfe are not keys.
 *
 * Ctrl-Amiga-Amiga sends the reset warning, code 0x78 twice (node0178):
 * the first is acknowledged as any code; on the second the computer
 * holds KDAT low, for at most 10 seconds, and the keyboard resets the
 * machine when it lets go.  The kernel syncs the disks in between (D96).
 *
 * The protocol part, up to amikbd_release(), needs only custom.h and
 * udelay(), so that the WinUAE tests uae-kbd and uae-kbdreset run it as
 * it is.
 */
#include "custom.h"
#include "amikbd.h"

extern void udelay(unsigned int usec);

/* The handshake pulse: at least 85 us for every keyboard model. */
#define HANDSHAKE_US    200

static int instream;            /* within the power-up key stream */
static int nreset;              /* reset warning codes in a row */
int amikbd_held;                /* KDAT held low: the reset warning */
int amikbd_lostsync, amikbd_overflow;

/* The serial port as input: KDAT free for the keyboard. */
void
amikbd_init()
{
    CIA(CIAA_BASE, CIA_CRA) &= ~CIA_CRA_SPMODE;
}

/*
 * Take the code in the serial port and acknowledge it; the raw code.
 * The second reset warning code in a row keeps KDAT low, until
 * amikbd_release().
 */
int
amikbd_rx()
{
    unsigned char c = ~CIA(CIAA_BASE, CIA_SDR);

    c = c >> 1 | c << 7;
    CIA(CIAA_BASE, CIA_CRA) |= CIA_CRA_SPMODE;
    udelay(HANDSHAKE_US);
    nreset = c == AMIKBD_RESET ? nreset + 1 : 0;
    if (nreset >= 2)
        amikbd_held = 1;
    else
        CIA(CIAA_BASE, CIA_CRA) &= ~CIA_CRA_SPMODE;
    return c;
}

/* After the reset warning: let go of KDAT, and the keyboard resets. */
void
amikbd_release()
{
    nreset = 0;
    amikbd_held = 0;
    CIA(CIAA_BASE, CIA_CRA) &= ~CIA_CRA_SPMODE;
}

/*
 * What a raw code means: a key (AMIKBD_UP for a release), or one of
 * the AMIKBD_ events, or AMIKBD_NONE.  In the power-up stream only the
 * modifiers count, so that a shift held at power-up is known.
 */
int
amikbd_event(int c)
{
    switch (c) {
    case AMIKBD_RESET:
        return amikbd_held ? AMIKBD_RESETWARN : AMIKBD_NONE;
    case AMIKBD_LOSTSYNC:
        amikbd_lostsync++;
        return AMIKBD_NONE;
    case AMIKBD_OVERFLOW:
        amikbd_overflow++;
        return AMIKBD_NONE;
    case AMIKBD_FAILED:
        return AMIKBD_SELFTEST;
    case AMIKBD_STREAM:
        instream = 1;
        return AMIKBD_NONE;
    case AMIKBD_ENDSTREAM:
        instream = 0;
        return AMIKBD_NONE;
    }
    if ((c & ~AMIKBD_UP) >= AMIKBD_NKEYS)
        return AMIKBD_NONE;
    if (instream && (c & ~AMIKBD_UP) < AMIKBD_FIRSTMOD)
        return AMIKBD_NONE;
    return c;
}

#ifdef KERNEL
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/kconfig.h>
#include <sys/tty.h>
#include <machine/cons/itekbd.h>
#include <machine/cons/ite.h>

/* Process 0 has synced the disks: the keyboard may reset. */
static void
amikbd_synced()
{
    int s = spltty();

    amikbd_release();
    splx(s);
}

/* Give one code to the terminal. */
static void
amikbd_code(int c)
{
    static int failed;

    c = amikbd_event(c);
    switch (c) {
    case AMIKBD_NONE:
        return;
    case AMIKBD_RESETWARN:
        printf("amikbd0: reset warning\n");
        schedsync(amikbd_synced);
        return;
    case AMIKBD_SELFTEST:
        if (! failed)
            printf("amikbd0: keyboard self-test failed\n");
        failed = 1;
        return;
    }
    itekbd_key(c & ~AMIKBD_UP, c & AMIKBD_UP);
}

/* The serial port interrupt, from board_intr() after it read the ICR. */
void
amikbdintr()
{
    amikbd_code(amikbd_rx());
}

/*
 * Console input: take a pending code, if any.  The ICR read clears the
 * flag; the keyboard is the only CIA-A source enabled.
 */
static void
amikbd_poll()
{
    int s = spltty();

    if (CIA(CIAA_BASE, CIA_ICR) & CIA_ICR_SP)
        amikbd_code(amikbd_rx());
    splx(s);
}

/* Early, from board_startup(): polled input for the console. */
void
amikbd_cninit()
{
    amikbd_init();
    ite_attach_kbd(amikbd_poll);
}

static int
amikbdprobe(void *arg)
{
    struct conf_device *config = arg;

    if (config->dev_unit != 0)
        return 0;
    amikbd_init();
    ite_attach_kbd(amikbd_poll);
    CIA(CIAA_BASE, CIA_ICR) = CIA_ICR_SETCLR | CIA_ICR_SP;
    CUSTOM(INTENA) = SETCLR | INT_PORTS;
    printf("amikbd0: keyboard on CIA-A\n");
    return 1;
}

struct driver amikbddriver = {
    "amikbd", amikbdprobe,
};
#endif
