#include <stddef.h>
#include "openbsd_compat.h"
#include <sys/types.h>
#include <sys/param.h>

#include <errno.h>
#include <limits.h>

#include <string.h>

#ifdef __STDC__
#include <stdlib.h>
#else

extern char *malloc();
extern char *realloc();
extern int errno;
#endif

#define MUL_NO_OVERFLOW ((size_t)1 << (sizeof(size_t) * 4))

#ifdef __STDC__
void *
reallocarray(void *optr, size_t nmemb, size_t size)
#else
char *
reallocarray(optr, nmemb, size)
	char *optr;
	size_t nmemb;
	size_t size;
#endif
{
	if ((nmemb >= MUL_NO_OVERFLOW || size >= MUL_NO_OVERFLOW) &&
	    nmemb > 0 && ((size_t)-1) / nmemb < size) {
		errno = ENOMEM;
		return (0);
	}
	if (optr == 0)
		return (malloc(nmemb * size));
	return (realloc(optr, nmemb * size));
}

void *
recallocarray(void *ptr, size_t oldnmemb, size_t newnmemb, size_t size)
{
    size_t oldsize, newsize;
    void *newptr;

    if (ptr == NULL)
	return (calloc(newnmemb, size));
    if (size != 0 && newnmemb > (size_t)-1 / size) {
	errno = ENOMEM;
	return (NULL);
    }
    if (size != 0 && oldnmemb > (size_t)-1 / size) {
	errno = EINVAL;
	return (NULL);
    }
    oldsize = oldnmemb * size;
    newsize = newnmemb * size;
    if ((newptr = realloc(ptr, newsize)) == NULL)
	return (NULL);
    if (newsize > oldsize)
	memset((char *)newptr + oldsize, 0, newsize - oldsize);
    return (newptr);
}



#define INVALID     1
#define TOOSMALL    2
#define TOOLARGE    3

long
strtonum(const char *numstr, long minval, long maxval, const char **errstrp)
{
	long ll = 0;
	int error = 0;
	char *ep;
	struct errval {
		const char *errstr;
		int err;
	} ev[4] = {
		{ NULL,         0 },
		{ "invalid",    EINVAL },
		{ "too small",  ERANGE },
		{ "too large",  ERANGE },
	};

	ev[0].err = errno;
	errno = 0;
	if (minval > maxval) {
		error = INVALID;
	} else {
		ll = strtol(numstr, &ep, 10);
		if (numstr == ep || *ep != '\0')
			error = INVALID;
		else if ((ll == LONG_MIN && errno == ERANGE) || ll < minval)
			error = TOOSMALL;
		else if ((ll == LONG_MAX && errno == ERANGE) || ll > maxval)
			error = TOOLARGE;
	}
	if (errstrp != NULL)
		*errstrp = ev[error].errstr;
	errno = ev[error].err;
	if (error)
		ll = 0;

	return ll;
}

char *
strndup (const char *s, size_t n)
{
  char *result;
  size_t len = strlen (s);

  if (n < len)
    len = n;

  result = (char *) malloc (len + 1);
  if (!result)
    return 0;

  result[len] = '\0';
  return (char *) memcpy (result, s, len);
}


char *
strdup(const char *str)
{
	size_t siz;
	char *copy;

	siz = strlen(str) + 1;
	if ((copy = malloc(siz)) == NULL)
		return(NULL);
	(void)memcpy(copy, str, siz);
	return(copy);
}

size_t
strlcpy(char *dst, const char *src, size_t siz)
{
	register char *d = dst;
	register const char *s = src;
	register size_t n = siz;

	/* Copy as many bytes as will fit */
	if (n != 0 && --n != 0) {
		do {
			if ((*d++ = *s++) == 0)
				break;
		} while (--n != 0);
	}

	/* Not enough room in dst, add NUL and traverse rest of src */
	if (n == 0) {
		if (siz != 0)
			*d = '\0';		/* NUL-terminate dst */
		while (*s++)
			;
	}

	return(s - src - 1);	/* count does not include NUL */
}

extern char *getwd(char *pathname);

char *
getcwd(char *buf, size_t size)
{
	char tmp[MAXPATHLEN];
	size_t len;

	if (buf != NULL && size == 0) {
		errno = EINVAL;
		return NULL;
	}

	if (getwd(tmp) == NULL) {
		/*
		 * Note: 2.11BSD getwd() writes a human-readable error message
		 * into tmp[] on failure and may leave errno as EACCES/ENOENT.
		 */
		if (errno == 0)
			errno = EACCES;
		return NULL;
	}

	len = strlen(tmp) + 1;

	if (buf == NULL) {
		if (size == 0)
			size = len;
		else if (size < len) {
			errno = ERANGE;
			return NULL;
		}
		buf = malloc(size);
		if (buf == NULL) {
			errno = ENOMEM;
			return NULL;
		}
	} else if (size < len) {
		errno = ERANGE;
		return NULL;
	}

	memcpy(buf, tmp, len);
	return buf;
}


char *
basename(char *path)
{
	static char result[PATH_MAX];
	char *p, *lastp;
	size_t len;

	/*
	 * If `path' is a null pointer or points to an empty string,
	 * return a pointer to the string ".".
	 */
	if ((path == NULL) || (*path == '\0')) {
		result[0] = '.';
		result[1] = '\0';

		return (result);
	}

	/* Strip trailing slashes, if any. */
	lastp = path + strlen(path) - 1;
	while (lastp != path && ISPATHSEPARATOR(*lastp))
		lastp--;

	/* Now find the beginning of this (final) component. */
	p = lastp;
	while (p != path && !ISPATHSEPARATOR(*(p - 1)))
		p--;

	/* ...and copy the result into the result buffer. */
	len = (lastp - p) + 1 /* last char */;
	if (len > (PATH_MAX - 1))
		len = PATH_MAX - 1;

	memcpy(result, p, len);
	result[len] = '\0';

	return (result);
}

char *
dirname(char *path)
{
	static char dname[PATH_MAX];
	size_t len;
	const char *endp;

	/* Empty or NULL string gets treated as "." */
	if (path == NULL || *path == '\0') {
		dname[0] = '.';
		dname[1] = '\0';
		return (dname);
	}

	/* Strip any trailing slashes */
	endp = path + strlen(path) - 1;
	while (endp > path && *endp == '/')
		endp--;

	/* Find the start of the dir */
	while (endp > path && *endp != '/')
		endp--;

	/* Either the dir is "/" or there are no slashes */
	if (endp == path) {
		dname[0] = *endp == '/' ? '/' : '.';
		dname[1] = '\0';
		return (dname);
	} else {
		/* Move forward past the separating slashes */
		do {
			endp--;
		} while (endp > path && *endp == '/');
	}

	len = endp - path + 1;
	if (len >= sizeof(dname)) {
		errno = ENAMETOOLONG;
		return (NULL);
	}
	memcpy(dname, path, len);
	dname[len] = '\0';
	return (dname);
}

/*
 * terminfo emulation on top of RetroBSD's termcap.  mg is written against
 * the terminfo long-name variables and setupterm(); fill them in from the
 * termcap entry.  Absent strings are NULL and absent numbers are -1, as in
 * terminfo.
 */
#include <stdio.h>
#include <term.h>
#include "openbsd_compat.h"

char *bell, *cursor_address, *cursor_up, *clr_eol, *clr_eos;
char *change_scroll_region, *scroll_forward, *scroll_reverse;
char *parm_down_cursor, *parm_insert_line, *parm_delete_line;
char *insert_line, *delete_line;
char *enter_ca_mode, *exit_ca_mode, *keypad_xmit, *keypad_local;
char *enter_standout_mode, *exit_standout_mode;
char *key_left, *key_right, *key_up, *key_down, *key_beg, *key_home;
char *key_end, *key_npage, *key_ppage, *key_ic, *key_dc;
int lines, columns, magic_cookie_glitch;

/* tgetent() keeps pointing into its buffer, and tgetstr() fills the area. */
static char tcbuf[1024];
static char tcstr[2048];

int
setupterm(const char *term, int fd, int *errret)
{
	static char *area;
	char *name;
	int rc;

	if ((name = (char *)term) == NULL && (name = getenv("TERM")) == NULL) {
		rc = -1;
		goto fail;
	}
	if ((rc = tgetent(tcbuf, name)) != 1) {
		rc = rc == 0 ? 0 : -1;
		goto fail;
	}

	area = tcstr;
#define S(var, cap)	var = tgetstr(cap, &area)
	S(bell, "bl");
	S(cursor_address, "cm");
	S(cursor_up, "up");
	S(clr_eol, "ce");
	S(clr_eos, "cd");
	S(change_scroll_region, "cs");
	S(scroll_forward, "sf");
	S(scroll_reverse, "sr");
	S(parm_down_cursor, "DO");
	S(parm_insert_line, "AL");
	S(parm_delete_line, "DL");
	S(insert_line, "al");
	S(delete_line, "dl");
	S(enter_ca_mode, "ti");
	S(exit_ca_mode, "te");
	S(keypad_xmit, "ks");
	S(keypad_local, "ke");
	S(enter_standout_mode, "so");
	S(exit_standout_mode, "se");
	S(key_left, "kl");
	S(key_right, "kr");
	S(key_up, "ku");
	S(key_down, "kd");
	S(key_beg, "@1");
	S(key_home, "kh");
	S(key_end, "@7");
	S(key_npage, "kN");
	S(key_ppage, "kP");
	S(key_ic, "kI");
	S(key_dc, "kD");
#undef S
	if (bell == NULL)
		bell = "\007";

	lines = tgetnum("li");
	columns = tgetnum("co");
	magic_cookie_glitch = tgetnum("sg");	/* -1 when absent, as xmc */

	if (errret != NULL)
		*errret = 1;
	return (0);

fail:
	if (errret != NULL)
		*errret = rc;
	return (-1);
}


/*
 * Directory reading with d_type, and fstatat() for a directory opened with
 * opendir().  dirfd() is a plain descriptor here, so remember each open
 * directory's path by descriptor.
 */
#include <sys/time.h>
#include <unistd.h>

#undef opendir
#undef readdir
#undef closedir

static char *dirpaths[NOFILE];

DIR *
mg_opendir(const char *path)
{
	DIR *dirp;
	int fd;

	if ((dirp = opendir(path)) == NULL)
		return (NULL);
	fd = dirp->dd_fd;
	if (fd >= 0 && fd < NOFILE) {
		free(dirpaths[fd]);
		dirpaths[fd] = strdup(path);
	}
	return (dirp);
}

struct dirent *
mg_readdir(DIR *dirp)
{
	static struct dirent de;
	struct direct *dp;

	if ((dp = readdir(dirp)) == NULL)
		return (NULL);
	de.d_ino = dp->d_ino;
	de.d_type = DT_UNKNOWN;
	strlcpy(de.d_name, dp->d_name, sizeof(de.d_name));
	return (&de);
}

void
mg_closedir(DIR *dirp)
{
	int fd = dirp->dd_fd;

	if (fd >= 0 && fd < NOFILE) {
		free(dirpaths[fd]);
		dirpaths[fd] = NULL;
	}
	closedir(dirp);
}

int
fstatat(int fd, const char *path, struct stat *sb, int flag)
{
	char full[PATH_MAX];

	if (path[0] != '/' && fd != AT_FDCWD) {
		if (fd < 0 || fd >= NOFILE || dirpaths[fd] == NULL) {
			errno = EBADF;
			return (-1);
		}
		if (snprintf(full, sizeof(full), "%s/%s", dirpaths[fd],
		    path) >= (int)sizeof(full)) {
			errno = ENAMETOOLONG;
			return (-1);
		}
		path = full;
	}
	return ((flag & AT_SYMLINK_NOFOLLOW) ? lstat(path, sb) :
	    stat(path, sb));
}

/* futimens() needs a descriptor, which utimes() can't take: use the path. */
int
utimens(const char *path, const struct timespec times[2])
{
	struct timeval tv[2];

	tv[0].tv_sec = times[0].tv_sec;
	tv[0].tv_usec = times[0].tv_nsec / 1000;
	tv[1].tv_sec = times[1].tv_sec;
	tv[1].tv_usec = times[1].tv_nsec / 1000;
	return (utimes(path, tv));
}

/*
 * resolved must hold PATH_MAX bytes.  Fails if any component is missing,
 * like OpenBSD's.
 */
char *
realpath(const char *path, char *resolved)
{
	char left[PATH_MAX], next[PATH_MAX], link[PATH_MAX];
	struct stat sb;
	size_t rlen, len, prev;
	int nlinks = 0, n;
	char *p;

	if (path == NULL || resolved == NULL) {
		errno = EINVAL;
		return (NULL);
	}
	if (*path == '\0') {
		errno = ENOENT;
		return (NULL);
	}
	if (strlcpy(left, path[0] == '/' ? path + 1 : path,
	    sizeof(left)) >= sizeof(left)) {
		errno = ENAMETOOLONG;
		return (NULL);
	}
	if (path[0] == '/') {
		resolved[0] = '/';
		resolved[1] = '\0';
	} else if (getcwd(resolved, PATH_MAX) == NULL)
		return (NULL);
	rlen = strlen(resolved);

	while (left[0] != '\0') {
		if ((p = strchr(left, '/')) != NULL) {
			len = p - left;
			memcpy(next, left, len);
			next[len] = '\0';
			memmove(left, p + 1, strlen(p + 1) + 1);
		} else {
			len = strlcpy(next, left, sizeof(next));
			left[0] = '\0';
		}
		if (len == 0 || strcmp(next, ".") == 0)
			continue;
		if (strcmp(next, "..") == 0) {
			while (rlen > 1 && resolved[rlen - 1] != '/')
				rlen--;
			if (rlen > 1)
				rlen--;
			resolved[rlen] = '\0';
			continue;
		}

		prev = rlen;
		if (rlen + 1 + len >= PATH_MAX) {
			errno = ENAMETOOLONG;
			return (NULL);
		}
		if (rlen > 1)
			resolved[rlen++] = '/';
		memcpy(resolved + rlen, next, len + 1);
		rlen += len;

		if (lstat(resolved, &sb) == -1)
			return (NULL);
		if (!S_ISLNK(sb.st_mode))
			continue;

		if (++nlinks > MAXSYMLINKS) {
			errno = ELOOP;
			return (NULL);
		}
		if ((n = readlink(resolved, link, sizeof(link) - 1)) < 0)
			return (NULL);
		link[n] = '\0';
		rlen = prev;
		resolved[rlen] = '\0';
		if (link[0] == '/') {
			rlen = 1;
			resolved[1] = '\0';
		}
		if (strlcat(link, "/", sizeof(link)) >= sizeof(link) ||
		    strlcat(link, left, sizeof(link)) >= sizeof(link)) {
			errno = ENAMETOOLONG;
			return (NULL);
		}
		strlcpy(left, link, sizeof(left));
	}
	return (resolved);
}

/*
 * poll() over select(), for the single-descriptor uses in mg.  See poll.h.
 */
#include <sys/select.h>
#include "poll.h"

int
poll(struct pollfd *fds, unsigned long nfds, int timeout)
{
	fd_set rset, wset;
	struct timeval tv, *tvp = NULL;
	unsigned long i;
	int maxfd = -1, n;

	FD_ZERO(&rset);
	FD_ZERO(&wset);
	for (i = 0; i < nfds; i++) {
		fds[i].revents = 0;
		if (fds[i].fd < 0)
			continue;
		if (fds[i].fd >= FD_SETSIZE) {
			errno = EINVAL;
			return (-1);
		}
		if (fds[i].events & POLLIN)
			FD_SET(fds[i].fd, &rset);
		if (fds[i].events & POLLOUT)
			FD_SET(fds[i].fd, &wset);
		if (fds[i].fd > maxfd)
			maxfd = fds[i].fd;
	}
	if (timeout >= 0) {
		tv.tv_sec = timeout / 1000;
		tv.tv_usec = (timeout % 1000) * 1000;
		tvp = &tv;
	}
	if ((n = select(maxfd + 1, &rset, &wset, NULL, tvp)) < 0)
		return (-1);

	n = 0;
	for (i = 0; i < nfds; i++) {
		if (fds[i].fd < 0)
			continue;
		if (FD_ISSET(fds[i].fd, &rset))
			fds[i].revents |= POLLIN;
		if (FD_ISSET(fds[i].fd, &wset))
			fds[i].revents |= POLLOUT;
		if (fds[i].revents)
			n++;
	}
	return (n);
}

/*
 * termios over sgtty, see termios.h.
 */
#include "termios.h"

int
tcgetattr(int fd, struct termios *t)
{
	memset(t, 0, sizeof(*t));
	if (ioctl(fd, TIOCGETP, &t->t_sg) == -1 ||
	    ioctl(fd, TIOCGETC, &t->t_tc) == -1 ||
	    ioctl(fd, TIOCGLTC, &t->t_ltc) == -1 ||
	    ioctl(fd, TIOCLGET, &t->t_lmode) == -1)
		return (-1);

	if (!(t->t_sg.sg_flags & RAW)) {
		t->c_iflag = BRKINT | IXON;
		if (t->t_sg.sg_flags & CRMOD)
			t->c_iflag |= ICRNL;
		t->c_oflag = OPOST;
		t->c_lflag = ISIG | IEXTEN;
		if (!(t->t_sg.sg_flags & CBREAK))
			t->c_lflag |= ICANON;
		if (t->t_sg.sg_flags & ECHO)
			t->c_lflag |= ECHO;
	}
	t->c_cc[VMIN] = 1;
	t->c_cc[VTIME] = 0;
	return (0);
}

int
tcsetattr(int fd, int how, const struct termios *t)
{
	struct sgttyb sg = t->t_sg;
	int req = (how & ~TCSASOFT) == TCSAFLUSH ? TIOCSETP : TIOCSETN;

	if (t->c_lflag & ECHO)
		sg.sg_flags |= ECHO;
	else
		sg.sg_flags &= ~ECHO;
	if (!(t->c_lflag & ICANON))
		sg.sg_flags |= RAW;
	else
		sg.sg_flags &= ~RAW;
	if (ioctl(fd, req, &sg) == -1)
		return (-1);
	if (t->c_lflag & ICANON) {
		if (ioctl(fd, TIOCSETC, &t->t_tc) == -1 ||
		    ioctl(fd, TIOCSLTC, &t->t_ltc) == -1 ||
		    ioctl(fd, TIOCLSET, &t->t_lmode) == -1)
			return (-1);
	}
	return (0);
}

/* Read a line including the newline into *lineptr, growing it as needed. */
ssize_t
getline(char **lineptr, size_t *n, FILE *fp)
{
	size_t len = 0;
	char *t;
	int c;

	if (lineptr == NULL || n == NULL || fp == NULL) {
		errno = EINVAL;
		return (-1);
	}
	if (*lineptr == NULL || *n == 0) {
		if ((*lineptr = malloc(128)) == NULL)
			return (-1);
		*n = 128;
	}
	while ((c = getc(fp)) != EOF) {
		if (len + 2 > *n) {
			if ((t = realloc(*lineptr, *n * 2)) == NULL)
				return (-1);
			*lineptr = t;
			*n *= 2;
		}
		(*lineptr)[len++] = c;
		if (c == '\n')
			break;
	}
	if (len == 0)
		return (-1);	/* EOF or error, as ferror() tells */
	(*lineptr)[len] = '\0';
	return (len);
}

int
isblank(int c)
{
	return (c == ' ' || c == '\t');
}

/*
 * regcomp() and friends over the V6-style re_comp()/re_exec(), see regex.h.
 * The pattern is rewritten from the extended syntax to what re_comp()
 * takes: only "X+" needs work, and becomes "XX*".
 */
#include <regex.h>

#define RE_BUFSIZ	512

int
regcomp(regex_t *preg, const char *pattern, int cflags)
{
	char buf[RE_BUFSIZ];
	const char *p = pattern, *q;
	size_t o = 0, atom = 0, start, n;
	int have = 0;

	while (*p) {
		start = o;
		switch (*p) {
		case '[':
			q = p + 1;
			if (*q == '^')
				q++;
			if (*q == ']')
				q++;
			while (*q && *q != ']')
				q++;
			if (*q == '\0')
				return (REG_EBRACK);
			n = q + 1 - p;
			break;
		case '\\':
			if (p[1] == '\0')
				return (REG_EESCAPE);
			n = 2;
			break;
		case '(': case ')': case '{': case '}': case '?': case '|':
			return (REG_BADPAT);
		default:
			n = 1;
			break;
		}

		if (*p == '+') {
			if (!have)
				return (REG_BADRPT);
			n = o - atom;
			if (o + n + 1 >= sizeof(buf))
				return (REG_ESPACE);
			memcpy(buf + o, buf + atom, n);
			buf[o + n] = '*';
			o += n + 1;
			have = 0;
			p++;
			continue;
		}
		if (o + n >= sizeof(buf))
			return (REG_ESPACE);
		memcpy(buf + o, p, n);
		o += n;
		p += n;
		/* Only an atom can take a '+'; '^', '$' and '*' cannot. */
		have = (*buf != '\0') && buf[start] != '*' && buf[start] != '^' &&
		    buf[start] != '$';
		if (have)
			atom = start;
	}
	buf[o] = '\0';
	return (re_comp(buf) == NULL ? 0 : REG_BADPAT);
}

int
regexec(const regex_t *preg, const char *string, size_t nmatch,
    regmatch_t pmatch[], int eflags)
{
	return (re_exec(string) == 1 ? 0 : REG_NOMATCH);
}

void
regfree(regex_t *preg)
{
}

#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

static void
mg_vwarn(int useerrno, const char *fmt, va_list ap)
{
	fprintf(stderr, "mg: ");
	if (fmt != NULL) {
		vfprintf(stderr, fmt, ap);
		if (useerrno)
			fprintf(stderr, ": ");
	}
	if (useerrno)
		fprintf(stderr, "%s", strerror(errno));
	fprintf(stderr, "\n");
}

void
err(int eval, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	mg_vwarn(1, fmt, ap);
	va_end(ap);
	exit(eval);
}

void
errx(int eval, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	mg_vwarn(0, fmt, ap);
	va_end(ap);
	exit(eval);
}

void
warn(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	mg_vwarn(1, fmt, ap);
	va_end(ap);
}

void
warnx(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	mg_vwarn(0, fmt, ap);
	va_end(ap);
}

/*
 * fparseln(): from OpenBSD lib/libutil/fparseln.c v1.9 (originally NetBSD
 * fparseln.c v1.7, Copyright (c) 1997 Christos Zoulas, BSD licence).
 * Changes: fgetln() replaced by a getline() based helper.
 */
#include <util.h>
#include "fnmatch.h"

static char *
mg_fgetln(FILE *fp, size_t *len)
{
	static char *lbuf;
	static size_t lsize;
	ssize_t n;

	if ((n = getline(&lbuf, &lsize, fp)) <= 0)
		return NULL;
	*len = n;
	return lbuf;
}

static int
isescaped(const char *sp, const char *p, int esc)
{
	const char *cp;
	size_t ne;

	if (esc == '\0')
		return 1;
	for (ne = 0, cp = p; --cp >= sp && *cp == esc; ne++)
		continue;
	return (ne & 1) != 0;
}

char *
fparseln(FILE *fp, size_t *size, size_t *lineno, const char str[3], int flags)
{
	static const char dstr[3] = { '\\', '\\', '#' };
	char *buf = NULL, *ptr, *cp, esc, con, com;
	size_t s, len = 0;
	int cnt = 1;

	if (str == NULL)
		str = dstr;

	esc = str[0];
	con = str[1];
	com = str[2];

	while (cnt) {
		cnt = 0;

		if (lineno)
			(*lineno)++;

		if ((ptr = mg_fgetln(fp, &s)) == NULL)
			break;

		if (s && com) {
			for (cp = ptr; cp < ptr + s; cp++)
				if (*cp == com && !isescaped(ptr, cp, esc)) {
					s = cp - ptr;
					cnt = s == 0 && buf == NULL;
					break;
				}
		}

		if (s) {
			cp = &ptr[s - 1];
			if (*cp == '\n')
				s--;
		}

		if (s && con) {
			cp = &ptr[s - 1];
			if (*cp == con && !isescaped(ptr, cp, esc)) {
				s--;
				cnt = 1;
			}
		}

		if (s == 0 && buf != NULL)
			continue;

		if ((cp = realloc(buf, len + s + 1)) == NULL) {
			free(buf);
			return NULL;
		}
		buf = cp;

		(void) memcpy(buf + len, ptr, s);
		len += s;
		buf[len] = '\0';
	}

	if ((flags & FPARSELN_UNESCALL) != 0 && esc && buf != NULL &&
	    strchr(buf, esc) != NULL) {
		ptr = cp = buf;
		while (cp[0] != '\0') {
			int skipesc;

			while (cp[0] != '\0' && cp[0] != esc)
				*ptr++ = *cp++;
			if (cp[0] == '\0' || cp[1] == '\0')
				break;

			skipesc = 0;
			if (cp[1] == com)
				skipesc += (flags & FPARSELN_UNESCCOMM);
			if (cp[1] == con)
				skipesc += (flags & FPARSELN_UNESCCONT);
			if (cp[1] == esc)
				skipesc += (flags & FPARSELN_UNESCESC);
			if (cp[1] != com && cp[1] != con && cp[1] != esc)
				skipesc = (flags & FPARSELN_UNESCREST);

			if (skipesc)
				cp++;
			else
				*ptr++ = *cp++;
			*ptr++ = *cp++;
		}
		*ptr = '\0';
		len = strlen(buf);
	}

	if (size)
		*size = len;
	return buf;
}

size_t
strlcat(char *dst, const char *src, size_t siz)
{
	size_t dlen = 0;

	while (dlen < siz && dst[dlen] != '\0')
		dlen++;

	if (dlen == siz)
		return siz + strlen(src);
	return dlen + strlcpy(dst + dlen, src, siz - dlen);
}

/* Minimal fnmatch(): supports * ? [...] and backslash; flags are ignored. */
int
fnmatch(const char *p, const char *s, int flags)
{
	for (; *p != '\0'; p++, s++) {
		switch (*p) {
		case '?':
			if (*s == '\0')
				return FNM_NOMATCH;
			break;
		case '*':
			while (p[1] == '*')
				p++;
			if (p[1] == '\0')
				return 0;
			for (; *s != '\0'; s++)
				if (fnmatch(p + 1, s, flags) == 0)
					return 0;
			return FNM_NOMATCH;
		case '[': {
			int neg = 0, ok = 0;
			const char *q = p + 1;

			if (*s == '\0')
				return FNM_NOMATCH;
			if (*q == '!' || *q == '^') {
				neg = 1;
				q++;
			}
			for (; *q != '\0'; q++) {
				if (*q == ']' && q > p + 1 + neg)
					break;
				if (q[1] == '-' && q[2] != '\0' && q[2] != ']') {
					if (*s >= *q && *s <= q[2])
						ok = 1;
					q += 2;
				} else if (*q == *s)
					ok = 1;
			}
			if (*q == '\0') {	/* no closing bracket: literal [ */
				if (*s != '[')
					return FNM_NOMATCH;
				break;
			}
			if (ok == neg)
				return FNM_NOMATCH;
			p = q;
			break;
		}
		case '\\':
			if (p[1] != '\0')
				p++;
			/* FALLTHROUGH */
		default:
			if (*p != *s)
				return FNM_NOMATCH;
		}
	}
	return *s == '\0' ? 0 : FNM_NOMATCH;
}
