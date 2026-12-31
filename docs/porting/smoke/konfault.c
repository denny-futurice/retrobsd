/*
 * Kernel bus error in a user access routine (sys/m68k/trap.c, D105), on
 * a hand-built format B frame since QEMU's 68030 raises none (D25): a
 * data fault in user data space (FC 1) with u.u_onfault set resumes
 * there, with the frame cut to format 0, so the kernel stack is back
 * where it was, and u_onfault cleared.
 */
#include "ttest.h"

extern char onfault_resume[];
__asm__ (
"       .text\n"
"       .globl  onfault_resume\n"
"onfault_resume:\n"
"       move.l  %sp, -(%sp)\n"
"       jsr     resumed\n");

void
got_signal(int sig)
{
    check("no signal", 0);
}

void
resumed(u_int sp)
{
    u_short sr;

    __asm__ volatile ("move.w %%sr, %0" : "=d" (sr));
    check("kernel sp", sp == fake_ssp);
    check("supervisor, as before", (sr & 0x2700) == 0x2700);
    check("u_onfault cleared", u.u_onfault == 0);
    report("konfault");
}

int
main()
{
    static struct hwframe f;

    ttest_init();
    u.u_onfault = (u_int) onfault_resume;
    f.sr = 0x2700;                      /* kernel mode */
    f.pc = 0x1234;
    f.fmtvec = 0xB000 | 2 * 4;
    f.u.fB.f_ssw = SSW_DF | SSW_RW | FC_UDATA;
    f.u.fB.f_dcfa = 0x00dead00;
    fake_trap(&f, FMTBSIZE);
    return 0;
}
