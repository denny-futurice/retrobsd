/*
 * resettodr() (sys/m68k/virt/clock.c): the time written to RTC 2 reads
 * back through inittodr().
 */
#include "ttest.h"
#include <sys/kernel.h>

#define SEC     1000000000

void
got_signal(int sig)
{
    check("no signal", 0);
}

int
main()
{
    ttest_init();
    time.tv_sec = SEC;
    time.tv_usec = 250000;
    resettodr();

    time.tv_sec = 0;
    time.tv_usec = 0;
    inittodr(SEC - 1000);
    check("sec", time.tv_sec == SEC);
    check("usec", time.tv_usec >= 250000 && time.tv_usec < 260000);
    report("settodr");
}
