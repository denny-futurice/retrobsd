/*
 * The page pool of the PMMU model (D70, D101, D103): the free physical
 * pages, each reachable by the kernel at its physical address.
 */
#ifndef _MACHINE_VM_PAGE_H_
#define _MACHINE_VM_PAGE_H_

/*
 * Add the whole pages within [start, end) to the pool, after the pages
 * already in it.  Page 0 is never added: alloc's 0 means none.
 */
void    vm_page_add(u_int start, u_int end);

/*
 * A free page, not cleared, or 0 if there is none: the lowest of those
 * added first, unless some were freed, which come back first.
 */
u_int   vm_page_alloc(void);
void    vm_page_free(u_int pa);

extern u_int vm_page_nfree;             /* pages in the pool */

#endif /* _MACHINE_VM_PAGE_H_ */
