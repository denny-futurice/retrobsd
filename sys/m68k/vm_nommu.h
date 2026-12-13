/*
 * The no-MMU memory model (D66, D68): one fixed user window, from
 * USER_DATA_START to USER_DATA_END, shared by all processes; the process
 * in it is swapped whole.  Included only from <sys/vmmodel.h>.
 */
#ifndef _MACHINE_VM_NOMMU_H_
#define _MACHINE_VM_NOMMU_H_

#ifdef KERNEL

/*
 * Raw I/O transfers straight to and from the window: the buffer only has
 * to lie in it, and the image is kept in core by SLOCK in physio().
 */
#define vslock(base, len)       (baduarange(base, len) ? EFAULT : 0)
#define vsunlock(base, len)     ((void) 0)

#endif /* KERNEL */
#endif /* _MACHINE_VM_NOMMU_H_ */
