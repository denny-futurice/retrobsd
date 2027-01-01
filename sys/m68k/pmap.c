/*
 * The 68030 PMMU memory model (D66, D67, D68, D101): translation on
 * (M12, D102), a u page and a user root per process (D104), each image
 * in pages of its own (D106).  References are to the MC68030 User's
 * Manual, section 9.
 *
 *      TT0     the 16 MB block of fast RAM holding the kernel, cached
 *      TT1     the board's I/O block, cache inhibited
 *      SRP     the running process's u page at UADDR, nothing else
 *      CRP     the running process's root: its data pages from
 *              USER_DATA_START and its stack pages below USER_DATA_END
 *
 * TT0 and TT1 match supervisor accesses only (function codes 4-7), so a
 * user program reaches nothing but what CRP maps (9.7.3).  The fast RAM
 * above the kernel region is the page pool (vm_page.c, D103); the kernel
 * reaches a process's pages at their physical addresses, through TT0.
 * The caches are logical (D99): after the kernel changes the running
 * process's mappings or writes its pages there, both are cleared.
 *
 * When the pool runs out, images are swapped whole through their page
 * lists (D109): sched() takes others out, a process that grows or execs
 * swaps itself out at its new size as 2.11BSD's expand() does, and a
 * child of fork starts out on swap.  Only a full swap fails a call.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/user.h>
#include <sys/proc.h>
#include <sys/errno.h>
#include <sys/vmmodel.h>
#include <sys/exec.h>
#include <sys/signal.h>
#include <sys/buf.h>
#include <machine/frame.h>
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
 * The supervisor root and its tables, in .bss: the pool has no pages
 * before main() sizes the memory.  It needs a level B and a level C table
 * for the u page.  Later tables come from the pool (pte030.c).
 */
#define NBOOTTABLES     2

static u_int sroot[NTE_A] __attribute__((aligned(16)));
static u_int boottables[NBOOTTABLES][NTE] __attribute__((aligned(16)));
static struct mmu_rootptr srp, crp;

/*
 * The empty user root: process 0's, and that of a process without an
 * image, a vfork child that has handed it back or one exiting.
 */
static u_int nullroot[NTE] __attribute__((aligned(16)));

/* A user root is one table, with the upper limit at its last entry (9.7.1). */
#define UROOT(up)       ((u_int *) (up)->u_crp[1])

static void
setroot(struct user *up, u_int *root)
{
    up->u_crp[0] = RP_LIMIT(NTE - 1) | DT_TABLE4;
    up->u_crp[1] = (u_int) root;
}

/*
 * The pages of an image: data from USER_DATA_START, stack below
 * USER_DATA_END.  An unmapped page at least keeps them apart, so that a
 * stack running into the data faults instead of overwriting it.
 */
#define DEND(dsize)     ((USER_DATA_START + (dsize) + PGOFSET) & ~PGOFSET)
#define SBOT(ssize)     ((USER_DATA_END - (ssize)) & ~PGOFSET)
#define APART(dend, sbot) ((dend) + NBPG <= (sbot))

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
    pte_seed(&boottables[0][0], NBOOTTABLES);
    map(sroot, UADDR, (u_int) u_pa, 0);
    upte = pte_find(sroot, UADDR);
    curupa = (u_int) u_pa;
    rootptr(&srp, sroot);
    crp.rp_limit = RP_LIMIT(NTE - 1) | DT_TABLE4;
    crp.rp_addr = (u_int) nullroot;

    mmu_settt0(TT0_KERNEL);
    mmu_settt1(TT1_IO);
    mmu_setsrp(&srp);
    mmu_setcrp(&crp);
    mmu_settc(TC_KERNEL);
}

/* Add a RAM block to the page pool, but for the kernel region. */
static void
pooladd(u_int start, u_int end)
{
    if (start < KERNEL_DATA_START)
        vm_page_add(start, end < KERNEL_DATA_START ? end : KERNEL_DATA_START);
    if (end > KERNEL_DATA_END)
        vm_page_add(start > KERNEL_DATA_END ? start : KERNEL_DATA_END, end);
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

    /* Process 0 has the empty root; its u stays at u_pa. */
    proc[0].p_flag |= SUCORE;
    setroot(&u, nullroot);
}

/*
 * Load the running process's root again after a change to its mappings
 * or to the memory behind them.  Loading CRP flushes the ATC (9.7.1),
 * which also holds entries for invalid pages (9.6.2); the logical caches
 * may hold lines of what was there before, or miss what the kernel wrote
 * at the pages' physical addresses.
 */
static void
newmap()
{
    mmu_setcrp((struct mmu_rootptr *) u.u_crp);
    icache_clear();
    dcache_clear();
}

/* Unmap the pages from va to end under root and free them. */
static void
unmap(u_int *root, u_int va, u_int end)
{
    u_int pa;

    for (; va < end; va += NBPG) {
        pa = pte_remove(root, va);
        if (pa != 0)
            vm_page_free(pa);
    }
}

/*
 * Map pages from va to end under root, where none are mapped, zeroed if
 * zero is set: 0, or ENOMEM with nothing mapped.
 */
static int
mappages(u_int *root, u_int va, u_int end, int zero)
{
    u_int start = va, pa;

    for (; va < end; va += NBPG) {
        pa = vm_page_alloc();
        if (pa == 0)
            goto fail;
        if (pte_enter(root, va, pa, 0) != 0) {
            vm_page_free(pa);
            goto fail;
        }
        if (zero)
            bzero((caddr_t) pa, NBPG);
    }
    return 0;
fail:
    unmap(root, start, va);
    return ENOMEM;
}

#define mapzero(root, va, end)  mappages(root, va, end, 1)

/* Zero the mapped bytes from va to end under root, at their physical addresses. */
static void
zerouser(u_int *root, u_int va, u_int end)
{
    u_int *d, n;

    while (va < end) {
        n = ((va + NBPG) & ~PGOFSET) - va;
        if (n > end - va)
            n = end - va;
        d = pte_find(root, va);
        if (d != 0 && (*d & DT_MASK) == DT_PAGE)
            bzero((caddr_t) ((*d & PG_FRAME) + (va & PGOFSET)), n);
        va += n;
    }
}

/* Free a user root, its tables and the pages they map. */
static void
spacefree(u_int *root)
{
    u_int *b, *c;
    int i, j, k;

    if (root == nullroot || root == 0)
        return;
    for (i = 0; i < NTE; i++) {
        if ((root[i] & DT_MASK) != DT_TABLE4)
            continue;
        b = (u_int *) (root[i] & TBL_ADDR);
        for (j = 0; j < NTE; j++) {
            if ((b[j] & DT_MASK) != DT_TABLE4)
                continue;
            c = (u_int *) (b[j] & TBL_ADDR);
            for (k = 0; k < NTE; k++)
                if ((c[k] & DT_MASK) == DT_PAGE)
                    vm_page_free(c[k] & PG_FRAME);
        }
    }
    pte_destroy(root, NTE);
    pte_free(root);
}

/*
 * A new user root mapping a copy of each page under src: the root, or 0
 * if memory ran out.  The user's writes went through to memory but may
 * be missing from the kernel's lines for the pages' physical addresses.
 */
static u_int *
spacecopy(u_int *src)
{
    u_int *root, *b, *c, va, pa;
    int i, j, k;

    root = pte_alloc();
    if (root == 0)
        return 0;
    dcache_clear();
    for (i = 0; i < NTE; i++) {
        if ((src[i] & DT_MASK) != DT_TABLE4)
            continue;
        b = (u_int *) (src[i] & TBL_ADDR);
        for (j = 0; j < NTE; j++) {
            if ((b[j] & DT_MASK) != DT_TABLE4)
                continue;
            c = (u_int *) (b[j] & TBL_ADDR);
            for (k = 0; k < NTE; k++) {
                if ((c[k] & DT_MASK) != DT_PAGE)
                    continue;
                va = (i << (32 - TIA)) | (j << (PGSHIFT + TIC)) | (k << PGSHIFT);
                pa = vm_page_alloc();
                if (pa == 0)
                    goto fail;
                if (pte_enter(root, va, pa, c[k] & (PG_WP | PG_CI)) != 0) {
                    vm_page_free(pa);
                    goto fail;
                }
                bcopy((caddr_t) (c[k] & PG_FRAME), (caddr_t) pa, NBPG);
            }
        }
    }
    return root;
fail:
    spacefree(root);
    return 0;
}

/*
 * Swap the current process out at data size dsize and stack size ssize
 * and switch, as 2.11BSD's expand() (docs/BSD2.11/src/sys/sys/vm_proc.c
 * 1.2) does when core runs out (D109); adapted from it:
 *
 *      Copyright (c) 1986 Regents of the University of California.
 *      All rights reserved.  The Berkeley software License Agreement
 *      specifies the terms and conditions for redistribution.
 *
 * swapout() writes the pages mapped within the new sizes; sched() brings
 * the process back with pages for all of them, and it resumes here and
 * zeroes the ranges from zd to zdend and from zs to zsend, which were not
 * written.  Returns 0, or ENOMEM with the sizes as they were if swap is
 * full.
 */
static int
expand(u_int dsize, u_int ssize, u_int zd, u_int zdend, u_int zs, u_int zsend)
{
    struct proc *p = u.u_procp;
    u_int odsize = p->p_dsize, ossize = p->p_ssize;

    p->p_dsize = dsize;
    p->p_ssize = ssize;
    if (setjmp(&u.u_ssave)) {
        zerouser(UROOT(&u), zd, zdend);
        zerouser(UROOT(&u), zs, zsend);
        newmap();
        return 0;
    }
    if (swapout(p, X_FREECORE, X_OLDSIZE, X_OLDSIZE) != 0) {
        p->p_dsize = odsize;
        p->p_ssize = ossize;
        return ENOMEM;
    }
    p->p_flag |= SSWAP;
    swtch();
    /* NOTREACHED */
    return 0;
}

/*
 * Move the pages mapped from va to end under root to or from swap, va's
 * page at block blk: pages contiguous in memory in one request each.
 * The kernel reaches them at their physical addresses, through TT0.
 */
static void
pageio(u_int *root, u_int va, u_int end, size_t blk, int rdflg)
{
    u_int start = va, *d, pa, runva = 0, runpa = 0, n = 0;

    for (;; va += NBPG) {
        pa = 0;
        if (va < end) {
            d = pte_find(root, va);
            if (d != 0 && (*d & DT_MASK) == DT_PAGE)
                pa = *d & PG_FRAME;
        }
        if (n != 0 && pa != runpa + n) {
            swap(blk + btod(runva - start), runpa, n, rdflg);
            n = 0;
        }
        if (va >= end)
            break;
        if (pa != 0) {
            if (n == 0) {
                runva = va;
                runpa = pa;
            }
            n += NBPG;
        }
    }
}

/*
 * Swap p's image in (D109): pages for its data and stack at its sizes, read
 * from blocks p_daddr and p_saddr.  sched() calls it, so p is not running
 * and its u is at its page.  0, or ENOMEM with nothing taken.
 */
int
vm_imagein(struct proc *p)
{
    struct user *up = vm_uarea(p);
    u_int dend = DEND(p->p_dsize), sbot = SBOT(p->p_ssize), *root;

    if (vm_page_nfree < (dend - USER_DATA_START + USER_DATA_END - sbot) / NBPG)
        return ENOMEM;
    root = pte_alloc();
    if (root == 0)
        return ENOMEM;
    if (mappages(root, USER_DATA_START, dend, 0) != 0 ||
        mappages(root, sbot, USER_DATA_END, 0) != 0) {
        spacefree(root);
        return ENOMEM;
    }
    if (p->p_dsize)
        pageio(root, USER_DATA_START, dend, p->p_daddr, B_READ);
    if (p->p_ssize)
        pageio(root, sbot, USER_DATA_END, p->p_saddr, B_READ);
    setroot(up, root);
    return 0;
}

/*
 * Write p's image to blocks dblk and sblk (D109): the pages mapped within
 * its sizes, which may be larger than what it has when it grows.  With
 * freecore its pages and tables go, and it is left with the empty root.
 * The user's writes went through to memory, but the kernel's lines for
 * the pages' physical addresses may be stale.
 */
void
vm_imageout(struct proc *p, size_t dblk, size_t sblk, int freecore)
{
    struct user *up = vm_uarea(p);
    u_int *root = UROOT(up);

    dcache_clear();
    if (p->p_dsize)
        pageio(root, USER_DATA_START, DEND(p->p_dsize), dblk, B_WRITE);
    if (p->p_ssize)
        pageio(root, SBOT(p->p_ssize), USER_DATA_END, sblk, B_WRITE);
    if (!freecore)
        return;
    setroot(up, nullroot);
    if (up == &u)
        newmap();
    spacefree(root);
}

/*
 * The new image gets a root of its own, with zeroed pages for its data
 * and bss and for its stack (exec makes no heap), before the old one is let go: running
 * out of memory fails the exec with the old image intact.  A vfork child
 * hands the parent's image back first.  Without free pages the old image
 * goes and the process swaps out at the new size (D109), if swap has
 * room for it.
 */
int
vm_exec(struct exec_params *epp)
{
    struct proc *p = u.u_procp;
    u_int dsize = epp->data.len + epp->bss.len;
    u_int *root, *old;

    if (!APART(DEND(dsize), SBOT(epp->stack.len)))
        return ENOMEM;
    root = pte_alloc();
    if (root != 0 &&
        (mapzero(root, USER_DATA_START, DEND(dsize)) != 0 ||
         mapzero(root, SBOT(epp->stack.len), USER_DATA_END) != 0)) {
        spacefree(root);
        root = 0;
    }
    if (root == 0 && !swapfits(dsize, epp->stack.len))
        return ENOMEM;
    if (p->p_flag & SVFORK)
        endvfork();
    old = UROOT(&u);
    setroot(&u, root != 0 ? root : nullroot);
    newmap();
    spacefree(old);

    if (root == 0) {
        p->p_dsize = p->p_ssize = 0;
        if (expand(dsize, epp->stack.len, USER_DATA_START, DEND(dsize),
            SBOT(epp->stack.len), USER_DATA_END) != 0)
            panic("out of swap space");
    }
    p->p_dsize = dsize;
    p->p_daddr = (size_t) epp->data.vaddr;
    p->p_ssize = epp->stack.len;
    p->p_saddr = (size_t) epp->stack.vaddr;
    return 0;
}

/*
 * Map the data pages up to dsize and the stack pages down to ssize; the
 * stack never shrinks.  Called for brk, and with the same data size for
 * the stack at each system call and interrupt from user mode (growstack
 * in trap.c), so an unchanged image costs no reload.
 */
int
vm_resize(u_int dsize, u_int ssize)
{
    struct proc *p = u.u_procp;
    u_int *root = UROOT(&u);
    u_int odend, osbot, dend, sbot;
    int changed = 0;

    if (ssize < p->p_ssize)
        ssize = p->p_ssize;
    if (u.u_tsize + dsize + ssize > MAXMEM)
        return ENOMEM;
    odend = DEND(u.u_dsize);
    osbot = SBOT(p->p_ssize);
    dend = DEND(dsize);
    sbot = SBOT(ssize);
    if (!APART(dend, sbot))
        return ENOMEM;

    if (dend > odend) {
        if (mapzero(root, odend, dend) != 0)
            goto swap;
        changed = 1;
    }
    if (sbot < osbot) {
        if (mapzero(root, sbot, osbot) != 0) {
            if (dend > odend)
                unmap(root, odend, dend);
            goto swap;
        }
        changed = 1;
    }
    if (dsize > u.u_dsize) {
        /* What was dropped from the last page by a smaller brk. */
        u_int from = USER_DATA_START + u.u_dsize;
        u_int to = USER_DATA_START + dsize;

        if (to > odend)
            to = odend;
        if (from < to) {
            zerouser(root, from, to);
            changed = 1;
        }
    } else if (dend < odend) {
        unmap(root, dend, odend);
        changed = 1;
    }
    if (changed)
        newmap();

    p->p_dsize = u.u_dsize = dsize;
    p->p_ssize = u.u_ssize = ssize;
    p->p_saddr = USER_DATA_END - ssize;
    return 0;

swap:
    /*
     * No free pages: swap out at the new size (D109).  The bytes a
     * smaller brk dropped from the last data page are zeroed first;
     * pages the data gives up are not written out.
     */
    if (dsize > u.u_dsize)
        zerouser(root, USER_DATA_START + u.u_dsize,
            USER_DATA_START + dsize < odend ? USER_DATA_START + dsize : odend);
    if (expand(dsize, ssize, odend, dend > odend ? dend : odend,
        sbot, sbot < osbot ? osbot : sbot) != 0)
        return ENOMEM;
    u.u_dsize = dsize;
    u.u_ssize = ssize;
    return 0;
}

/*
 * Before newproc() commits to the child: its u page and its root, a
 * copy of the parent's image or, for vfork, the parent's root itself.
 * Without pages for the copy the root stays 0, and vm_fork() writes the
 * copy to swap instead, if swap has room for it (D109).  0, or ENOMEM
 * with nothing taken.
 */
int
vm_forkprep(struct proc *child, int isvfork)
{
    struct proc *p = u.u_procp;
    u_int pa, *root;

    pa = vm_page_alloc();
    if (pa == 0)
        return ENOMEM;
    root = isvfork ? UROOT(&u) : spacecopy(UROOT(&u));
    if (root == 0 && !swapfits(p->p_dsize, p->p_ssize)) {
        vm_page_free(pa);
        return ENOMEM;
    }
    setroot((struct user *) pa, root);
    child->p_addr = pa;
    return 0;
}

/*
 * The child's u is a copy of the parent's, but for the root vm_forkprep()
 * gave it; it resumes from u_ssave, which newproc() has just set.
 */
void
vm_fork(struct proc *parent, struct proc *child, int isvfork)
{
    struct user *up = (struct user *) child->p_addr;
    u_int crp0 = up->u_crp[0], crp1 = up->u_crp[1];

    child->p_dsize = parent->p_dsize;
    child->p_ssize = parent->p_ssize;
    child->p_daddr = parent->p_daddr;
    child->p_saddr = parent->p_saddr;

    savefpu();
    bcopy((caddr_t) &u, (caddr_t) up, USIZE);
    up->u_crp[0] = crp0;
    up->u_crp[1] = crp1;
    up->u_procp = child;

    child->p_flag |= SUCORE | SSWAP;
    child->p_stat = SRUN;
    if (crp1 == 0) {
        /* The copy goes to swap: written from the parent's pages. */
        setroot(up, UROOT(&u));
        if (swapout(child, X_DONTFREE, X_OLDSIZE, X_OLDSIZE) != 0)
            panic("out of swap space");
        setroot(up, nullroot);
    } else
        setrq(child);

    if (isvfork) {
        parent->p_dsize = 0;
        parent->p_ssize = 0;
    }
}

/*
 * The vfork child is done with the image: the parent takes back the
 * sizes and the root, which is new if the child has been swapped out
 * since (D109); the child is left with the empty root.  The child sleeps
 * in endvfork(), so its u is at its page.
 */
void
vm_vforkreturn(struct proc *parent, struct proc *child)
{
    u_int *root = UROOT((struct user *) child->p_addr);

    if (root != UROOT(&u)) {
        setroot(&u, root);
        newmap();
    }
    u.u_dsize = parent->p_dsize = child->p_dsize;
    parent->p_daddr = child->p_daddr;
    child->p_dsize = 0;
    u.u_ssize = parent->p_ssize = child->p_ssize;
    parent->p_saddr = child->p_saddr;
    child->p_ssize = 0;
    setroot((struct user *) child->p_addr, nullroot);
}

/* Process 1, forked from process 0 with an empty root. */
void
vm_init1(struct proc *p, u_int size)
{
    u_int *root = UROOT(&u);

    if (mapzero(root, USER_DATA_START, DEND(size)) != 0 ||
        mapzero(root, SBOT(1024), USER_DATA_END) != 0)
        panic("init: no memory");
    newmap();
    p->p_dsize = u.u_dsize = size;
    p->p_daddr = USER_DATA_START;
    p->p_ssize = u.u_ssize = 1024;  /* one kbyte of stack */
    p->p_saddr = USER_DATA_END - 1024;
}

/* Exit: the image goes, the u page stays until the zombie is reaped. */
void
vm_exit(struct proc *p)
{
    u_int *old = UROOT(&u);

    setroot(&u, nullroot);
    newmap();
    spacefree(old);
    p->p_dsize = u.u_dsize = 0;
    p->p_ssize = u.u_ssize = 0;
}

/*
 * A user bus error: 0 if a page was mapped and the faulting cycle can be
 * run again, else the signal to post.  A data access to an invalid page
 * between the data and the stack grows the stack down to it (R8).
 */
int
vm_fault(struct trapframe *tf)
{
    struct busfault bf;
    u_int ssize;

    if (!busfault(tf, &bf))
        return SIGBUS;
    switch (mmu_faultkind(&bf)) {
    case MF_INVALID:
        break;
    case MF_PROTECT:
        return SIGSEGV;
    default:
        return SIGBUS;
    }
    if ((bf.bf_flags & BF_INSN) || bf.bf_addr < DEND(u.u_dsize) ||
        bf.bf_addr >= SBOT(u.u_procp->p_ssize))
        return SIGSEGV;
    ssize = USER_DATA_END - (bf.bf_addr & ~PGOFSET);
    return vm_resize(u.u_dsize, ssize) == 0 ? 0 : SIGSEGV;
}

/*
 * The zombie ran last on its u page and will not run again; vm_exit()
 * has freed its image.  Process 0 is never reaped.
 */
void
vm_reap(struct proc *p)
{
    struct user *up = (struct user *) p->p_addr;

    spacefree(UROOT(up));
    vm_page_free(p->p_addr);
}
