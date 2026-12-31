/*
 * sys/m68k/pte030.c, the PMMU model's tables (D103): pte_enter() builds
 * the level B and C tables a mapping needs from the table allocator, and
 * the descriptors match ones computed by hand for 4 KB pages and index
 * widths 8/6/6 (MC68030UM 9.5); tables come cleared, 16 to a pool page,
 * seeded tables first; with no table to be had pte_enter() gives ENOMEM
 * and maps nothing.  No PMMU is needed: the tables are only built.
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

static u_int root[NTE_A] __attribute__((aligned(16)));
static u_int seed[2][NTE] __attribute__((aligned(16)));

/* The table a valid table descriptor points to, or 0. */
static u_int *
table(u_int d)
{
    return (d & DT_MASK) == DT_TABLE4 ? (u_int *) (d & TBL_ADDR) : 0;
}

static int
nvalid(const u_int *t, int n)
{
    int i, v = 0;

    for (i = 0; i < n; i++)
        if ((t[i] & DT_MASK) != DT_INVALID)
            v++;
    return v;
}

static int
inpool(const u_int *t)
{
    return (u_int) t >= P0 && (u_int) t < P0 + NBPG && ((u_int) t & (TBLSIZE - 1)) == 0;
}

int
main(void)
{
    u_int *b, *c, *c2, *t;
    int i;

    startup();

    /* One pool page, dirty, so that clearing shows. */
    for (i = 0; i < NBPG / 4; i++)
        ((u_int *) P0)[i] = 0xffffffff;
    vm_page_add(P0, P0 + NBPG);

    /* 0x07080000: level A index 7, B 2, C 0. */
    check("enter text page", pte_enter(root, 0x07080000, 0x00123000, 0) == 0);
    check("page taken for tables", vm_page_nfree == 0 && pte_nfree == NBPG / TBLSIZE - 2);
    b = table(root[7]);
    c = b ? table(b[2]) : 0;
    check("level A to B", b != 0 && inpool(b));
    check("level B to C", c != 0 && inpool(c) && c != b);
    check("page descriptor", c && c[0] == 0x00123001);

    /* 0x070bf000: same tables, C index 63, write protected. */
    check("enter stack page", pte_enter(root, 0x070bf000, 0x00456000, PG_WP) == 0);
    check("same tables", pte_nfree == NBPG / TBLSIZE - 2 && c && c[63] == 0x00456005);

    /* 0x07100000: B index 4, a new C table; cache inhibited. */
    check("enter in a new level C", pte_enter(root, 0x07100000, 0x00789000, PG_CI) == 0);
    c2 = table(b[4]);
    check("second level C", c2 != 0 && inpool(c2) && c2 != c && c2 != b);
    check("CI page descriptor", c2 && c2[0] == 0x00789041);

    check("valid descriptors", nvalid(root, NTE_A) == 1 && nvalid(b, NTE) == 2 &&
        nvalid(c, NTE) == 2 && nvalid(c2, NTE) == 1);
    check("tables cleared", c[1] == DT_INVALID && c2[63] == DT_INVALID && b[63] == DT_INVALID);

    check("find", pte_find(root, 0x070bf123) == &c[63] && pte_find(root, 0x07100000) == &c2[0]);
    check("find without level B", pte_find(root, 0x08000000) == 0);
    check("find without level C", pte_find(root, 0x07200000) == 0);

    /* A freed table comes back first, cleared. */
    t = pte_alloc();
    t[5] = 0x12345678;
    pte_free(t);
    check("freed table again, cleared", pte_alloc() == t && t[5] == DT_INVALID);

    /* Seeded tables, last first. */
    pte_seed(&seed[0][0], 2);
    check("seeded", pte_alloc() == seed[1] && pte_alloc() == seed[0]);

    /* Use up the rest: no table, nothing mapped. */
    while (pte_nfree > 0)
        (void) pte_alloc();
    check("no table", pte_alloc() == 0);
    check("enter fails", pte_enter(root, 0x09000000, 0x00abc000, 0) == ENOMEM);
    check("nothing mapped", root[9] == DT_INVALID && nvalid(root, NTE_A) == 1);

    report("ptebuild");
    return 0;
}
