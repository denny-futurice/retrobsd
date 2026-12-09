/*
 * An enabled FPU exception (divide by zero) is taken at the next FPU
 * instruction as a pre-instruction exception: vector 50, format $0, the PC
 * of that instruction (MC68881UM 5.1, MC68030UM table 8-6).
 */
#include "uae.h"

extern char fpe_next[];

static void divz(void)
{
    __asm__ volatile("fmove.l #0x400,%%fpcr\n\t"   /* DZ enabled */
                     "fmove.l #1,%%fp0\n\t"
                     "fdiv.l #0,%%fp0\n\t"
                     "fpe_next:\tfnop" ::: "fp0");
}

void start(void)
{
    const char *n = "uae-fpe";
    static const unsigned long null = 0;
    int v = probe(divz);

    __asm__ volatile("frestore %0" :: "m"(null));   /* FPU reset */
    if (v != 50)
        fail(n, "vector", v);
    else if (FRAME_FORMAT() != 0)
        fail(n, "frame format", FRAME_FORMAT());
    else if (FRAME_PC() != (unsigned long)fpe_next)
        fail(n, "PC", FRAME_PC());
    else
        result = "uae-fpe ok";
}
