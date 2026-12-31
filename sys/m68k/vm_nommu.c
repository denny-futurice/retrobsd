/*
 * The no-MMU memory model (D66, D68): the address space operations of
 * <sys/vmmodel.h> over the one fixed user window.  The code is what
 * exec, brk, fork and main() did inline before M8.  The PMMU model uses
 * them too until it has its own (D102), over a user root that maps the
 * window one to one.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/user.h>
#include <sys/proc.h>
#include <sys/exec.h>
#include <sys/vmmodel.h>

void
vm_exec(struct exec_params *epp)
{
    struct proc *p = u.u_procp;

    p->p_dsize = epp->data.len + epp->bss.len;
    p->p_daddr = (size_t) epp->data.vaddr;
    p->p_ssize = epp->stack.len;
    p->p_saddr = (size_t) epp->stack.vaddr;

    if (epp->bss.len > 0)
        bzero((void *) epp->bss.vaddr, epp->bss.len);
    if (epp->heap.len > 0)
        bzero((void *) epp->heap.vaddr, epp->heap.len);
    bzero((void *) epp->stack.vaddr, epp->stack.len);
}

/*
 * The data starts at USER_DATA_START and the stack ends at USER_DATA_END,
 * and MAXMEM is the whole window, so the MAXMEM check also keeps the data
 * and the stack apart.
 */
int
vm_resize(u_int dsize, u_int ssize)
{
    struct proc *p = u.u_procp;

    if (u.u_tsize + dsize + ssize > MAXMEM)
        return ENOMEM;

    p->p_dsize = dsize;
    if (dsize > u.u_dsize)
        bzero((void *) (p->p_daddr + u.u_dsize), dsize - u.u_dsize);
    u.u_dsize = dsize;

    if (p->p_ssize < ssize) {
        p->p_ssize = ssize;
        p->p_saddr = USER_DATA_END - ssize;
        u.u_ssize = ssize;
    }
    return 0;
}

/*
 * The child's image is made by swapping out the parent's with X_DONTFREE:
 * the copy on swap becomes the child, the parent stays in core.
 */
void
vm_fork(struct proc *parent, struct proc *child, int isvfork)
{
    child->p_dsize = parent->p_dsize;
    child->p_ssize = parent->p_ssize;
    child->p_daddr = parent->p_daddr;
    child->p_saddr = parent->p_saddr;

    /*
     * Partially simulate the environment of the new process so that
     * when it is actually created (by copying) it will look right.
     */
    u.u_procp = child;

    /*
     * Swap out the current process to generate the copy.
     * The live FPU state goes into u first, for the child.
     */
    savefpu();
    parent->p_stat = SIDL;
#ifdef VM_URESIDENT
    child->p_addr = vm_ufork(child);
#else
    child->p_addr = parent->p_addr;
#endif
    child->p_stat = SRUN;
    swapout(child, X_DONTFREE, X_OLDSIZE, X_OLDSIZE);
    child->p_flag |= SSWAP;
    parent->p_stat = SRUN;
    u.u_procp = parent;

    if (isvfork) {
        parent->p_dsize = 0;
        parent->p_ssize = 0;
    }
}

void
vm_vforkreturn(struct proc *parent, struct proc *child)
{
    u.u_dsize = parent->p_dsize = child->p_dsize;
    parent->p_daddr = child->p_daddr;
    child->p_dsize = 0;
    u.u_ssize = parent->p_ssize = child->p_ssize;
    parent->p_saddr = child->p_saddr;
    child->p_ssize = 0;
}

void
vm_init1(struct proc *p, u_int size)
{
    p->p_dsize = size;
    p->p_daddr = USER_DATA_START;
    p->p_ssize = 1024;              /* one kbyte of stack */
    p->p_saddr = USER_DATA_END - 1024;
}
