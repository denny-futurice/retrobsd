/*
 * The screen terminal's keyboard (D89, 06-graphics-console.md E6): the
 * modifiers, the keymap, dead keys and key repeat.  Characters go to
 * ite_char(), the other keys to ite_key(), where libvterm turns them
 * into the sequences of the terminal's modes.
 *
 * Shift and Caps Lock choose a layer of the map, Alt the Alt layers.
 * Ctrl makes control characters of '@' to '~' and space.  The Amiga
 * keys are Meta: an ESC before each character, as libvterm's Alt.
 * A dead key keeps its accent for the next key: a letter it composes
 * with becomes the accented letter, space the accent alone, anything
 * else comes after the accent.
 *
 * The US map is compiled in; ITEIOCSKMAP loads another, which stays
 * until the next load (D95).
 */
#include <sys/param.h>
#include <sys/user.h>
#include <sys/proc.h>
#include <sys/systm.h>
#include <sys/kernel.h>
#include <sys/tty.h>
#include <sys/errno.h>
#include <machine/cons/ite.h>
#include <machine/cons/itekbd.h>
#include "vterm_keycodes.h"

const struct kmap *itekbd_map = &kmap_us;
static struct kmap loaded;                  /* the map ITEIOCSKMAP loads */

static int shift, caps, ctrl, alt, meta;    /* shift, alt, meta: L and R */
static int accent;                          /* the dead key's, or 0 */
static int repkey = -1;                     /* the key that repeats */

static void
putkey(int c)
{
    if (ctrl && ((c >= '@' && c <= '~') || c == ' '))
        c &= 0x1f;
    ite_char(c, meta != 0);
}

/* A character, composed with the dead key's accent before it. */
static void
chr(int c)
{
    const unsigned char *d;
    int a = accent;

    if (a) {
        accent = 0;
        if (c == ' ') {
            c = a;
        } else {
            for (d = itekbd_map->dead[0]; d < itekbd_map->dead[KM_NDEAD] && d[0]; d += 3)
                if (d[0] == a && d[1] == c)
                    break;
            if (d < itekbd_map->dead[KM_NDEAD] && d[0])
                c = d[2];
            else
                putkey(a);
        }
    }
    putkey(c);
}

/*
 * A key for libvterm.  Shift and Ctrl change only the cursor, editing
 * and function keys, and Shift Tab: on the keys that send one character
 * (Return, Backspace, Esc and the keypad), libvterm would send "CSI u"
 * sequences, which nothing here reads.
 */
static void
key(int k)
{
    int mod = 0, single;

    if (accent) {
        putkey(accent);
        accent = 0;
    }
    single = k == VTERM_KEY_ENTER || k == VTERM_KEY_BACKSPACE ||
        k == VTERM_KEY_ESCAPE || k >= VTERM_KEY_KP_0;
    if (shift && ! single)
        mod |= VTERM_MOD_SHIFT;
    if (ctrl && ! single && k != VTERM_KEY_TAB)
        mod |= VTERM_MOD_CTRL;
    if (meta)
        mod |= VTERM_MOD_ALT;
    ite_key(k, mod);
}

/* A key pressed; returns whether it repeats. */
static int
press(int code)
{
    int layer = (alt ? KM_ALT : KM_PLAIN) | (shift ? 1 : 0);
    const struct kmapent *e = &itekbd_map->key[layer][code];

    switch (e->mode) {
    case KM_LETTER:
        if (caps)
            e = &itekbd_map->key[layer ^ 1][code];
        /* FALLTHROUGH */
    case KM_CHAR:
        chr(e->code);
        return 1;
    case KM_DEAD:
        if (accent) {
            chr(e->code);
        } else {
            accent = e->code;
        }
        return 0;
    case KM_KEY:
        key(e->code);
        return 1;
    case KM_KP:
        key(VTERM_KEY_KP_0 + e->code);
        return 1;
    case KM_FN:
        key(VTERM_KEY_FUNCTION(e->code));
        return 1;
    }
    return 0;
}

static void
repeat(caddr_t arg)
{
    int s = spltty();

    if (repkey >= 0) {
        press(repkey);
        timeout(repeat, 0, ITEKBD_RATE > 0 ? ITEKBD_RATE : 1);
    }
    splx(s);
}

static void
stoprepeat()
{
    if (repkey >= 0) {
        untimeout(repeat, 0);
        repkey = -1;
    }
}

void
itekbd_key(int code, int up)
{
    int bit;

    if (code < 0 || code >= ITEKBD_NKEYS)
        return;
    if (code >= ITEKBD_LSHIFT) {
        bit = 1 << (code & 1);
        switch (code) {
        case ITEKBD_LSHIFT:
        case ITEKBD_RSHIFT:
            shift = up ? shift & ~bit : shift | bit;
            break;
        case ITEKBD_CAPS:
            /* Only when pressed; the up flag is the LED going off. */
            caps = ! up;
            break;
        case ITEKBD_CTRL:
            ctrl = ! up;
            break;
        case ITEKBD_LALT:
        case ITEKBD_RALT:
            alt = up ? alt & ~bit : alt | bit;
            break;
        default:
            meta = up ? meta & ~bit : meta | bit;
            break;
        }
        return;
    }
    if (up) {
        if (code == repkey)
            stoprepeat();
        return;
    }
    stoprepeat();
    if (press(code) && ite_canrepeat()) {
        repkey = code;
        timeout(repeat, 0, ITEKBD_DELAY);
    }
}

/* Whether each key of "m" is one press() can handle. */
static int
validmap(const struct kmap *m)
{
    const struct kmapent *e;
    int i;

    for (i = 0; i < KM_LAYERS * KM_NKEYS; i++) {
        e = &m->key[i / KM_NKEYS][i % KM_NKEYS];
        switch (e->mode) {
        case KM_NONE:
        case KM_CHAR:
        case KM_LETTER:
        case KM_FN:
            break;
        case KM_DEAD:
            if (e->code == 0)
                return 0;
            break;
        case KM_KEY:
            if (e->code == VTERM_KEY_NONE || e->code > VTERM_KEY_PAGEDOWN)
                return 0;
            break;
        case KM_KP:
            if (e->code > VTERM_KEY_KP_EQUAL - VTERM_KEY_KP_0)
                return 0;
            break;
        default:
            return 0;
        }
    }
    return 1;
}

/*
 * ITEIOCSKMAP: the map at user address "uaddr".  The keys use the US
 * map while it is copied in; a map that fails the check leaves them
 * there.
 */
int
itekbd_setmap(caddr_t uaddr)
{
    int error, s;

    s = spltty();
    stoprepeat();
    accent = 0;
    itekbd_map = &kmap_us;
    splx(s);
    error = copyin(uaddr, (caddr_t) &loaded, sizeof(loaded));
    if (error)
        return error;
    if (! validmap(&loaded))
        return EINVAL;
    s = spltty();
    itekbd_map = &loaded;
    splx(s);
    return 0;
}

/* ITEIOCGKMAP: the current map, to user address "uaddr". */
int
itekbd_getmap(caddr_t uaddr)
{
    return copyout((caddr_t) itekbd_map, uaddr, sizeof(struct kmap));
}
