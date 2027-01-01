/*
 * Support for the smoke tests that link the kernel's locore.S, trap.c,
 * clock.c, kern_clock.c and vm_nommu.c (with machdep.c and ktest.c): the
 * scheduler, swap, signal and time symbols they use, entry to user mode,
 * and hand-built exception frames for what QEMU does not raise (D25).
 * Not a test itself.
 */
#include "ttest.h"
#include <sys/kernel.h>
#include <sys/vmmeter.h>

int runrun;
struct timeval time;                    /* kern_time.c */
int adjdelta, lbolt;
char curpri;
int ustack[USTACK];
u_int fake_ssp;
struct vmrate cnt;
static struct proc proc0;
u_int usertop = USER_DATA_END;

/* trap.c's system call table; the syscall tests define their own. */
__attribute__((weak)) const struct sysent sysent[] = { { 0, nosys } };
__attribute__((weak)) const int nsysent = 1;

void
psignal(struct proc *p, int sig)
{
    got_signal(sig);
}

void
fatalsig(int sig)
{
    psignal(u.u_procp, sig);
}

int
issignal(struct proc *p)
{
    return 0;
}

void
postsig(int sig)
{
}

int
setpri(struct proc *p)
{
    return 0;
}

void
setrq(struct proc *p)
{
}

void
swtch()
{
}

/* vm_nommu.c's fork and exec; no trap test forks or execs. */
int
swapout(struct proc *p, int freecore, u_int odata, u_int ostack)
{
    return 0;
}

__attribute__((weak)) void
endvfork()
{
}

void
ttest_init()
{
    bzero(&u, sizeof(u));
    u.u_procp = &proc0;
}

/* rte to pc in user mode, on the user stack ustack. */
void
enter_user(void (*pc)(void), int sr)
{
    __asm__ volatile (
        "move.l %0, %%usp\n"
        "clr.w  -(%%sp)\n"              /* format 0 */
        "move.l %1, -(%%sp)\n"
        "move.w %2, -(%%sp)\n"
        "rte"
        : : "a" (ustack + USTACK), "a" (pc), "d" (sr) : "memory");
    for (;;)
        continue;
}

/*
 * Push the hardware frame f of size bytes on the kernel stack and enter
 * trapentry, as if the CPU had taken the exception; the user sp is ustack.
 */
void
fake_trap(const struct hwframe *f, int size)
{
    __asm__ volatile (
        "move.l %2, %%usp\n"
        "move.l %%sp, fake_ssp\n"
        "suba.l %1, %%sp\n"
        "move.l %%sp, %%a1\n"
        "1:     move.w (%0)+, (%%a1)+\n"
        "subq.l #2, %1\n"
        "bne.s  1b\n"
        "jmp    trapentry"
        : "+a" (f), "+d" (size) : "a" (ustack + USTACK) : "a1", "memory");
    for (;;)
        continue;
}
