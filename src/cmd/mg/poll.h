/*
 * Minimal poll() for mg on 2.11BSD, which has no <poll.h>.  Found through
 * -I. in the Makefile; poll() is in compat.c, built on select().  Only
 * POLLIN and POLLOUT are reported: EOF and hangup show up as readable.
 */
#ifndef _POLL_H_
#define _POLL_H_

struct pollfd {
	int	fd;
	short	events;
	short	revents;
};

#define POLLIN		0x0001
#define POLLOUT		0x0004
#define POLLERR		0x0008
#define POLLHUP		0x0010
#define POLLNVAL	0x0020

int poll(struct pollfd *fds, unsigned long nfds, int timeout);

#endif /* _POLL_H_ */
