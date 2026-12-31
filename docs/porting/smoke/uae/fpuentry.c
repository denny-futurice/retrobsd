/*
 * A pending FPU exception's handler runs from its first instruction
 * (MC68030UM 8.1, MC68881UM 6.1.6).  WinUAE starts it at its second word
 * on a 68020/68030 with a 68881/68882 in its prefetch modes
 * (docs/porting/winuae-fpu-exception-bug.md, D98); the test reports that
 * as a known bug, which run.sh shows as SKIP.
 *
 * Two handlers of four one-word instructions, setting d1-d4 to 1-4, then
 * an absolute jump back: trap #0 as a control, and vector 50, an enabled
 * divide by zero taken at the next FPU instruction.  They run from a RAM
 * copy of the vector table.
 */
#include "uae.h"

unsigned long fe_saved_sp, fe_markers;
static unsigned long table[256];

void fe_trap(void), fe_fpe(void), fe_trap_handler(void), fe_fpe_handler(void);

/* fe_markers = d1-d4 as the nibbles 0xd1d2d3d4. */
#define MARKERS \
    "   lsl.l   #4,%d1\n" \
    "   or.l    %d2,%d1\n" \
    "   lsl.l   #4,%d1\n" \
    "   or.l    %d3,%d1\n" \
    "   lsl.l   #4,%d1\n" \
    "   or.l    %d4,%d1\n" \
    "   move.l  %d1,fe_markers\n" \
    "   movem.l (%sp)+,%d2-%d4\n" \
    "   rts\n"

#define CLEAR \
    "   movem.l %d2-%d4,-(%sp)\n" \
    "   move.l  %sp,fe_saved_sp\n" \
    "   moveq   #0,%d1\n" \
    "   moveq   #0,%d2\n" \
    "   moveq   #0,%d3\n" \
    "   moveq   #0,%d4\n"

#define HANDLER(back) \
    "   moveq   #1,%d1\n"             /* the handler's first word */ \
    "   moveq   #2,%d2\n" \
    "   moveq   #3,%d3\n" \
    "   moveq   #4,%d4\n" \
    "   move.l  fe_saved_sp,%sp\n" \
    "   jmp     (" back ").l\n"

__asm__(
"   .text\n"
"fe_trap:\n" CLEAR
"   trap    #0\n"
"fe_trap_back:\n" MARKERS
"fe_trap_handler:\n" HANDLER("fe_trap_back")
"fe_fpe:\n" CLEAR
"   fmove.l #0x400,%fpcr\n"           /* DZ enabled */
"   fmove.l #1,%fp0\n"
"   fdiv.l  #0,%fp0\n"
"   fnop\n"                           /* vector 50 is taken here */
"fe_fpe_back:\n"
"   clr.l   -(%sp)\n"
"   frestore (%sp)+\n"                /* FPU reset */
MARKERS
"fe_fpe_handler:\n" HANDLER("fe_fpe_back"));

void start(void)
{
    const char *n = "uae-fpuentry";
    unsigned long *vbr, control;
    int i;

    __asm__ volatile("movec %%vbr,%0" : "=r"(vbr));
    for (i = 0; i < 256; i++)
        table[i] = vbr[i];
    table[32] = (unsigned long)fe_trap_handler;
    table[50] = (unsigned long)fe_fpe_handler;
    __asm__ volatile("movec %0,%%vbr" :: "r"(table));
    fe_trap();
    control = fe_markers;
    fe_fpe();
    __asm__ volatile("movec %0,%%vbr" :: "r"(vbr));
    if (control != 0x1234)
        fail(n, "trap #0 handler markers", control);
    else if (fe_markers == 0x0234)
        result = "uae-fpuentry known bug: WinUAE starts the FPU exception "
                 "handler at its second word";
    else if (fe_markers != 0x1234)
        fail(n, "FPU exception handler markers", fe_markers);
    else
        result = "uae-fpuentry ok";
}
