/* Minimal <err.h> for RetroBSD; implemented in compat.c. */
#ifndef MG_ERR_H
#define MG_ERR_H

void err(int, const char *, ...);
void errx(int, const char *, ...);
void warn(const char *, ...);
void warnx(const char *, ...);

#endif
