/*
 * 68030 short-format translation tables (D70, D101, D103): 4 KB pages,
 * index widths 8/6/6 for levels A, B and C (MC68030UM 9.5).  The
 * descriptor bits are in mmu030.h.
 */
#ifndef _MACHINE_PTE030_H_
#define _MACHINE_PTE030_H_

#define TIA             (32 - 12 - PGSHIFT)     /* level A index bits */
#define TIB             6
#define TIC             6
#define NTE_A           (1 << TIA)              /* entries, level A */
#define NTE             (1 << TIB)              /* entries, levels B and C */
#define TBLSIZE         (NTE * sizeof(u_int))   /* a level B or C table */

#define PTE_A(va)       ((va) >> (32 - TIA))
#define PTE_B(va)       ((va) >> (PGSHIFT + TIC) & (NTE - 1))
#define PTE_C(va)       ((va) >> PGSHIFT & (NTE - 1))

/*
 * Level B and C tables are carved from pool pages, NBPG / TBLSIZE to a
 * page, and kept on a free list when freed; pages do not go back to the
 * pool.  pte_seed() gives the allocator tables before the pool has
 * pages, for the boot.  pte_alloc() returns a table of invalid
 * descriptors, or 0 if the pool is empty.
 */
void    pte_seed(u_int *t, int n);
u_int  *pte_alloc(void);
void    pte_free(u_int *t);
extern u_int pte_nfree;                 /* tables on the free list */

/*
 * Map the page at va to pa with the page descriptor bits flags (PG_WP,
 * PG_CI) under the level A table root, making level B and C tables as
 * needed: 0, or ENOMEM if a table could not be had.
 */
int     pte_enter(u_int *root, u_int va, u_int pa, u_int flags);

/* The level C descriptor of va, or 0 if its tables are not there. */
u_int  *pte_find(u_int *root, u_int va);

/*
 * Unmap the page at va: the physical address it had, or 0 if it was not
 * mapped.  Its tables stay.  The caller flushes the ATC entry and, the
 * data cache being logical, the cache.
 */
u_int   pte_remove(u_int *root, u_int va);

/*
 * Free the level B and C tables under the first n entries of root, but
 * not root itself nor the pages they map.
 */
void    pte_destroy(u_int *root, int n);

#endif /* _MACHINE_PTE030_H_ */
