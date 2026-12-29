/*
 * The Finnish and Swedish keymap (D95): the Finnish/Swedish layout
 * (SFS 5966, SS 66 22 41) on the Amiga keys of the Amiga Hardware
 * Reference Manual (node017A, node019A-019C), in Latin-1.  The Amiga's
 * two international keys are the ISO keys: 0x2b beside Return is ' *,
 * 0x30 beside left Shift is < >; the key beside Backspace, 0x0d, is
 * \ |.  Alt is AltGr: @, pound, $, {, [, ], } and \ on 2 to 0 and +,
 * | on <; the other Alt symbols are those of the US map.  The dead keys
 * are acute and grave beside +, and diaeresis, circumflex and (Alt)
 * tilde beside A-ring.  Not in the kernel: src/share/keymaps makes
 * fi.kmap of it.
 */
#include "kmapdef.h"

/* The Alt layers' symbols, the same shifted or not. */
#define ALTSYM \
    [0x02] = C('@'), [0x03] = C(0xa3), [0x04] = C('$'), [0x07] = C('{'), \
    [0x08] = C('['), [0x09] = C(']'), [0x0a] = C('}'), [0x0b] = C('\\'), \
    [0x1b] = D('~'), [0x30] = C('|'), \
    [0x11] = C(0xb0), [0x12] = C(0xa9), [0x13] = C(0xae), [0x15] = C(0xa4), \
    [0x16] = C(0xb5), [0x17] = C(0xa1), [0x19] = C(0xb6), \
    [0x21] = C(0xdf), [0x31] = C(0xb1), [0x32] = C(0xd7), [0x34] = C(0xaa), \
    [0x35] = C(0xba), [0x36] = C(0xad), [0x37] = C(0xb5)

const struct kmap kmap_fi = {
    .key = {
        [KM_PLAIN] = {
            COMMON,
            [0x00] = C(0xa7), [0x01] = C('1'), [0x02] = C('2'), [0x03] = C('3'),
            [0x04] = C('4'), [0x05] = C('5'), [0x06] = C('6'), [0x07] = C('7'),
            [0x08] = C('8'), [0x09] = C('9'), [0x0a] = C('0'), [0x0b] = C('+'),
            [0x0c] = D(0xb4), [0x0d] = C('\\'),
            [0x10] = L('q'), [0x11] = L('w'), [0x12] = L('e'), [0x13] = L('r'),
            [0x14] = L('t'), [0x15] = L('y'), [0x16] = L('u'), [0x17] = L('i'),
            [0x18] = L('o'), [0x19] = L('p'), [0x1a] = L(0xe5), [0x1b] = D(0xa8),
            [0x20] = L('a'), [0x21] = L('s'), [0x22] = L('d'), [0x23] = L('f'),
            [0x24] = L('g'), [0x25] = L('h'), [0x26] = L('j'), [0x27] = L('k'),
            [0x28] = L('l'), [0x29] = L(0xf6), [0x2a] = L(0xe4), [0x2b] = C('\''),
            [0x30] = C('<'),
            [0x31] = L('z'), [0x32] = L('x'), [0x33] = L('c'), [0x34] = L('v'),
            [0x35] = L('b'), [0x36] = L('n'), [0x37] = L('m'), [0x38] = C(','),
            [0x39] = C('.'), [0x3a] = C('-'),
        },
        [KM_SHIFT] = {
            COMMON,
            [0x00] = C(0xbd), [0x01] = C('!'), [0x02] = C('"'), [0x03] = C('#'),
            [0x04] = C(0xa4), [0x05] = C('%'), [0x06] = C('&'), [0x07] = C('/'),
            [0x08] = C('('), [0x09] = C(')'), [0x0a] = C('='), [0x0b] = C('?'),
            [0x0c] = D('`'), [0x0d] = C('|'),
            [0x10] = L('Q'), [0x11] = L('W'), [0x12] = L('E'), [0x13] = L('R'),
            [0x14] = L('T'), [0x15] = L('Y'), [0x16] = L('U'), [0x17] = L('I'),
            [0x18] = L('O'), [0x19] = L('P'), [0x1a] = L(0xc5), [0x1b] = D('^'),
            [0x20] = L('A'), [0x21] = L('S'), [0x22] = L('D'), [0x23] = L('F'),
            [0x24] = L('G'), [0x25] = L('H'), [0x26] = L('J'), [0x27] = L('K'),
            [0x28] = L('L'), [0x29] = L(0xd6), [0x2a] = L(0xc4), [0x2b] = C('*'),
            [0x30] = C('>'),
            [0x31] = L('Z'), [0x32] = L('X'), [0x33] = L('C'), [0x34] = L('V'),
            [0x35] = L('B'), [0x36] = L('N'), [0x37] = L('M'), [0x38] = C(';'),
            [0x39] = C(':'), [0x3a] = C('_'),
        },
        [KM_ALT] = {
            COMMON, ALTSYM,
            [0x14] = L(0xfe), [0x18] = L(0xf8),
            [0x20] = L(0xe6), [0x22] = L(0xf0), [0x33] = L(0xe7),
        },
        [KM_ALTSHIFT] = {
            COMMON, ALTSYM,
            [0x14] = L(0xde), [0x18] = L(0xd8),
            [0x20] = L(0xc6), [0x22] = L(0xd0), [0x33] = L(0xc7),
        },
    },
    .dead = {
        DEAD_LATIN1
    },
};
