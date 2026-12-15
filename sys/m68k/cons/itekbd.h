/*
 * The screen terminal's keyboard (D89): keys to characters through a
 * keymap.  Shared by the boards; a board's keyboard driver gives each
 * key, pressed or released, to itekbd_key() in the codes of the Amiga
 * keyboard (Amiga Hardware Reference Manual, chapter 8, node019A-019C),
 * which a later board translates to.
 */
#ifndef _ITEKBD_H
#define _ITEKBD_H

#define ITEKBD_NKEYS    0x68

/* The modifier keys. */
#define ITEKBD_LSHIFT   0x60
#define ITEKBD_RSHIFT   0x61
#define ITEKBD_CAPS     0x62
#define ITEKBD_CTRL     0x63
#define ITEKBD_LALT     0x64
#define ITEKBD_RALT     0x65
#define ITEKBD_LMETA    0x66    /* left Amiga */
#define ITEKBD_RMETA    0x67    /* right Amiga */

/*
 * A key's meaning in one layer of the map, by mode:
 *  KM_NONE     nothing
 *  KM_CHAR     the Latin-1 character "code"
 *  KM_LETTER   the same, but Caps Lock turns it into the other shift
 *              layer's character
 *  KM_DEAD     a dead key, the accent "code": the next letter gets it
 *  KM_KEY      the terminal key "code", a VTermKey below 256
 *  KM_KP       keypad key "code", from VTERM_KEY_KP_0
 *  KM_FN       function key "code"
 */
#define KM_NONE     0
#define KM_CHAR     1
#define KM_LETTER   2
#define KM_DEAD     3
#define KM_KEY      4
#define KM_KP       5
#define KM_FN       6

/* The layers: shifted, and with Alt. */
#define KM_PLAIN    0
#define KM_SHIFT    1
#define KM_ALT      2
#define KM_ALTSHIFT 3
#define KM_LAYERS   4

#define KM_NDEAD    64

struct kmapent {
    unsigned char mode, code;
};

/*
 * A keymap: four layers, then the dead keys' compositions, triples of
 * accent, base and result, up to a zero accent.
 */
struct kmap {
    struct kmapent key[KM_LAYERS][ITEKBD_NKEYS];
    unsigned char dead[KM_NDEAD][3];
};

extern const struct kmap kmap_us;

/* Key repeat: the delay, and the interval, in clock ticks. */
#define ITEKBD_DELAY    (hz / 2)
#define ITEKBD_RATE     (hz / 30)

void itekbd_key(int code, int up);

#endif
