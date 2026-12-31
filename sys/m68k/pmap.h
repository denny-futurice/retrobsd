/*
 * The 68030 PMMU memory model (D66, D67, D68, D101): separate supervisor
 * and user roots, each process in its own pages.  Included only from
 * <sys/vmmodel.h>.
 *
 * So far (M12, D102) the kernel runs with translation on: TT0 over its
 * fast RAM block, TT1 over the board's I/O block, both for supervisor
 * accesses only; the supervisor tables map the u page, and one user root
 * maps the no-MMU model's window one to one.  The address space
 * operations are still the window's, vm_nommu.c and vm_swap.c: one
 * process in core.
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

#if defined(KERNEL) && !defined(__ASSEMBLER__) && !defined(LDSCRIPT)

/* Translation on, from startup.S, before main() and with .bss clear. */
void vm_bootstrap (void);

/* Raw I/O, as in the no-MMU model: the window is mapped one to one. */
#define vslock(base, len)       (baduarange(base, len) ? EFAULT : 0)
#define vsunlock(base, len)     ((void) 0)

#endif /* KERNEL C */
#endif /* _MACHINE_PMAP_H_ */
