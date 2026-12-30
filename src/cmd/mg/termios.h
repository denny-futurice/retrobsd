/*
 * Minimal POSIX termios for mg on 2.11BSD, which has only sgtty.  Found
 * through -I. in the Makefile; tcgetattr() and tcsetattr() are in compat.c.
 * Only what mg uses is emulated: clearing ICANON in tcsetattr() selects RAW
 * mode, which already means no echo, signals, flow control or output
 * processing, and setting it restores the saved sgtty state.
 */
#ifndef _TERMIOS_H_
#define _TERMIOS_H_

#include <sys/ioctl.h>

typedef unsigned int	tcflag_t;
typedef unsigned char	cc_t;

#define NCCS		8
#define VMIN		0
#define VTIME		1

/* c_iflag */
#define IGNBRK		0x0001
#define BRKINT		0x0002
#define PARMRK		0x0004
#define INLCR		0x0008
#define IGNCR		0x0010
#define ICRNL		0x0020
#define IXON		0x0040

/* c_oflag */
#define OPOST		0x0001

/* c_lflag; ECHO comes from <sys/ioctl.h> */
#define ISIG		0x0001
#define ICANON		0x0002
#define ECHONL		0x0010
#define IEXTEN		0x0100

#define TCSANOW		0
#define TCSADRAIN	1
#define TCSAFLUSH	2
#ifndef TCSASOFT
#define TCSASOFT	0
#endif

struct termios {
	tcflag_t	c_iflag;
	tcflag_t	c_oflag;
	tcflag_t	c_cflag;
	tcflag_t	c_lflag;
	cc_t		c_cc[NCCS];
	/* The 2.11BSD state this was made from, restored by tcsetattr(). */
	struct sgttyb	t_sg;
	struct tchars	t_tc;
	struct ltchars	t_ltc;
	int		t_lmode;
};

int tcgetattr(int fd, struct termios *t);
int tcsetattr(int fd, int how, const struct termios *t);

#endif /* _TERMIOS_H_ */
