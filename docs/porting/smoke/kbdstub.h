/* The keyboard tests' stubs: see kbdstub.c. */
#include <machine/cons/ite.h>
#include <machine/cons/itekbd.h>
#include "ktest.h"

extern char input[64];
extern int ninput, bells;
extern void (*callfun)(caddr_t);
extern int calltime, untimeouts, ncallouts;
extern const struct itedisplay kbd_display;
extern const struct itefont kbd_font;

int streq(const char *a, const char *b);
void tclear(void);
void twrite(const char *s);
void tap(int code);
void checkin(const char *what, const char *expect);
