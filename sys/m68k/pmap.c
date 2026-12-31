/*
 * The 68030 PMMU memory model (D66, D67, D68, D101): translation on
 * (M12, D102), a u page and a user root per process (D104).  The image
 * operations are still the no-MMU window's (vm_nommu.c, vm_swap.c).
 * References are to the MC68030 User's Manual, section 9.
 *
 *      TT0     the 16 MB block of fast RAM holding the kernel, cached
 *      TT1     the board's I/O block, cache inhibited
 *      SRP     the running process's u page at UADDR, nothing else
 *      CRP     the running process's root: the user window, one to one
 *
 * TT0 and TT1 match supervisor accesses only (function codes 4-7), so a
 * user program reaches nothing but what CRP maps (9.7.3).  The fast RAM
 * above the window is the page pool (vm_page.c, D103).
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/user.h>
#include <sys/proc.h>
#include <sys/errno.h>
#include <sys/vmmodel.h>
#include <machine/mmu030.h>
#include <machine/pte030.h>
#include <machine/vm_page.h>
#include <machine/board.h>

#if USIZE != NBPG
#error "the u area is one page"
#endif
#ifdef MD_ENABLED
#error "md0's RAM is the page pool's in the PMMU model: swap on a disk"
#endif
/* A user root is one table: the window lies below NTE level A entries. */
#if ((USER_DATA_END - 1) >> (32 - TIA)) >= NTE
#error "the user window is beyond a one-table user root"
#endif

#define BLOCK           0xff000000              /* a TT block: 16 MB */
#define NRAMBLOCK       8

#define TC_KERNEL       (TC_E | TC_SRE | TC_PS(PGSHIFT) | TC_IS(0) | \
                         TC_TIA(TIA) | TC_TIB(TIB) | TC_TIC(TIC) | TC_TID(0))
#define TT0_KERNEL      (TT_BASE(KERNEL_DATA_START) | TT_E | TT_RWM | TT_SUPER)
#define TT1_IO          (TT_BASE(IO_BLOCK_START) | TT_E | TT_CI | TT_RWM | TT_SUPER)

/* The physical page of u: the top of the kernel region (kernel.ld). */
extern char u_pa[];

/*
 * The roots and the boot's tables, in .bss: the pool has no pages before
 * main() sizes the memory.  The supervisor root needs a level B and a
 * level C table for the u page, the user root a level B table and a
 * level C table per 256 KB of the window.  Later tables come from the
 * pool (pte030.c).
 */
#define NBOOTTABLES     (2 + 1 + (USER_DATA_SIZE >> (PGSHIFT + TIC)) + 1)

static u_int sroot[NTE_A] __attribute__((aligned(16)));
static u_int uroot[NTE_A] __attribute__((aligned(16)));
static u_int boottables[NBOOTTABLES][NTE] __attribute__((aligned(16)));

static struct mmu_rootptr srp, crp;

/*
 * The u page mapped at UADDR and its descriptor in the supervisor
 * tables, which longjmp (locore.S) rewrites to switch processes.
 */
u_int curupa;
u_int *upte;

/* At boot, the tables are there: no console to say otherwise yet. */
static void
map(u_int *root, u_int va, u_int pa, u_int flags)
{
    if (pte_enter(root, va, pa, flags) != 0)
        for (;;)
            ;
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

    pte_seed(&boottables[0][0], NBOOTTABLES);
    map(sroot, UADDR, (u_int) u_pa, 0);
    upte = pte_find(sroot, UADDR);
    curupa = (u_int) u_pa;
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
 * Add a RAM block to the page pool, but for the kernel region and the
 * user window, which the window model still uses (D102).
 */
static void
pooladd(u_int start, u_int end)
{
    if (start < KERNEL_DATA_START)
        vm_page_add(start, end < KERNEL_DATA_START ? end : KERNEL_DATA_START);
    if (end > USER_DATA_END)
        vm_page_add(start > USER_DATA_END ? start : USER_DATA_END, end);
}

/*
 * Fill the page pool from the board's RAM blocks.  The kernel reaches
 * memory through TT0: the RAM outside its 16 MB block waits for the SRP
 * mappings of further RAM blocks (M13, D101).
 */
void
vm_startup()
{
    struct ramblock rb[NRAMBLOCK];
    u_int lo = KERNEL_DATA_START & BLOCK, hi = lo + ~BLOCK, end, unused;
    int i, n;

    unused = 0;
    n = board_ramblocks(rb, NRAMBLOCK);
    for (i = 0; i < n; i++) {
        end = rb[i].rb_start + rb[i].rb_size - 1;
        if (rb[i].rb_start > hi || end < lo) {
            unused += rb[i].rb_size;
            continue;
        }
        if (end > hi) {
            unused += end - hi;
            end = hi;
        }
        pooladd(rb[i].rb_start, end + 1);
    }
    if (physmem > hi + 1 - KERNEL_DATA_START)
        physmem = hi + 1 - KERNEL_DATA_START;
    if (unused != 0)
        printf("pmmu: %u kbytes of RAM outside %08x-%08x not used\n",
            unused >> 10, lo, hi);
    printf("pmmu: TC %08x, TT0 %08x, TT1 %08x, %u-byte pages, u at %08x\n",
        mmu_gettc(), TT0_KERNEL, TT1_IO, NBPG, UADDR);
    printf("pmmu: page pool %u kbytes\n", vm_page_nfree * (NBPG >> 10));

    /* Process 0's user root: the boot's; its u stays at u_pa. */
    proc[0].p_flag |= SUCORE;
    u.u_crp[0] = crp.rp_limit;
    u.u_crp[1] = crp.rp_addr;
}

static void
spacefree(u_int *root)
{
    pte_destroy(root, NTE);
    pte_free(root);
}

/*
 * A user root for the u area up, mapping the window one to one as the
 * boot's does (D102, D104): 0, or ENOMEM.  The root is one table, with
 * the root pointer's upper limit at its last entry (9.7.1).
 */
static int
spacenew(struct user *up)
{
    u_int *root, va;

    root = pte_alloc();
    if (root == 0)
        return ENOMEM;
    for (va = USER_DATA_START; va < USER_DATA_END; va += NBPG)
        if (pte_enter(root, va, va, 0) != 0) {
            spacefree(root);
            return ENOMEM;
        }
    up->u_crp[0] = RP_LIMIT(NTE - 1) | DT_TABLE4;
    up->u_crp[1] = (u_int) root;
    return 0;
}

/*
 * Called from vm_fork() with u.u_procp the child and the FPU state saved
 * in u.  Until growth can swap a process out (D101), a fork that finds
 * no page panics.
 */
size_t
vm_ufork(struct proc *child)
{
    u_int pa;

    pa = vm_page_alloc();
    if (pa == 0)
        panic("fork: no page for u");
    bcopy((caddr_t) &u, (caddr_t) pa, USIZE);
    if (spacenew((struct user *) pa) != 0)
        panic("fork: no page for tables");
    child->p_flag |= SUCORE;
    return pa;
}

/*
 * The zombie ran last on its u page and will not run again.  Process 0,
 * on the boot's tables, is never reaped.
 */
void
vm_reap(struct proc *p)
{
    struct user *up = (struct user *) p->p_addr;

    spacefree((u_int *) up->u_crp[1]);
    vm_page_free(p->p_addr);
}
