/*
 * itekbd: keys to terminal input through itekbd.c, the US keymap and
 * ite.c over libvterm (D89).  Letters with Shift and Caps Lock, Ctrl,
 * the Alt layer's Latin-1 refused without PASS8 (the bell) and passed
 * with it, dead keys, cursor keys in normal and application mode, the
 * keypad, function keys, Meta as ESC, and console input for cngetc()
 * that the tty does not get, through a ring that wraps.
 */
#include <sys/param.h>
#include <sys/conf.h>
#include <sys/tty.h>
#include <sys/ioctl.h>
#include <sys/systm.h>
#include "kbdstub.h"

static int polls;

/* The keyboard driver's poll routine: a key, on the third poll. */
static void
poll()
{
    if (++polls == 3)
        tap(0x35);
}

/* A poll routine that queues three keys, a b c, each time. */
static void
poll3()
{
    tap(0x20); tap(0x35); tap(0x33);
}

/* Press "code" with modifier "mod" held. */
static void
with(int mod, int code)
{
    itekbd_key(mod, 0);
    tap(code);
    itekbd_key(mod, 1);
}

int
main()
{
    struct tty *tp = &itettys[0];
    dev_t dev = makedev(ITE_MAJOR, 0);

    check("attach", ite_attach(&kbd_display, 0, &kbd_font) == 0);
    check("no keyboard", itegetc(dev) == 0);

    /* Before the tty is open, keys go nowhere. */
    tap(0x20);
    checkin("closed", "");
    check("open", iteopen(dev, 0, 0) == 0);

    tclear();
    tap(0x20); tap(0x35); tap(0x40); tap(0x01); tap(0x0b);
    checkin("plain", "ab 1-");
    tclear();
    itekbd_key(0x60, 0);
    tap(0x20); tap(0x01); tap(0x2a);
    itekbd_key(0x60, 1);
    with(0x61, 0x3a);
    checkin("shift", "A!\"?");

    /* Caps Lock: down when the LED comes on, up when it goes off. */
    tclear();
    itekbd_key(0x62, 0);
    tap(0x20); tap(0x01); with(0x60, 0x20);
    itekbd_key(0x62, 1);
    tap(0x20);
    checkin("caps", "A1aa");

    tclear();
    with(0x63, 0x33); with(0x63, 0x1a);
    checkin("ctrl", "\003\033");

    /* Latin-1 only to a tty that passes 8 bits. */
    tclear();
    with(0x64, 0x21);
    checkin("alt 7-bit", "");
    check("alt bell", bells == 1);
    tp->t_flags |= PASS8;
    tclear();
    with(0x64, 0x21);
    itekbd_key(0x65, 0); with(0x60, 0x10); itekbd_key(0x65, 1);
    checkin("alt", "\337\305");

    /* Dead keys: Alt-f is the acute accent. */
    tclear();
    with(0x64, 0x23); tap(0x12);
    with(0x64, 0x23); with(0x60, 0x12);
    with(0x64, 0x23); tap(0x40);
    with(0x64, 0x23); tap(0x32);
    with(0x64, 0x26); tap(0x36);
    with(0x64, 0x27); with(0x64, 0x27);
    checkin("dead", "\351\311\264\264x\361\250\250");
    tclear();
    with(0x64, 0x25); tap(0x4c);
    checkin("dead then key", "^\033[A");

    tclear();
    tap(0x4c); tap(0x4d); tap(0x4e); tap(0x4f);
    checkin("cursor", "\033[A\033[B\033[C\033[D");
    tclear();
    twrite("\033[?1h");
    tap(0x4c);
    twrite("\033[?1l");
    with(0x60, 0x4f);
    checkin("cursor application", "\033OA\033[1;2D");

    tclear();
    tap(0x1d); tap(0x3c); tap(0x5d); tap(0x5a); with(0x60, 0x3e); tap(0x43);
    twrite("\033=");
    tap(0x1d);
    twrite("\033>");
    checkin("keypad", "1.*(8\n\033Oq");

    tclear();
    tap(0x50); tap(0x59); tap(0x5f); tap(0x46);
    checkin("function", "\033OP\033[21~\033[23~\033[3~");
    tclear();
    tap(0x44); tap(0x41); tap(0x45); tap(0x42);
    with(0x60, 0x42); with(0x60, 0x44); with(0x63, 0x41);
    checkin("single keys", "\r\177\033\t\033[Z\r\177");

    /* Meta: the Amiga keys put an ESC before the key's character. */
    tclear();
    with(0x66, 0x20); with(0x67, 0x41);
    checkin("meta", "\033a\033\177");

    /* Console input: cngetc() polls, the tty does not see the key. */
    tclear();
    ite_attach_kbd(poll);
    check("cngetc", itegetc(dev) == 'b' && polls == 3);
    checkin("cngetc tty", "");
    tap(0x20);
    checkin("tty again", "a");

    /* The polled queue is a ring: 24 keys take its head past the end. */
    {
        char got[25];
        int i;

        ite_attach_kbd(poll3);
        for (i = 0; i < 24; i++)
            got[i] = itegetc(dev);
        got[24] = 0;
        check("cngetc ring",
            bcmp(got, "abcabcabcabcabcabcabcabc", 25) == 0);
    }

    report("itekbd");
    return 0;
}
