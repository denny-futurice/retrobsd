/*
 * The no-MMU memory model (D66, D68): one fixed user window, from
 * USER_DATA_START to USER_DATA_END, shared by all processes; the process
 * in it is swapped whole.  Included only from <sys/vmmodel.h>.
 */
#ifndef _MACHINE_VM_NOMMU_H_
#define _MACHINE_VM_NOMMU_H_

/* The u area, the running process's, at the top of the kernel region. */
#define UADDR                   (KERNEL_DATA_END - USIZE)

#if defined(KERNEL) && !defined(__ASSEMBLER__) && !defined(LDSCRIPT)

/* Nothing to fit: the window is in the kernel's RAM. */
#define vm_startup()            ((void) 0)

/* /dev/kmem and kernel addresses: the kernel region. */
#define KMEM_START              KERNEL_DATA_START
#define KMEM_END                KERNEL_DATA_END

/*
 * The u areas: the running process's is u, the one swapped in last u0
 * (exchanged by longjmp), the others are on swap.  Nothing to free when
 * a zombie is reaped.
 */
#define vm_ucur()               ((size_t) &u)
#define vm_uarea(p)             ((p)->p_flag & SLOAD ? \
                                 (struct user *) (p)->p_addr : (struct user *) 0)
#define vm_reap(p)              ((void) 0)

/*
 * One image in core, swapped whole (sched in vm_sched.c); fork copies it
 * by swapping it out, so nothing is needed before, and nothing is freed
 * at exit.  A bus error is not restarted (D26).
 */
#define VM_ONECORE              1
#define vm_swsize(n)            (n)
#define vm_forkprep(c, v)       0
#define vm_exit(p)              ((void) 0)
#define vm_fault(tf)            SIGBUS

/*
 * User access after machdep.c has checked the range: the window is
 * plain memory to the kernel, so nothing can fault.
 */
#define vm_copyin(uf, kt, n)    (bcopy(uf, kt, n), 0)
#define vm_copyout(kf, ut, n)   (bcopy(kf, ut, n), 0)
#define vm_copyinstr(uf, kt, max, lenp) copystr(uf, kt, max, lenp)
#define vm_fubyte(a)            (*(u_char *) (a))
#define vm_subyte(a, b)         (*(a) = (b), 0)
#define vm_suword(a, w)         (*(int *) (a) = (w), 0)

/*
 * Raw I/O transfers straight to and from the window: the buffer only has
 * to lie in it, and the image is kept in core by SLOCK in physio().
 */
#define vslock(base, len)       (baduarange(base, len) ? EFAULT : 0)
#define vsunlock(base, len)     ((void) 0)

#endif /* KERNEL C */
#endif /* _MACHINE_VM_NOMMU_H_ */
