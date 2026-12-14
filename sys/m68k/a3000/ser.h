/*
 * Paula serial port driver for the Amiga 3000.
 */
#ifndef _SER_H
#define _SER_H

#define NSER 1

#ifdef KERNEL

void serinit(void);
int seropen(dev_t dev, int flag, int mode);
int serclose(dev_t dev, int flag, int mode);
int serread(dev_t dev, struct uio *uio, int flag);
int serwrite(dev_t dev, struct uio *uio, int flag);
int serselect(dev_t dev, int rw);
int serioctl(dev_t dev, u_int cmd, caddr_t addr, int flag);
void serstart(struct tty *tp);
void serputc(dev_t dev, char c);
char sergetc(dev_t dev);
void serintr(int unit);
void serxint(int unit);

extern struct tty serttys[NSER];

#endif

#endif
