/*
 * On the A3000, with Fat Gary's bus timeout in bus error mode (bit 7 of
 * 0xde0001, the Gary specification), an access to nothing gives a bus error
 * (vector 2) with the fault in the frame: the SSW has DF, RW for a read and
 * the long size, and the fault address and, for a write, the data output
 * buffer are filled in (MC68030UM 8.2.1, table 8-6).
 */
#include "uae.h"

#define NOTHING 0xd00000

static void rd(void)
{
    __asm__ volatile("tst.l %0" ::"m"(*(volatile long *)NOTHING));
}

static void wr(void)
{
    *(volatile long *)NOTHING = 0x12345678;
}

static int check(const char *n, int v, int read)
{
    unsigned ssw = FRAME_SSW();

    if (v != 2)
        fail(n, read ? "read: vector" : "write: vector", v);
    else if (FRAME_FORMAT() != 0xa && FRAME_FORMAT() != 0xb)
        fail(n, "frame format", FRAME_FORMAT());
    else if (!(ssw & SSW_DF) || !(ssw & SSW_RW) != !read || (ssw & SSW_SIZE) ||
             (ssw & SSW_FCMASK) != 5)
        fail(n, read ? "read: SSW" : "write: SSW", ssw);
    else if (FRAME_FAULT() != NOTHING)
        fail(n, "fault address", FRAME_FAULT());
    else if (!read && FRAME_DOB() != 0x12345678)
        fail(n, "data output buffer", FRAME_DOB());
    else
        return 1;
    return 0;
}

void start(void)
{
    const char *n = "uae-buserr";

    *(volatile unsigned char *)0xde0001 = 0x80;
    if (check(n, probe(rd), 1) && check(n, probe(wr), 0))
        result = "uae-buserr ok";
}
