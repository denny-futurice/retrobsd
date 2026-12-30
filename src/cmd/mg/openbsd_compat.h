/* openbsd_compat.h */
#ifndef OPENBSD_COMPAT_H
#define OPENBSD_COMPAT_H
    

#include <stddef.h>
#include <stdio.h>
#include <stdarg.h>
#include <strings.h>



#ifndef TCSASOFT
#define TCSASOFT 0
#endif

#ifndef DEFFILEMODE
#define DEFFILEMODE 0666
#endif

#define PATH_MAX 1024
#define LOGIN_NAME_MAX 1024
#define ISPATHSEPARATOR(x) (x == '/')

char *basename(char *path);
char *dirname(char *path);

/* snprintf.c provides these under rpl_ names. */
#define snprintf rpl_snprintf
#define vsnprintf rpl_vsnprintf
#define asprintf rpl_asprintf
#define vasprintf rpl_vasprintf
int rpl_snprintf(char *str, size_t size, const char *format, ...);
int rpl_vsnprintf(char *str, size_t size, const char *format, va_list ap);
int rpl_asprintf(char **ret, const char *format, ...);
int rpl_vasprintf(char **ret, const char *format, va_list ap);

void *reallocarray(void *optr, size_t nmemb, size_t size);
void * recallocarray(void *ptr, size_t oldnmemb, size_t newnmemb, size_t size);
size_t strlcpy(char *dst, const char *src, size_t dsize);
size_t strlcat(char *dst, const char *src, size_t dsize);
long strtonum(const char *numstr, long minval, long maxval,
    const char **errstrp);
char *strdup(const char *str);
char *strndup (const char *s, size_t n);

char *getcwd(char *buf, size_t size);
    
#define pledge(promises, execpromises) (0)
#define unveil(path, permissions) (0)

/* terminfo emulation over termcap, see compat.c */
extern char *bell, *cursor_address, *cursor_up, *clr_eol, *clr_eos;
extern char *change_scroll_region, *scroll_forward, *scroll_reverse;
extern char *parm_down_cursor, *parm_insert_line, *parm_delete_line;
extern char *insert_line, *delete_line;
extern char *enter_ca_mode, *exit_ca_mode, *keypad_xmit, *keypad_local;
extern char *enter_standout_mode, *exit_standout_mode;
extern char *key_left, *key_right, *key_up, *key_down, *key_beg, *key_home;
extern char *key_end, *key_npage, *key_ppage, *key_ic, *key_dc;
extern int lines, columns, magic_cookie_glitch;
int setupterm(const char *term, int fd, int *errret);

/*
 * Directory and *at() emulation over 2.11BSD's <sys/dir.h>, see compat.c.
 * 2.11BSD has no d_type, so mg_readdir() always reports DT_UNKNOWN and the
 * caller falls back to stat().
 */
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/dir.h>

#define DT_UNKNOWN	0
#define DT_DIR		4
#define DT_LNK		10

struct dirent {
	ino_t		d_ino;
	unsigned char	d_type;
	char		d_name[MAXNAMLEN + 1];
};

#define opendir		mg_opendir
#define readdir		mg_readdir
#define closedir	mg_closedir
DIR *mg_opendir(const char *path);
struct dirent *mg_readdir(DIR *dirp);
void mg_closedir(DIR *dirp);

#define AT_FDCWD		(-100)
#define AT_SYMLINK_NOFOLLOW	1
int fstatat(int fd, const char *path, struct stat *sb, int flag);

struct timespec;
int utimens(const char *path, const struct timespec times[2]);
char *realpath(const char *path, char *resolved);

/* POSIX.1-2008 getline() and C99 isblank(), missing from 2.11BSD's libc. */
ssize_t getline(char **lineptr, size_t *n, FILE *fp);
int isblank(int c);

#endif /* OPENBSD_COMPAT_H */
