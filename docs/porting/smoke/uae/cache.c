/*
 * 68030 caches as the kernel uses them (D99, MC68030UM 6.1): the data
 * cache tags lines with the function code, so with write allocation off
 * a user read after a supervisor write to the same address is stale, and
 * with it on the write replaces or invalidates the user's line (6.1.2.1).
 * The instruction cache keeps old code after a data write until CI.
 * Needs WinUAE's data cache (cpu_data_cache) and its MMU model.
 */
#include "uae.h"
#include "cache.h"

void start(void)
{
    unsigned long v;

    if ((v = alias(CACR_ED, 0)) != 1)
        fail("uae-cache", "no WA, long: user read not stale", v);
    else if ((v = alias(CACR_ED | CACR_WA, 0)) != 2)
        fail("uae-cache", "WA, long: user read", v);
    else if ((v = alias(CACR_ED | CACR_WA, 1)) != 0x00020001)
        fail("uae-cache", "WA, word: user read", v);
    else if ((v = icache()) != 0x00020001)
        fail("uae-cache", "icache: after CI << 16 | before", v);
    else
        result = "uae-cache ok";
}
