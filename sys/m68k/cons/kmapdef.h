/*
 * The keymaps' sources (D89, D95): kmap_us.c, compiled into the kernel,
 * and the maps that src/share/keymaps turns into the files loadkmap
 * loads.  Each fills a struct kmap with these entries.
 */
#ifndef _KMAPDEF_H
#define _KMAPDEF_H

#include <sys/kmap.h>
#include "vterm_keycodes.h"

#define C(c)    { KM_CHAR, (c) }
#define L(c)    { KM_LETTER, (c) }
#define D(c)    { KM_DEAD, (c) }
#define K(k)    { KM_KEY, VTERM_KEY_##k }
#define P(k)    { KM_KP, VTERM_KEY_KP_##k - VTERM_KEY_KP_0 }
#define F(n)    { KM_FN, (n) }

/* The keys every layer has: space to Help, and the keypad. */
#define COMMON \
    [0x0f] = P(0), [0x1d] = P(1), [0x1e] = P(2), [0x1f] = P(3), \
    [0x2d] = P(4), [0x2e] = P(5), [0x2f] = P(6), [0x3c] = P(PERIOD), \
    [0x3d] = P(7), [0x3e] = P(8), [0x3f] = P(9), \
    [0x40] = C(' '), [0x41] = K(BACKSPACE), [0x42] = K(TAB), \
    [0x43] = P(ENTER), [0x44] = K(ENTER), [0x45] = K(ESCAPE), \
    [0x46] = K(DEL), [0x4a] = P(MINUS), \
    [0x4c] = K(UP), [0x4d] = K(DOWN), [0x4e] = K(RIGHT), [0x4f] = K(LEFT), \
    [0x50] = F(1), [0x51] = F(2), [0x52] = F(3), [0x53] = F(4), \
    [0x54] = F(5), [0x55] = F(6), [0x56] = F(7), [0x57] = F(8), \
    [0x58] = F(9), [0x59] = F(10), \
    [0x5a] = C('('), [0x5b] = C(')'), [0x5c] = P(DIVIDE), \
    [0x5d] = P(MULT), [0x5e] = P(PLUS), [0x5f] = F(11)

/*
 * The compositions of acute, grave, circumflex, tilde and diaeresis
 * with the Latin-1 letters.
 */
#define DEAD_LATIN1 \
    { 0xb4, 'a', 0xe1 }, { 0xb4, 'e', 0xe9 }, { 0xb4, 'i', 0xed }, \
    { 0xb4, 'o', 0xf3 }, { 0xb4, 'u', 0xfa }, { 0xb4, 'y', 0xfd }, \
    { 0xb4, 'A', 0xc1 }, { 0xb4, 'E', 0xc9 }, { 0xb4, 'I', 0xcd }, \
    { 0xb4, 'O', 0xd3 }, { 0xb4, 'U', 0xda }, { 0xb4, 'Y', 0xdd }, \
    { '`', 'a', 0xe0 }, { '`', 'e', 0xe8 }, { '`', 'i', 0xec }, \
    { '`', 'o', 0xf2 }, { '`', 'u', 0xf9 }, { '`', 'A', 0xc0 }, \
    { '`', 'E', 0xc8 }, { '`', 'I', 0xcc }, { '`', 'O', 0xd2 }, \
    { '`', 'U', 0xd9 }, \
    { '^', 'a', 0xe2 }, { '^', 'e', 0xea }, { '^', 'i', 0xee }, \
    { '^', 'o', 0xf4 }, { '^', 'u', 0xfb }, { '^', 'A', 0xc2 }, \
    { '^', 'E', 0xca }, { '^', 'I', 0xce }, { '^', 'O', 0xd4 }, \
    { '^', 'U', 0xdb }, \
    { '~', 'a', 0xe3 }, { '~', 'n', 0xf1 }, { '~', 'o', 0xf5 }, \
    { '~', 'A', 0xc3 }, { '~', 'N', 0xd1 }, { '~', 'O', 0xd5 }, \
    { 0xa8, 'a', 0xe4 }, { 0xa8, 'e', 0xeb }, { 0xa8, 'i', 0xef }, \
    { 0xa8, 'o', 0xf6 }, { 0xa8, 'u', 0xfc }, { 0xa8, 'y', 0xff }, \
    { 0xa8, 'A', 0xc4 }, { 0xa8, 'E', 0xcb }, { 0xa8, 'I', 0xcf }, \
    { 0xa8, 'O', 0xd6 }, { 0xa8, 'U', 0xdc }

#endif
