/*
 * The memory model interface (M8, D68).  The one place that knows which
 * model the kernel is built for: it includes the model's header and
 * declares the address space operations every model provides.  A model
 * header may define an operation as a macro instead.
 */
#ifndef _SYS_VMMODEL_H_
#define _SYS_VMMODEL_H_

#ifdef KERNEL

/*
 * Only the no-MMU model exists so far; the configuration-time choice
 * between MMU_NONE and PMMU_68030 is the next M8 task.
 */
#include <machine/vm_nommu.h>

struct proc;
struct exec_params;

/*
 * Exec has checked the new image's layout and is committed to it: make
 * the data and stack of the current process that size and zero the bss,
 * heap and stack.
 */
void vm_exec (struct exec_params *epp);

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
 */
void vm_fork (struct proc *parent, struct proc *child, int isvfork);
void vm_vforkreturn (struct proc *parent, struct proc *child);

/*
 * Make process 1's first image: size bytes of data for icode and a small
 * stack.  main() copies icode in with copyout().
 */
void vm_init1 (struct proc *p, u_int size);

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

#endif /* KERNEL */
#endif /* _SYS_VMMODEL_H_ */
