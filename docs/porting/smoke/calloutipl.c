/*
 * kern_clock.c hardclock() (D100): a callout due on a tick that
 * interrupted base priority runs at splsoftclock, level 1, not at the
 * clock's level 6.
 */
#include "ttest.h"
#include <sys/kernel.h>
#include <machine/virt/virt.h>

static int ran, sr;

void
got_signal(int sig)
{
    check("no signal", 0);
}

static void
callback(caddr_t a)
{
    sr = splhigh();
    splx(sr);
    ran = 1;
}

int
main()
{
    u_int start;

    ttest_init();
    noproc = 1;
    coutinit();
    clkstart();
    timeout(callback, 0, 2);
    start = VIRT_REG(VIRT_RTC_TICK + GF_RTC_TIME_LOW);
    spl0();
    while (! ran && VIRT_REG(VIRT_RTC_TICK + GF_RTC_TIME_LOW) - start < 200000000)
        continue;
    splhigh();
    check("fired", ran);
    check("level 1", (sr & PSL_IPL) == PSL_IPLN(IPL_SOFTCLOCK) - PSL_S);
    report("calloutipl");
}
