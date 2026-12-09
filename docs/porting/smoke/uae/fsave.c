/*
 * FSAVE after a null FRESTORE saves a null frame (version 0, the size
 * undefined: WinUAE keeps $18); after an FPU instruction
 * an MC68881 idle frame: a non-zero version and the size $18, 28 bytes in
 * all, which FRESTORE takes back (MC68881UM 6.4.2).
 */
#include "uae.h"

void start(void)
{
    const char *n = "uae-fsave";
    static const unsigned long null = 0;
    unsigned long frame[64];
    unsigned long first;
    long size;

    __asm__ volatile("frestore %1\n\tfsave %0" : "=m"(frame) : "m"(null));
    if (frame[0] >> 24 != 0) {    /* version 0; the size is undefined */
        fail(n, "null frame", frame[0]);
        return;
    }
    __asm__ volatile("fmove.l #3,%%fp1\n\t"
                     "fsave -(%%sp)\n\t"
                     "move.l (%%sp),%0\n\t"
                     "move.l %%sp,%1\n\t"
                     "frestore (%%sp)+\n\t"
                     "sub.l %%sp,%1\n\t"
                     "neg.l %1"
                     : "=&d"(first), "=&d"(size) :: "fp1", "memory");
    if ((first >> 24) == 0 || (first >> 16 & 0xff) != 0x18)
        fail(n, "idle frame", first);
    else if (size != 28)
        fail(n, "frame size", size);
    else
        result = "uae-fsave ok";
}
