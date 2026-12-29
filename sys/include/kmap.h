/*
 * The screen console's keymap format (D89, D95), shared by the kernel,
 * loadkmap and the host program that writes the map files.  Keys are
 * the Amiga keyboard's raw codes (Amiga Hardware Reference Manual,
 * chapter 8), which other boards' keyboards translate to.  The map is
 * bytes only, so its files are the same on every host.
 */
#ifndef _SYS_KMAP_H_
#define _SYS_KMAP_H_

#define KM_NKEYS    0x68

/*
 * A key's meaning in one layer of the map, by mode:
 *  KM_NONE     nothing
 *  KM_CHAR     the Latin-1 character "code"
 *  KM_LETTER   the same, but Caps Lock turns it into the other shift
 *              layer's character
 *  KM_DEAD     a dead key, the accent "code": the next letter gets it
 *  KM_KEY      the terminal key "code", a libvterm VTermKey below 256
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
    struct kmapent key[KM_LAYERS][KM_NKEYS];
    unsigned char dead[KM_NDEAD][3];
};

#endif
