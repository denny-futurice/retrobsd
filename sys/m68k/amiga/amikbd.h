/*
 * The Amiga keyboard on CIA-A's serial port (D89; Amiga Hardware
 * Reference Manual, appendix G).  The protocol part needs no kernel
 * headers, so that the WinUAE test uae-kbd runs it.
 */
#ifndef _MACHINE_AMIGA_AMIKBD_H_
#define _MACHINE_AMIGA_AMIKBD_H_

/* amikbd_event(): a key, code 0x00-0x67 with AMIKBD_UP, or one of these. */
#define AMIKBD_UP           0x80
#define AMIKBD_NONE         (-1)    /* nothing for the terminal */
#define AMIKBD_RESETWARN    (-2)    /* Ctrl-Amiga-Amiga: KDAT held (D96) */
#define AMIKBD_SELFTEST     (-3)    /* the keyboard failed its self-test */

/* The keyboard's codes, as received. */
#define AMIKBD_RESET        0x78    /* reset warning */
#define AMIKBD_LOSTSYNC     0xf9    /* the code before was bad, it comes again */
#define AMIKBD_OVERFLOW     0xfa
#define AMIKBD_FAILED       0xfc    /* self-test failed */
#define AMIKBD_STREAM       0xfd    /* power-up stream: the keys held down */
#define AMIKBD_ENDSTREAM    0xfe

/* The modifiers, the codes from 0x60. */
#define AMIKBD_FIRSTMOD     0x60
#define AMIKBD_NKEYS        0x68

void amikbd_init(void);
int amikbd_rx(void);
int amikbd_event(int c);
void amikbd_release(void);

extern int amikbd_held;

#ifdef KERNEL
void amikbd_cninit(void);
void amikbdintr(void);
#endif

#endif /* _MACHINE_AMIGA_AMIKBD_H_ */
