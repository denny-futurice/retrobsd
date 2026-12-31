/*
 * 68030 short-format translation tables and their allocator (D70, D101,
 * D103).  Tables are in pool pages, which the kernel reaches at their
 * physical addresses, so a descriptor's table address is also a pointer.
 *
 * Used from process context only, never from interrupts.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/vmmodel.h>
#include <sys/errno.h>
#include <machine/mmu030.h>
#include <machine/vm_page.h>
#include <machine/pte030.h>

static u_int *freetables;               /* threaded through word 0 */
u_int pte_nfree;

void
pte_free(u_int *t)
{
    *t = (u_int) freetables;
    freetables = t;
    pte_nfree++;
}

void
pte_seed(u_int *t, int n)
{
    while (n-- > 0) {
        pte_free(t);
        t += NTE;
    }
}

u_int *
pte_alloc()
{
    u_int *t, pa;
    int i;

    if (freetables == 0) {
        pa = vm_page_alloc();
        if (pa == 0)
            return 0;
        pte_seed((u_int *) pa, NBPG / TBLSIZE);
    }
    t = freetables;
    freetables = (u_int *) *t;
    pte_nfree--;
    for (i = 0; i < NTE; i++)
        t[i] = DT_INVALID;
    return t;
}

/*
 * The table that descriptor d points to, made if d was invalid; 0 if
 * no table could be had.
 */
static u_int *
nextlevel(u_int *d)
{
    u_int *t;

    if ((*d & DT_MASK) == DT_INVALID) {
        t = pte_alloc();
        if (t == 0)
            return 0;
        *d = (u_int) t | DT_TABLE4;
    }
    return (u_int *) (*d & TBL_ADDR);
}

int
pte_enter(u_int *root, u_int va, u_int pa, u_int flags)
{
    u_int *t;

    t = nextlevel(&root[PTE_A(va)]);
    if (t == 0)
        return ENOMEM;
    t = nextlevel(&t[PTE_B(va)]);
    if (t == 0)
        return ENOMEM;
    t[PTE_C(va)] = (pa & PG_FRAME) | flags | DT_PAGE;
    return 0;
}

u_int *
pte_find(u_int *root, u_int va)
{
    u_int d;

    d = root[PTE_A(va)];
    if ((d & DT_MASK) != DT_TABLE4)
        return 0;
    d = ((u_int *) (d & TBL_ADDR))[PTE_B(va)];
    if ((d & DT_MASK) != DT_TABLE4)
        return 0;
    return &((u_int *) (d & TBL_ADDR))[PTE_C(va)];
}

u_int
pte_remove(u_int *root, u_int va)
{
    u_int *d, pa;

    d = pte_find(root, va);
    if (d == 0 || (*d & DT_MASK) != DT_PAGE)
        return 0;
    pa = *d & PG_FRAME;
    *d = DT_INVALID;
    return pa;
}

void
pte_destroy(u_int *root, int n)
{
    u_int *b;
    int i, j;

    for (i = 0; i < n; i++) {
        if ((root[i] & DT_MASK) != DT_TABLE4)
            continue;
        b = (u_int *) (root[i] & TBL_ADDR);
        for (j = 0; j < NTE; j++)
            if ((b[j] & DT_MASK) == DT_TABLE4)
                pte_free((u_int *) (b[j] & TBL_ADDR));
        pte_free(b);
        root[i] = DT_INVALID;
    }
}
