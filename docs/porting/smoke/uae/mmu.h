/*
 * Translation tables for the PMMU tests (uae-mmu, uae-mmutt, uae-mmufault),
 * in the layout the PMMU model uses (D70): 4 KB pages, short descriptors,
 * index widths 8/6/6/12, separate supervisor and user roots.  The test runs
 * from ROM and chip RAM in the low 16 MB, reached through a transparent
 * translation register; the pages it maps are its own .bss pages.
 */
#include <sys/types.h>
#include <machine/mmu030.h>
#include "uae.h"

#define TC_TEST (TC_E | TC_SRE | TC_PS(12) | TC_IS(0) | TC_TIA(8) | TC_TIB(6) | \
                 TC_TIC(6) | TC_TID(0))
/* The low 16 MB, supervisor accesses only, as TT0 and TT1 in D101. */
#define TT_LOW (TT_BASE(0) | TT_MASK(0) | TT_E | TT_RWM | TT_SUPER)
/* Logical addresses the tests map, outside the transparent block. */
#define VA 0x08000000

#define NTABLES 2
struct space {
    u_int a[256];
    u_int b[NTABLES][64];
    u_int c[NTABLES][64];
    int nb, nc;
    struct mmu_rootptr rp;
} __attribute__((aligned(16)));

static void space_init(struct space *s)
{
    int i;

    for (i = 0; i < 256; i++)
        s->a[i] = DT_INVALID;
    s->nb = s->nc = 0;
    s->rp.rp_limit = RP_NOLIMIT | DT_TABLE4;
    s->rp.rp_addr = (u_int)s->a;
}

static u_int *next_table(u_int (*pool)[64], int *n)
{
    u_int *t = pool[(*n)++];
    int i;

    for (i = 0; i < 64; i++)
        t[i] = DT_INVALID;
    return t;
}

/* The level C descriptor of va, with the tables above it made valid. */
static u_int *space_pte(struct space *s, u_int va)
{
    u_int *a = &s->a[va >> 24], *b;

    if ((*a & DT_MASK) == DT_INVALID)
        *a = (u_int)next_table(s->b, &s->nb) | DT_TABLE4;
    b = (u_int *)(*a & TBL_ADDR) + (va >> 18 & 63);
    if ((*b & DT_MASK) == DT_INVALID)
        *b = (u_int)next_table(s->c, &s->nc) | DT_TABLE4;
    return (u_int *)(*b & TBL_ADDR) + (va >> 12 & 63);
}

static void space_map(struct space *s, u_int va, u_int pa, u_int flags)
{
    *space_pte(s, va) = (pa & PG_FRAME) | flags | DT_PAGE;
}

/* Accesses in user data space through moves (SFC and DFC = 1). */
static inline u_int uread(u_int va)
{
    u_int v;

    __asm__ volatile("moveq #1,%%d0\n\tmovec %%d0,%%sfc\n\tmoves.l (%1),%0"
                     : "=d"(v) : "a"(va) : "d0", "memory");
    return v;
}

static inline void uwrite(u_int va, u_int v)
{
    __asm__ volatile("moveq #1,%%d0\n\tmovec %%d0,%%dfc\n\tmoves.l %1,(%0)"
                     :: "a"(va), "d"(v) : "d0", "memory");
}
