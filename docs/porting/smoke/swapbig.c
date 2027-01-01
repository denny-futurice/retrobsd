/*
 * faulttest's swapexec check execs this on the PMMU kernel (D109): a bss
 * of 7.5 MB, more than the free pages while faulttest and its child hold
 * 4.5 MB each, so the exec swaps the process out at its new size and it
 * comes back with its pages.  Exits 0 if the bss read zeroes, every page
 * kept what was written to it, and the exec did swap (ru_nswap), else 1,
 * 2 or 3.
 */
#include <sys/time.h>
#include <sys/resource.h>

#define BIG     ((15 << 20) / 2)

static int big[BIG / 4];

int
main(void)
{
    struct rusage ru;
    int i;

    for (i = 0; i < BIG / 4; i += 1024)
        if (big[i] != 0 || big[i + 1023] != 0)
            return 1;
    for (i = 0; i < BIG / 4; i += 1024)
        big[i] = i;
    for (i = 0; i < BIG / 4; i += 1024)
        if (big[i] != i)
            return 2;
    if (getrusage(RUSAGE_SELF, &ru) != 0 || ru.ru_nswap == 0)
        return 3;
    return 0;
}
