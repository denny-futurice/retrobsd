/*
 * Screen console (ite) ioctls (D86, D93): the display modes.  A mode is
 * an entry of the board's list, by index, with the 8x8 or the 8x16 font;
 * the names, sizes and depths come from the list, so that the request
 * is the same on every board.
 *
 * The keymap (D95): a struct kmap (<sys/kmap.h>) is larger than an
 * ioctl's argument can be, so the argument is its address.
 */
#ifndef _SYS_ITEIOCTL_H_
#define _SYS_ITEIOCTL_H_

#include <sys/ioctl.h>
#include <sys/kmap.h>

#define ITEMODE_NAMELEN 16

struct itemodeinfo {
    int     im_index;                   /* the mode, in the board's list */
    int     im_font;                    /* font height, 8 or 16; 0: the current */
    char    im_name[ITEMODE_NAMELEN];   /* e.g. "pal-lace-4" */
    u_short im_width, im_height;        /* pixels */
    u_short im_depth;                   /* bitplanes */
    u_short im_cols, im_rows;           /* the text grid with im_font */
};

/* The current mode. */
#define ITEIOCGMODE     _IOR('Z', 0x60, struct itemodeinfo)
/* Switch to mode im_index with font im_font; clears the screen. */
#define ITEIOCSMODE     _IOWR('Z', 0x61, struct itemodeinfo)
/* Entry im_index of the list, with font im_font; EINVAL past the end. */
#define ITEIOCGMODES    _IOWR('Z', 0x62, struct itemodeinfo)

/* Load the keymap at this address; EINVAL if a key is not valid. */
#define ITEIOCSKMAP     _IOW('Z', 0x63, struct kmap *)
/* Copy the keymap in use to this address. */
#define ITEIOCGKMAP     _IOW('Z', 0x64, struct kmap *)

#endif
