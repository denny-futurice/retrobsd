/*
 * Amiga display backend for ite (D86, D88, E5): hires 640 wide, PAL or
 * NTSC (option AMIGA_NTSC), interlaced or not, 1 or 4 planes.
 */
#ifndef _MACHINE_AMIGA_AMIFB_H_
#define _MACHINE_AMIGA_AMIFB_H_

/* The console's default mode (E7). */
#ifndef ITE_LACE
#define ITE_LACE        1
#endif
#ifndef ITE_DEPTH
#define ITE_DEPTH       4
#endif

extern const struct itedisplay amifb_display;

int amifb_mode(int lace, int depth);    /* the mode index */
void amifb_vbl(void);                   /* vertical blank, level 3 */

#endif
