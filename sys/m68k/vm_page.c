/*
 * The page pool of the PMMU model (D70, D101, D103): a list of the free
 * pages, threaded through their first word.  There is no per-page data:
 * a page in use is known only to the tables that map it.
 *
 * The pool is used from process context only, never from interrupts.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/vmmodel.h>
#include <machine/vm_page.h>

#define PAGE(pa)        ((u_int *) (pa))

static u_int head;                      /* the next page alloc gives */
static u_int tail;                      /* the last page in the list */
u_int vm_page_nfree;

void
vm_page_add(u_int start, u_int end)
{
    u_int pa;

    start = (start + PGOFSET) & ~PGOFSET;
    end &= ~PGOFSET;
    if (start == 0)
        start = NBPG;
    for (pa = start; pa < end && pa != 0; pa += NBPG) {
        *PAGE(pa) = 0;
        if (head == 0)
            head = pa;
        else
            *PAGE(tail) = pa;
        tail = pa;
        vm_page_nfree++;
    }
}

u_int
vm_page_alloc()
{
    u_int pa = head;

    if (pa == 0)
        return 0;
    head = *PAGE(pa);
    if (head == 0)
        tail = 0;
    vm_page_nfree--;
    return pa;
}

void
vm_page_free(u_int pa)
{
    if (pa == 0 || (pa & PGOFSET) != 0)
        panic("vm_page_free");
    *PAGE(pa) = head;
    if (head == 0)
        tail = pa;
    head = pa;
    vm_page_nfree++;
}
