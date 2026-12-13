/*
 * The 68030 PMMU memory model (D66, D67, D68).  A stub so that the PMMU
 * configuration builds (M8): every operation panics.  The model is
 * written in M12.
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
    panic("vm_exec: no PMMU model");
}

int
vm_resize(u_int dsize, u_int ssize)
{
    panic("vm_resize: no PMMU model");
    return ENOMEM;
}

void
vm_fork(struct proc *parent, struct proc *child, int isvfork)
{
    panic("vm_fork: no PMMU model");
}

void
vm_vforkreturn(struct proc *parent, struct proc *child)
{
    panic("vm_vforkreturn: no PMMU model");
}

void
vm_init1(struct proc *p, u_int size)
{
    panic("vm_init1: no PMMU model");
}

int
vslock(caddr_t base, u_int len)
{
    panic("vslock: no PMMU model");
    return EFAULT;
}

void
vsunlock(caddr_t base, u_int len)
{
    panic("vsunlock: no PMMU model");
}

void
swapin(struct proc *p)
{
    panic("swapin: no PMMU model");
}

void
swapout(struct proc *p, int freecore, u_int odata, u_int ostack)
{
    panic("swapout: no PMMU model");
}
