/*
 * machparam.h spl (D100): the named levels only raise the interrupt
 * level and return the previous status register, splx() sets it back,
 * spl0() lowers.  virt's map: splbio = spltty = 5, splclock 6.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include "ktest.h"

#define IPL(sr) (((sr) >> 8) & 7)

int main(void)
{
    int s, t;

    spl0();
    s = spltty();
    check("spltty from 0", IPL(s) == 0 && IPL(splclock()) == IPL_TTY);
    t = spltty();
    check("spltty below splclock", IPL(t) == IPL_CLOCK && IPL(splbio()) == IPL_CLOCK);
    splx(t);
    check("splx back to splclock", IPL(splsoftclock()) == IPL_CLOCK);
    splx(s);
    check("splx back to 0", IPL(splbio()) == 0);
    check("splbio", IPL(splhigh()) == IPL_BIO);
    check("splhigh", IPL(spl0()) == 7);
    check("spl0", IPL(spllowersoftclock()) == 0);
    check("spllowersoftclock", IPL(splsoftclock()) == IPL_SOFTCLOCK);
    check("virt map", IPL_BIO == 5 && IPL_TTY == 5 && IPL_CLOCK == 6);
    report("splraise");
    return 0;
}
