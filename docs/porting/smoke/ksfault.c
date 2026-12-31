/*
 * Kernel bus error in supervisor data space (sys/m68k/trap.c, D105), on
 * a hand-built format B frame: not a user access routine's fault, so it
 * panics even with u.u_onfault set.
 */
#include "ttest.h"

void
got_signal(int sig)
{
    kputs("ksfault FAIL signal\n");
}

int
main()
{
    static struct hwframe f;

    ttest_init();
    u.u_onfault = 0x1234;
    f.sr = 0x2700;                      /* kernel mode */
    f.pc = 0x1234;
    f.fmtvec = 0xB000 | 2 * 4;
    f.u.fB.f_ssw = SSW_DF | SSW_RW | FC_SDATA;
    f.u.fB.f_dcfa = 0x00dead00;
    fake_trap(&f, FMTBSIZE);
    return 0;
}
