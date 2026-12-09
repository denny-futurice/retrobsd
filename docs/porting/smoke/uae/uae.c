/* WinUAE tests: the result string GDB prints. */
#include "uae.h"

const char *volatile result;

static char buf[96];

/* result = "<name>: <what> 0x<value>" */
void fail(const char *name, const char *what, unsigned long value)
{
    char *p = buf;
    int i;

    while (*name)
        *p++ = *name++;
    *p++ = ':';
    *p++ = ' ';
    while (*what && p < buf + sizeof buf - 12)
        *p++ = *what++;
    *p++ = ' ';
    *p++ = '0';
    *p++ = 'x';
    for (i = 28; i >= 0; i -= 4)
        *p++ = "0123456789abcdef"[(value >> i) & 15];
    *p = 0;
    result = buf;
}
