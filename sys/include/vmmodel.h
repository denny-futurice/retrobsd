/*
 * The memory model interface (M8, D68).  The one place that knows which
 * model the kernel is built for: it includes the model's header and
 * declares the address space operations every model provides.  A model
 * header may define an operation as a macro instead.
 */
#ifndef _SYS_VMMODEL_H_
#define _SYS_VMMODEL_H_

/*
 * The model header's constants are also read by the kernel's assembler
 * (startup.S: VM_BOOTSTRAP) and its linker script (kernel.ld: UADDR, the
 * address of u), which defines LDSCRIPT; the declarations are C only.
 */
#if defined(KERNEL) || defined(LDSCRIPT)

/*
 * The model is a kconfig option (D68), the CPU the "cpu" line (D69).
 * Exactly one of each, and the pair must be one the CPU can run: the
 * 68EC030 has no MMU, and the 68040 PMMU model does not exist yet (M18).
 */
#if (defined(MMU_NONE) + defined(PMMU_68030) + defined(PMMU_68040)) != 1
#error "exactly one memory model option is needed: MMU_NONE or PMMU_68030"
#endif
#if (defined(M68030) + defined(M68EC030) + defined(M68040)) != 1
#error "exactly one cpu is needed: M68030, M68EC030 or M68040"
#endif
#if defined(PMMU_68030) && !defined(M68030)
#error "PMMU_68030 needs cpu M68030"
#endif
#if defined(PMMU_68040)
#error "PMMU_68040 is not implemented yet (M18)"
#endif

#if defined(MMU_NONE)
#include <machine/vm_nommu.h>
#elif defined(PMMU_68030)
#include <machine/pmap.h>
#endif
#endif /* KERNEL || LDSCRIPT */

#if defined(KERNEL) && !defined(__ASSEMBLER__) && !defined(LDSCRIPT)

struct proc;
struct exec_params;

/*
 * Exec has checked the new image's layout: make the data and stack of
 * the current process that size and zero the bss, heap and stack.  A
 * vfork child hands the parent's image back here (endvfork()).  Returns
 * 0, or ENOMEM with the old image intact.
 */
int vm_exec (struct exec_params *epp);

/*
 * Set the current process's data size and grow its stack to at least
 * ssize bytes; new data is zeroed.  Returns 0, or ENOMEM if they do not
 * fit, leaving the sizes as they were.
 */
int vm_resize (u_int dsize, u_int ssize);

/*
 * Give the child of fork a copy of the parent's image, called from the
 * parent.  For vfork the child takes the image itself, and the parent
 * gets it back with vm_vforkreturn() when the child execs or exits.
 * vm_forkprep() takes what the child needs before newproc() commits to
 * it: 0, or ENOMEM.
 */
#ifndef vm_forkprep
int vm_forkprep (struct proc *child, int isvfork);
#endif
void vm_fork (struct proc *parent, struct proc *child, int isvfork);
void vm_vforkreturn (struct proc *parent, struct proc *child);

/* Exit: let the current process's image go. */
#ifndef vm_exit
void vm_exit (struct proc *p);
#endif

/*
 * A bus error in user mode, with the full frame: 0 if the faulting
 * cycle can be run again (rte), else the signal to post.
 */
#ifndef vm_fault
struct trapframe;
int vm_fault (struct trapframe *tf);
#endif

/*
 * Make process 1's first image: size bytes of data for icode and a small
 * stack.  main() copies icode in with copyout().
 */
void vm_init1 (struct proc *p, u_int size);

/*
 * The board has set physmem: fit the model to it and print its line,
 * from kconfig() after the board's own.
 */
#ifndef vm_startup
void vm_startup (void);
#endif

/*
 * Make a user buffer safe for a raw transfer by a driver, and release
 * it afterwards.  vslock() returns 0 or EFAULT.
 */
#ifndef vslock
int vslock (caddr_t base, u_int len);
#endif
#ifndef vsunlock
void vsunlock (caddr_t base, u_int len);
#endif

#endif /* KERNEL C */
#endif /* _SYS_VMMODEL_H_ */
