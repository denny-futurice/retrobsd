/*
 * With the PMMU on, an access through an invalid descriptor gives a bus
 * error (vector 2) with a data fault in the SSW and the logical address in
 * the frame, and PTEST reports it invalid in the MMUSR (MC68030UM 9.5,
 * 9.6, 8.2.1).  TT0 maps the low 16 MB, where the test runs, transparently.
 */
#include "uae.h"

#define UNMAPPED 0x08000000
#define MMUSR_I 0x0400

static unsigned long table[256] __attribute__((aligned(16)));  /* all invalid */
static unsigned long crp[2] = { 0x7fff0002, (unsigned long)table };
static const unsigned long tt0 = 0x00008107;   /* 0x00xxxxxx, all FCs */
static const unsigned long tc = 0x80c08c00;    /* E, 4K pages, TIA 8, TIB 12 */

static void rd(void)
{
    __asm__ volatile("tst.l %0" ::"m"(*(volatile long *)UNMAPPED));
}

void start(void)
{
    const char *n = "uae-pmmu";
    unsigned short mmusr;
    unsigned ssw;
    int v;

    __asm__ volatile("pmove %0,%%crp\n\tpmove %1,%%tt0\n\tpmove %2,%%tc"
                     :: "m"(crp), "m"(tt0), "m"(tc));
    v = probe(rd);
    ssw = FRAME_SSW();
    __asm__ volatile("ptestr #5,%1,#7\n\tpmove %%psr,%0"
                     : "=m"(mmusr) : "m"(*(volatile long *)UNMAPPED));
    if (v != 2)
        fail(n, "vector", v);
    else if (FRAME_FORMAT() != 0xa && FRAME_FORMAT() != 0xb)
        fail(n, "frame format", FRAME_FORMAT());
    else if (!(ssw & SSW_DF) || !(ssw & SSW_RW) || (ssw & SSW_FCMASK) != 5)
        fail(n, "SSW", ssw);
    else if (FRAME_FAULT() != UNMAPPED)
        fail(n, "fault address", FRAME_FAULT());
    else if (!(mmusr & MMUSR_I))
        fail(n, "MMUSR", mmusr);
    else
        result = "uae-pmmu ok";
}
