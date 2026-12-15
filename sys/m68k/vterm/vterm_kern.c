/*
 * Kernel support for libvterm (D86): the C library calls it makes that
 * the kernel lacks.  See shim/vterm_shim.h for the names.
 *
 * libvterm allocates through the allocator the ite driver passes to
 * vterm_build(), never through malloc(); and only the screen layer,
 * which is not built, has vterm_screen_free().  Both are here to link
 * and panic if reached.
 */
#include "vterm_shim.h"
#include "vterm.h"

void panic(char *msg);

void *
memmove(void *dst0, const void *src0, size_t n)
{
    unsigned char *dst = dst0;
    const unsigned char *src = src0;

    if (dst < src) {
        while (n--)
            *dst++ = *src++;
    } else if (dst > src) {
        dst += n;
        src += n;
        while (n--)
            *--dst = *--src;
    }
    return dst0;
}

void *
memset(void *dst0, int c, size_t n)
{
    unsigned char *dst = dst0;

    while (n--)
        *dst++ = c;
    return dst0;
}

char *
strncpy(char *dst, const char *src, size_t n)
{
    char *d = dst;

    while (n > 0 && *src) {
        *d++ = *src++;
        n--;
    }
    while (n-- > 0)
        *d++ = 0;
    return dst;
}

int
abs(int i)
{
    return i < 0 ? -i : i;
}

void *
malloc(size_t size)
{
    panic("vterm: malloc");
    return 0;
}

void
free(void *ptr)
{
    panic("vterm: free");
}

void
exit(int status)
{
    panic("vterm: exit");
    for (;;)
        continue;
}

void
abort(void)
{
    panic("vterm: abort");
    for (;;)
        continue;
}

int
fprintf(FILE *f, const char *fmt, ...)
{
    return 0;
}

void
vterm_screen_free(VTermScreen *screen)
{
    panic("vterm: screen");
}

/*
 * vsnprintf() for libvterm's replies and its sprintf output calls:
 * %d, %u, %x, %X, %c, %s and %%, with the flag 0, a width, a precision
 * (digits or *) and the length l.  It returns the length the whole
 * output needs, as C99 does, and libvterm checks it against the size.
 */
struct out {
    char *buf;
    size_t size, len;
};

static void
put(struct out *o, int c)
{
    if (o->len + 1 < o->size)
        o->buf[o->len] = c;
    o->len++;
}

int
vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
    struct out o = { buf, size, 0 };
    char num[12];
    const char *s;
    unsigned long u;
    int c, zero, width, prec, len, neg, base, upper;

    while ((c = *fmt++) != 0) {
        if (c != '%') {
            put(&o, c);
            continue;
        }
        zero = width = neg = upper = 0;
        prec = -1;
        if (*fmt == '0') {
            zero = 1;
            fmt++;
        }
        while (*fmt >= '0' && *fmt <= '9')
            width = width * 10 + *fmt++ - '0';
        if (*fmt == '.') {
            fmt++;
            if (*fmt == '*') {
                prec = va_arg(ap, int);
                fmt++;
            } else {
                prec = 0;
                while (*fmt >= '0' && *fmt <= '9')
                    prec = prec * 10 + *fmt++ - '0';
            }
        }
        if (*fmt == 'l')
            fmt++;
        switch (c = *fmt++) {
        case 'd':
        case 'u':
        case 'x':
        case 'X':
            /* long and int are both 32 bits on m68k. */
            u = va_arg(ap, unsigned long);
            if (c == 'd' && (long) u < 0) {
                neg = 1;
                u = -(long) u;
            }
            base = (c == 'x' || c == 'X') ? 16 : 10;
            upper = c == 'X';
            len = 0;
            do {
                num[len++] = (upper ? "0123456789ABCDEF" : "0123456789abcdef")[u % base];
                u /= base;
            } while (u != 0);
            if (neg && zero)
                put(&o, '-');
            for (width -= len + neg; width > 0; width--)
                put(&o, zero ? '0' : ' ');
            if (neg && ! zero)
                put(&o, '-');
            while (len > 0)
                put(&o, num[--len]);
            break;
        case 'c':
            put(&o, va_arg(ap, int));
            break;
        case 's':
            s = va_arg(ap, const char *);
            for (len = 0; s[len] && (prec < 0 || len < prec); len++)
                continue;
            for (width -= len; width > 0; width--)
                put(&o, ' ');
            while (len-- > 0)
                put(&o, *s++);
            break;
        case 0:
            fmt--;
            break;
        default:
            put(&o, c);
            break;
        }
    }
    if (size > 0)
        buf[o.len < size ? o.len : size - 1] = 0;
    return o.len;
}

int
snprintf(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return n;
}
