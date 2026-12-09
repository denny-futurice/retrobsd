/*
 * RTE of a frame with a format the 68030 does not have ($F) gives a format
 * error: vector 14, format $0, the PC of the RTE (MC68030UM table 8-6).
 */
#include "uae.h"

extern char fmterr_rte[];

static void bad_rte(void)
{
    __asm__ volatile("move.w #0xf000,-(%sp)\n\t"
                     "pea 0\n\t"
                     "move.w %sr,-(%sp)\n"
                     "fmterr_rte:\trte");
}

void start(void)
{
    const char *n = "uae-fmterr";
    int v = probe(bad_rte);

    if (v != 14)
        fail(n, "vector", v);
    else if (FRAME_FORMAT() != 0)
        fail(n, "frame format", FRAME_FORMAT());
    else if (FRAME_PC() != (unsigned long)fmterr_rte)
        fail(n, "PC", FRAME_PC());
    else
        result = "uae-fmterr ok";
}
