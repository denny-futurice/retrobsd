/*
 * sys/m68k/vm_page.c, the PMMU model's page pool (D103): only whole pages
 * of a range go in, untouched outside it; pages come out lowest first in
 * the order their ranges were added, freed pages first and last freed
 * first; an empty pool gives 0.  The pages are QEMU RAM above the user
 * window, which nothing else uses here.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/vmmodel.h>
#include <machine/vm_page.h>
#include "ktest.h"

#define P0              (USER_DATA_END + 0x10000)
#define Q0              (USER_DATA_END + 0x40000)
#define WORD(pa)        (*(volatile u_int *) (pa))

int
main(void)
{
    u_int a, b, c;

    startup();
    check("empty at first", vm_page_nfree == 0 && vm_page_alloc() == 0);

    /* Only the three whole pages of the range, and nothing outside. */
    WORD(P0) = 0x5a5a5a5a;
    WORD(P0 + 4 * NBPG) = 0xa5a5a5a5;
    vm_page_add(P0 + 0x800, P0 + 4 * NBPG + 0x100);
    check("three whole pages", vm_page_nfree == 3);
    check("partial pages untouched",
        WORD(P0) == 0x5a5a5a5a && WORD(P0 + 4 * NBPG) == 0xa5a5a5a5);
    vm_page_add(Q0, Q0);
    check("empty range adds nothing", vm_page_nfree == 3);

    a = vm_page_alloc();
    b = vm_page_alloc();
    c = vm_page_alloc();
    check("lowest first", a == P0 + NBPG && b == P0 + 2 * NBPG && c == P0 + 3 * NBPG);
    check("then empty", vm_page_alloc() == 0 && vm_page_nfree == 0);

    /* Freed pages come back last freed first. */
    vm_page_free(b);
    vm_page_free(a);
    check("two freed", vm_page_nfree == 2);
    check("last freed first", vm_page_alloc() == a && vm_page_alloc() == b);
    check("empty again", vm_page_alloc() == 0);

    /* A range added later comes after the pages already there. */
    vm_page_free(c);
    vm_page_add(Q0, Q0 + 2 * NBPG);
    check("freed page and new range", vm_page_nfree == 3);
    a = vm_page_alloc();
    b = vm_page_alloc();
    c = vm_page_alloc();
    check("in order", a == P0 + 3 * NBPG && b == Q0 && c == Q0 + NBPG);
    check("empty at the end", vm_page_alloc() == 0 && vm_page_nfree == 0);

    report("pagepool");
    return 0;
}
