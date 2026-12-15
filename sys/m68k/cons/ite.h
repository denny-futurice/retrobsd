/*
 * ite: the terminal on a board's display and keyboard (D86), shared by
 * all boards.  The board's display backend implements struct itedisplay
 * (06-graphics-console.md, part E4); libvterm interprets the output.
 */
#ifndef _ITE_H
#define _ITE_H

#define NITE 1

#include "itedisp.h"

#ifdef KERNEL

/*
 * Attach a display, in mode "mode" of its list, with a font; returns 0 or
 * an error.  The keyboard's console input, cngetc(), runs poll, which
 * gives a pending key, if any, to itekbd_key(); NULL until there is a
 * keyboard.
 */
int ite_attach(const struct itedisplay *disp, int mode, const struct itefont *font);
int itecninit(const struct itedisplay *disp, int mode);
void ite_attach_kbd(void (*poll)(void));

/* Input from the keyboard to the tty, a byte at a time. */
void ite_input(int c);

/* From itekbd.c: characters, other keys, whether keys may repeat. */
void ite_char(int c, int meta);
void ite_key(int key, int mod);
int ite_canrepeat(void);

int iteopen(dev_t dev, int flag, int mode);
int iteclose(dev_t dev, int flag, int mode);
int iteread(dev_t dev, struct uio *uio, int flag);
int itewrite(dev_t dev, struct uio *uio, int flag);
int iteselect(dev_t dev, int rw);
int iteioctl(dev_t dev, u_int cmd, caddr_t addr, int flag);
void itestart(struct tty *tp);
void iteputc(dev_t dev, char c);
char itegetc(dev_t dev);

extern struct tty itettys[NITE];

#endif

#endif
