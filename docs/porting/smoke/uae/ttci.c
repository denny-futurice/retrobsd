/*
 * A transparent translation register with CI inhibits both caches, with
 * translation off (MC68030UM 9.3, 9.7.3): the A3000 kernel's TT1 over
 * the low 16 MB (startup.S, D99).  Here TT1 covers the fast RAM at
 * 0x07000000 and the checks of uae-cache, which go stale when cached,
 * must not.  WinUAE ignores CI in TT0/TT1 for memory accesses; the test
 * reports that as a known bug, which run.sh shows as SKIP.
 */
#include "uae.h"
#include "cache.h"

#define TT1_CI 0x07008507               /* base 0x07, E, CI, RWM, any FC */

void start(void)
{
    unsigned long d, i;

    set_tt1(TT1_CI);
    d = alias(CACR_ED, 0);
    i = icache();
    set_tt1(0);
    if (d == 2 && i == 0x00020002)
        result = "uae-ttci ok";
    else if (d == 1 && i == 0x00020001)
        result = "uae-ttci known bug: WinUAE ignores the CI bit of TT0/TT1";
    else
        fail("uae-ttci", "data << 16 | code", d << 16 | (i & 0xffff));
}
