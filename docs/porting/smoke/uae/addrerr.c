/*
 * An instruction fetch from an odd address gives an address error (vector
 * 3) with a bus fault frame, format $A or $B, and no fault bits (FB, FC)
 * in the SSW (MC68030UM 8.1.3, 8.2.1).  The manual also sets the rerun
 * bit RC, with or without RB; WinUAE does not (its "partially implemented"
 * 68020/030 odd PC address error in newcpu.cpp fills in a data read SSW
 * instead), so RC is not checked.  The kernel only needs the vector and
 * the format to post SIGBUS (D26).
 */
#include "uae.h"

static void jump_odd(void)
{
    __asm__ volatile("lea 1f+1,%%a0\n\tjmp (%%a0)\n1:\tnop\n\tnop" ::: "a0");
}

void start(void)
{
    const char *n = "uae-addrerr";
    int v = probe(jump_odd);
    unsigned ssw = FRAME_SSW();

    if (v != 3)
        fail(n, "vector", v);
    else if (FRAME_FORMAT() != 0xa && FRAME_FORMAT() != 0xb)
        fail(n, "frame format", FRAME_FORMAT());
    else if (ssw & (SSW_FC | SSW_FB))
        fail(n, "SSW", ssw);
    else
        result = "uae-addrerr ok";
}
