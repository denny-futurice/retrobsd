/*
 * The screen terminal's keyboard (D89): keys to characters through a
 * keymap.  Shared by the boards; a board's keyboard driver gives each
 * key, pressed or released, to itekbd_key() in the codes of the Amiga
 * keyboard (Amiga Hardware Reference Manual, chapter 8, node019A-019C),
 * which a later board translates to.
 */
#ifndef _ITEKBD_H
#define _ITEKBD_H

#include <sys/kmap.h>

#define ITEKBD_NKEYS    KM_NKEYS

/* The modifier keys. */
#define ITEKBD_LSHIFT   0x60
#define ITEKBD_RSHIFT   0x61
#define ITEKBD_CAPS     0x62
#define ITEKBD_CTRL     0x63
#define ITEKBD_LALT     0x64
#define ITEKBD_RALT     0x65
#define ITEKBD_LMETA    0x66    /* left Amiga */
#define ITEKBD_RMETA    0x67    /* right Amiga */

extern const struct kmap kmap_us;
extern const struct kmap *itekbd_map;

/* Key repeat: the delay, and the interval, in clock ticks. */
#define ITEKBD_DELAY    (hz / 2)
#define ITEKBD_RATE     (hz / 30)

void itekbd_key(int code, int up);
int itekbd_setmap(caddr_t uaddr);
int itekbd_getmap(caddr_t uaddr);

#endif
