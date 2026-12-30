/*
 * Minimal POSIX regex for mg's interpreter on 2.11BSD, which only has the
 * V6 ed-style re_comp()/re_exec().  This shadows <regex.h> (the Makefile
 * puts -I. first); regcomp() and regexec() are in compat.c.
 *
 * Supported: ^ $ . * + [...] and \x.  Anything else special in an extended
 * regex ( ) { } ? | is rejected by regcomp().  No match offsets are returned
 * and the compiled pattern is global, so regexec() uses the last regcomp().
 * The regexp search commands (REGEX in re_search.c) need more than this and
 * are not built.
 */
#ifndef _REGEX_H
#define _REGEX_H

#include <stddef.h>

typedef struct {
	int	re_unused;
} regex_t;

typedef struct {
	int	rm_so;
	int	rm_eo;
} regmatch_t;

#define REG_EXTENDED	0x01

#define REG_NOMATCH	1
#define REG_BADPAT	2
#define REG_EBRACK	3
#define REG_EESCAPE	4
#define REG_BADRPT	5
#define REG_ESPACE	6

char *re_comp(const char *regex);
int re_exec(const char *string);

int regcomp(regex_t *preg, const char *pattern, int cflags);
int regexec(const regex_t *preg, const char *string, size_t nmatch,
    regmatch_t pmatch[], int eflags);
void regfree(regex_t *preg);

#endif /* _REGEX_H */
