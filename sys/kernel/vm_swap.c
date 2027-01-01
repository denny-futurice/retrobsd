/*
 * Copyright (c) 1986 Regents of the University of California.
 * All rights reserved.  The Berkeley software License Agreement
 * specifies the terms and conditions for redistribution.
 */
#include <sys/param.h>
#include <sys/user.h>
#include <sys/proc.h>
#include <sys/map.h>
#include <sys/buf.h>
#include <sys/systm.h>
#include <sys/vm.h>
#include <sys/vmmodel.h>
#include <sys/errno.h>

/*
 * The u area goes to swap with the image, into u0 when it comes back,
 * unless the model keeps it in core (VM_URESIDENT, D104).
 */
#ifdef VM_URESIDENT
#define USWAP           0
#else
#define USWAP           USIZE
#endif

/*
 * Swap a process in: 1, or 0 if the model has no memory for its image
 * (the PMMU model's page list, D109; the no-MMU window always has room).
 */
int
swapin (struct proc *p)
{
    size_t daddr = USER_DATA_START;
    size_t saddr = USER_DATA_END - p->p_ssize;

#ifdef VM_ONECORE
    if (p->p_dsize)
        swap (p->p_daddr, daddr, p->p_dsize, B_READ);
    if (p->p_ssize)
        swap (p->p_saddr, saddr, p->p_ssize, B_READ);
#else
    if (vm_imagein (p) != 0)
        return 0;
#endif
    if (p->p_dsize)
        mfree (swapmap, btod (vm_swsize (p->p_dsize)), p->p_daddr);
    if (p->p_ssize)
        mfree (swapmap, btod (vm_swsize (p->p_ssize)), p->p_saddr);
#ifndef VM_URESIDENT
    swap (p->p_addr, (size_t) &u0, USIZE, B_READ);
    mfree (swapmap, btod (USIZE), p->p_addr);
    p->p_addr = (size_t) &u0;
#endif

    p->p_daddr = daddr;
    p->p_saddr = saddr;
    if (p->p_stat == SRUN)
        setrq (p);
    p->p_flag |= SLOAD;
    p->p_time = 0;
#ifdef UCB_METER
    cnt.v_swpin++;
#endif
    return 1;
}

/*
 * Is there swap for an image of these sizes?  For a caller that must not
 * fail once it has begun (D109).
 */
int
swapfits (u_int dsize, u_int ssize)
{
    size_t a[3];

    if (malloc3 (swapmap, btod (vm_swsize (dsize)), btod (vm_swsize (ssize)),
        btod (USWAP), a) == 0)
        return 0;
    if (dsize)
        mfree (swapmap, btod (vm_swsize (dsize)), a[0]);
    if (ssize)
        mfree (swapmap, btod (vm_swsize (ssize)), a[1]);
#ifndef VM_URESIDENT
    mfree (swapmap, btod (USWAP), a[2]);
#endif
    return 1;
}

/*
 * Swap out process p.
 * odata and ostack are the old data size and the stack size
 * of the process, and are supplied during core expansion swaps.
 * The freecore flag causes its core to be freed -- it may be
 * off when called to create an image for a child process
 * in newproc.  The PMMU model writes the pages the image has at its
 * sizes and ignores odata and ostack (D109).
 *
 * Returns 0, or ENOMEM with nothing done if swap is full.
 */
int
swapout (struct proc *p, int freecore, u_int odata, u_int ostack)
{
    size_t a[3];

    if (odata == (u_int) X_OLDSIZE)
        odata = p->p_dsize;
    if (ostack == (u_int) X_OLDSIZE)
        ostack = p->p_ssize;
    /* Swap starts at block 1: a[2] is not 0 even when USWAP is. */
    if (malloc3 (swapmap, btod (vm_swsize (p->p_dsize)),
        btod (vm_swsize (p->p_ssize)), btod (USWAP), a) == 0)
        return ENOMEM;
    p->p_flag |= SLOCK;
#ifdef VM_ONECORE
    if (odata) {
        swap (a[0], p->p_daddr, odata, B_WRITE);
    }
    if (ostack) {
        swap (a[1], p->p_saddr, ostack, B_WRITE);
    }
#else
    vm_imageout (p, a[0], a[1], freecore);
#endif
    /*
     * Increment u_ru.ru_nswap for process being tossed out of core.
     * We can be called to swap out a process other than the current
     * process, so we have to map in the victim's u structure briefly.
     * Note, savekdsa6 *must* be a static, because we remove the stack
     * in the next instruction.  The splclock is to prevent the clock
     * from coming in and doing accounting for the wrong process, plus
     * we don't want to come through here twice.  Why are we doing
     * this, anyway?
     */
    {
        int s;

        s = splclock();
        u.u_ru.ru_nswap++;
        splx (s);
    }
#ifndef VM_URESIDENT
    swap (a[2], p->p_addr, USIZE, B_WRITE);
    p->p_addr = a[2];
#endif
    p->p_daddr = a[0];
    p->p_saddr = a[1];
    p->p_flag &= ~(SLOAD|SLOCK);
    p->p_time = 0;

#ifdef UCB_METER
    cnt.v_swpout++;
#endif
    if (runout) {
        runout = 0;
        wakeup ((caddr_t)&runout);
    }
    return 0;
}
