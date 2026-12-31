/*
 * sys/m68k/pte030.c, freeing (D104): pte_remove() unmaps one page and
 * gives back its physical address, or 0 if it was not mapped, keeping
 * the tables; pte_destroy() returns every level B and C table under the
 * given root entries to the free list and leaves the others alone.  No
 * PMMU is needed: the tables are only built.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/errno.h>
#include <sys/vmmodel.h>
#include <machine/mmu030.h>
#include <machine/vm_page.h>
#include <machine/pte030.h>
#include "ktest.h"

#define P0              (USER_DATA_END + 0x10000)

static u_int root[NTE] __attribute__((aligned(16)));

int
main(void)
{
    u_int nfree, *c;

    startup();
    vm_page_add(P0, P0 + NBPG);

    /* Take the page into tables, then count from there. */
    pte_free(pte_alloc());
    nfree = pte_nfree;

    /* A 7: B 2 C 0, B 4 C 0; A 9: B 0 C 0.  Five tables. */
    check("enter", pte_enter(root, 0x07080000, 0x00123000, 0) == 0 &&
        pte_enter(root, 0x070bf000, 0x00456000, PG_WP) == 0 &&
        pte_enter(root, 0x07100000, 0x00789000, 0) == 0 &&
        pte_enter(root, 0x09000000, 0x00abc000, 0) == 0);
    check("tables taken", pte_nfree == nfree - 5);

    check("remove gives the pa", pte_remove(root, 0x070bf123) == 0x00456000);
    c = pte_find(root, 0x070bf000);
    check("unmapped, tables kept", c != 0 && *c == DT_INVALID && pte_nfree == nfree - 5);
    check("neighbour kept", *pte_find(root, 0x07080000) == 0x00123001);
    check("remove again", pte_remove(root, 0x070bf000) == 0);
    check("remove without tables", pte_remove(root, 0x07200000) == 0 &&
        pte_remove(root, 0x08000000) == 0);

    /* The first 8 entries: A 7's three tables, not A 9's. */
    pte_destroy(root, 8);
    check("destroy frees its tables", pte_nfree == nfree - 2);
    check("destroyed entries invalid", root[7] == DT_INVALID);
    check("others kept", *pte_find(root, 0x09000000) == 0x00abc001);

    pte_destroy(root, NTE);
    check("all tables back", pte_nfree == nfree && root[9] == DT_INVALID);

    report("ptefree");
    return 0;
}
