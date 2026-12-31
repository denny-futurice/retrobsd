/*
 * The 68030 PMMU memory model (D66, D67, D68, D101): separate supervisor
 * and user roots, each process in its own pages.  Included only from
 * <sys/vmmodel.h>.
 *
 * So far (M12, D102, D104) the kernel runs with translation on: TT0 over
 * its fast RAM block, TT1 over the board's I/O block, both for supervisor
 * accesses only.  Each process has a u page and a user root of its own,
 * which stay in core while its image is swapped out; the switch maps the
 * u page at UADDR and loads the root (locore.S).  The user roots still
 * map the no-MMU model's window one to one, and the image operations are
 * still the window's, vm_nommu.c and vm_swap.c: one image in core.
 */
#ifndef _MACHINE_PMAP_H_
#define _MACHINE_PMAP_H_

/*
 * The page size, a build-time constant (D70): 4 KB, table index widths
 * 8/6/6; 8 KB pages (7/6/6) are measured in M15.
 */
#define PGSHIFT                 12
#define NBPG                    (1 << PGSHIFT)
#define PGOFSET                 (NBPG - 1)

/*
 * The u area of the running process: the last page below 0xFF000000,
 * outside both TT blocks, mapped by the supervisor tables (D101).
 */
#define UADDR                   (0xff000000 - NBPG)

/* startup.S calls vm_bootstrap() and moves the stack to u. */
#define VM_BOOTSTRAP            1

/*
 * A process's u page stays in core until the zombie is reaped: swapping
 * moves only the image, and there is no u0 (D104).
 */
#define VM_URESIDENT            1

/* The user access routines use moves and can fault (copy030.S, D105). */
#define VM_MOVES                1

#if defined(KERNEL) && !defined(__ASSEMBLER__) && !defined(LDSCRIPT)

/* Translation on, from startup.S, before main() and with .bss clear. */
void vm_bootstrap (void);

/*
 * The physical address of the u page mapped at UADDR, which the kernel
 * reaches through TT0 like every pool page; the running process's own u
 * is read at UADDR, so that the logical data cache sees one address.
 */
struct proc;

extern u_int curupa;
#define vm_ucur()               ((size_t) curupa)
/* /dev/kmem and kernel addresses: the RAM the pool is in, through TT0. */
#define KMEM_START              KERNEL_DATA_START
#define KMEM_END                (KERNEL_DATA_START + physmem)

#define vm_uarea(p)             ((p)->p_addr == curupa ? &u : \
                                 (struct user *) (p)->p_addr)

/*
 * Fork: a u page for the child holding a copy of u, with a user root of
 * its own; its physical address.  Marks the child SUCORE.
 */
size_t  vm_ufork (struct proc *child);

/* Free a reaped zombie's u page and its tables. */
void    vm_reap (struct proc *p);

/*
 * User access with moves in user data space (copy030.S, D105), after
 * machdep.c has checked the range; a fault returns EFAULT (vm_fubyte,
 * vm_subyte and vm_suword: -1) through u.u_onfault.  vm_copyinstr is
 * copystr from user space: 0, ENOENT if maxlength runs out, or EFAULT.
 */
int     vm_copyin (caddr_t ufrom, caddr_t kto, u_int n);
int     vm_copyout (caddr_t kfrom, caddr_t uto, u_int n);
int     vm_copyinstr (caddr_t ufrom, caddr_t kto, u_int maxlength, u_int *lencopied);
int     vm_fubyte (caddr_t addr);
int     vm_subyte (caddr_t addr, int byte);
int     vm_suword (caddr_t addr, int word);

/* Raw I/O, as in the no-MMU model: the window is mapped one to one. */
#define vslock(base, len)       (baduarange(base, len) ? EFAULT : 0)
#define vsunlock(base, len)     ((void) 0)

#endif /* KERNEL C */
#endif /* _MACHINE_PMAP_H_ */
