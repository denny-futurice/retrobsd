/*
 * The 68030 PMMU memory model (D66, D67, D68, D101): translation on
 * (M12, D102).  The address space operations are still the no-MMU
 * window's (vm_nommu.c, vm_swap.c); this file turns translation on
 * around them.  References are to the MC68030 User's Manual, section 9.
 *
 *      TT0     the 16 MB block of fast RAM holding the kernel, cached
 *      TT1     the board's I/O block, cache inhibited
 *      SRP     the u page at UADDR, nothing else
 *      CRP     the user window, one to one
 *
 * TT0 and TT1 match supervisor accesses only (function codes 4-7), so a
 * user program reaches nothing but what CRP maps (9.7.3).
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/user.h>
#include <sys/vmmodel.h>
#include <machine/mmu030.h>

#if USIZE != NBPG
#error "the u area is one page"
#endif

#define TIA             (32 - 12 - PGSHIFT)     /* level A index bits */
#define TIB             6
#define TIC             6
#define NTE             (1 << TIB)              /* entries, levels B and C */
#define BLOCK           0xff000000              /* a TT block: 16 MB */

#define TC_KERNEL       (TC_E | TC_SRE | TC_PS(PGSHIFT) | TC_IS(0) | \
                         TC_TIA(TIA) | TC_TIB(TIB) | TC_TIC(TIC) | TC_TID(0))
#define TT0_KERNEL      (TT_BASE(KERNEL_DATA_START) | TT_E | TT_RWM | TT_SUPER)
#define TT1_IO          (TT_BASE(IO_BLOCK_START) | TT_E | TT_CI | TT_RWM | TT_SUPER)

/* The physical page of u: the top of the kernel region (kernel.ld). */
extern char u_pa[];

/*
 * The tables, in .bss.  A level B or C table is 64 descriptors, 256
 * bytes; the supervisor root needs one of each, the user root one level
 * B table and a level C table per 256 KB of the window.
 */
#define NTABLES         (2 + 1 + (USER_DATA_SIZE >> (PGSHIFT + TIC)) + 1)

static u_int sroot[1 << TIA] __attribute__((aligned(16)));
static u_int uroot[1 << TIA] __attribute__((aligned(16)));
static u_int tables[NTABLES][NTE] __attribute__((aligned(16)));
static int ntables;

static struct mmu_rootptr srp, crp;

static u_int *
newtable(void)
{
    u_int *t;
    int i;

    if (ntables == NTABLES)
        for (;;)                        /* no console yet */
            ;
    t = tables[ntables++];
    for (i = 0; i < NTE; i++)
        t[i] = DT_INVALID;
    return t;
}

/*
 * The descriptor of the next level below d, made a table if it was
 * invalid.
 */
static u_int *
nextlevel(u_int *d, u_int index)
{
    if ((*d & DT_MASK) == DT_INVALID)
        *d = (u_int) newtable() | DT_TABLE4;
    return (u_int *) (*d & TBL_ADDR) + index;
}

static void
map(u_int *root, u_int va, u_int pa, u_int flags)
{
    u_int *d;

    d = nextlevel(&root[va >> (32 - TIA)], va >> (PGSHIFT + TIC) & (NTE - 1));
    d = nextlevel(d, va >> PGSHIFT & (NTE - 1));
    *d = (pa & PG_FRAME) | flags | DT_PAGE;
}

static void
rootptr(struct mmu_rootptr *rp, u_int *root)
{
    rp->rp_limit = RP_NOLIMIT | DT_TABLE4;
    rp->rp_addr = (u_int) root;
}

/*
 * Build the tables and turn translation on.  Until then the code, data
 * and stack are at their physical addresses, which TT0 keeps, and the
 * stack is in the u page at its physical address: startup.S moves it to
 * UADDR afterwards.  Loading TC flushes the ATC.
 */
void
vm_bootstrap()
{
    u_int va;

    map(sroot, UADDR, (u_int) u_pa, 0);
    for (va = USER_DATA_START; va < USER_DATA_END; va += NBPG)
        map(uroot, va, va, 0);
    rootptr(&srp, sroot);
    rootptr(&crp, uroot);

    mmu_settt0(TT0_KERNEL);
    mmu_settt1(TT1_IO);
    mmu_setsrp(&srp);
    mmu_setcrp(&crp);
    mmu_settc(TC_KERNEL);
}

/*
 * The kernel reaches memory through TT0: the RAM above its 16 MB block
 * waits for the SRP mappings of further RAM blocks (M13, D101).
 */
void
vm_startup()
{
    u_int end = (KERNEL_DATA_START & BLOCK) + ~BLOCK + 1;

    if (physmem > end - KERNEL_DATA_START) {
        printf("pmmu: %u kbytes of RAM above %08x not used\n",
            (physmem - (end - KERNEL_DATA_START)) >> 10, end);
        physmem = end - KERNEL_DATA_START;
    }
    printf("pmmu: TC %08x, TT0 %08x, TT1 %08x, %u-byte pages, u at %08x\n",
        mmu_gettc(), TT0_KERNEL, TT1_IO, NBPG, UADDR);
}
