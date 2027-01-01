/*
 * The kernel's fault handling on WinUAE's 68030 and 68881 (M11, D98),
 * run at a root shell by fault-a3000: the exceptions QEMU does not raise
 * (D25), which the QEMU tests buserr, ufpe, fpbiu, sigfpu and fpswtch
 * only give the kernel as hand-built frames, and the A3000 kernel's real
 * fsave/frestore (no FPU_NO_FSAVE).  One line per check, "<check> ok" or
 * "FAIL <check>: ..."; fault-a3000.expect has the ok lines.
 *
 *  buserr read, buserr write  a user access to nothing (Fat Gary's bus
 *      timeout, D76) posts SIGBUS with the fault address as the code; the
 *      handler sees the faulting instruction's PC, moves sc_pc past it,
 *      and the trimmed format A/B frame (D26) resumes there
 *  addrerr  a jump to an odd address posts SIGBUS; the handler resumes
 *  buserr default  without a handler, a bus error kills the process
 *  fpe      an enabled FPU divide by zero, through fpfault (fsave, the
 *      exception cleared, frestore): SIGFPE with the FPSR as the code and
 *      the PC of the next FPU instruction, the handler's reset FPU, fp0
 *      unchanged by the trapped divide, and sigreturn resumes with the
 *      FPCR the handler changed.  Not run by fault-a3000: WinUAE starts
 *      the kernel's handler at its second word (D98); for the A3000 (M18)
 *  fpswitch two processes with their own fp0-fp7 and FPCR, preempted
 *      by the clock, each keep theirs (D28)
 *  fpsignal SIGALRM taken in the middle of FPU work: the handler gets a
 *      reset FPU and a 68881 idle frame in its context, clobbers every
 *      FPU register, and sigreturn gives them back (D31)
 *  stack    about 100 KB of stack below the exec's, without a system call
 *      on the way down: the PMMU kernel maps it page by page from the
 *      faults (D106)
 *  fork     four children at once, each with its own copy of the image:
 *      several in core under the PMMU, swapped in turn without it; and a
 *      vfork child's exit hands the image back intact (D106)
 *  brk      a shrunk and regrown break reads zeroes, and a break past
 *      MAXMEM (256 KB, 8 MB under the PMMU) fails with ENOMEM
 *  segv     the PMMU kernel only (D106): the same accesses as buserr, to
 *      an address the process has not mapped, post SIGSEGV
 *  segvkill the PMMU kernel only: without a handler they kill the process,
 *      and so does a stack that runs into the data
 *  bigbrk   the PMMU kernel only: 6 MB of heap in the 8 MB window (D107),
 *      every page written, and a forked child sees its own copy
 *  swapfork the PMMU kernel only: three children of a 5 MB process, each
 *      growing by 2 MB, more than the page pool: children start out on
 *      swap or swap themselves out to grow, sched() swaps the others, and
 *      every image is kept (D109)
 *  swapexec the PMMU kernel only: a child of a 4.5 MB process execs
 *      swapbig.c's 7.5 MB bss without free pages and swaps itself out at
 *      the new size (D109)
 *  resident the PMMU kernel only: three CPU-bound children that fit in
 *      memory stay in core and take turns, none off the CPU for 1.5 s or
 *      more (D110): without the 100 ms round robin each waited 2 s;
 *      the no-MMU kernel still swaps them in turn and fails it
 */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <sys/wait.h>

#define NOTHING 0xd00000                /* no device: Fat Gary bus error */

/* The faulting instructions, each with the label after it. */
void rd(void), wr(void), jodd(void), fpe(double *);
extern char rd_insn[], rd_next[], wr_insn[], wr_next[], jodd_resume[];
extern char fpe_next[];
asm(
"	.text\n"
"rd:\n"
"rd_insn:	tst.l	0xd00000\n"
"rd_next:	rts\n"
"wr:\n"
"wr_insn:	move.l	#0x12345678,0xd00000\n"
"wr_next:	rts\n"
"jodd:	lea	1f+1,%a0\n"
"	jmp	(%a0)\n"
"1:	nop\n"
"jodd_resume:	rts\n"
"fpe:	move.l	4(%sp),%a0\n"
"	fmove.l	#0x400,%fpcr\n"           /* DZ enabled */
"	fmove.l	#1,%fp0\n"
"	fdiv.l	#0,%fp0\n"                  /* leaves fp0 unchanged */
"fpe_next:	fnop\n"                   /* takes the exception (D98) */
"	fmove.d	%fp0,(%a0)\n"
"	fmove.l	#0,%fpcr\n"
"	rts\n");

/*
 * fploop(base, mode, n): load fp0-fp7 with base to base + 7 and the FPCR
 * with mode, then n times add and subtract 1 on each register and check
 * all of them and the FPCR.  Returns the number of failed passes (it
 * stops at the first).  fploop_start to fploop_end is the loop itself.
 */
int fploop(int base, int mode, int n);
extern char fploop_start[], fploop_end[];
asm(
"	.text\n"
"fploop:	move.l	4(%sp),%d0\n"           /* base */
"	move.l	8(%sp),%a1\n"            /* mode */
"	move.l	12(%sp),%d1\n"           /* n */
"	fmovem.x %fp2-%fp7,-(%sp)\n"
"	move.l	%d2,-(%sp)\n"
"	move.l	%d0,%d2\n"
"	fmove.l	%d2,%fp0\n"
"	addq.l	#1,%d2\n"
"	fmove.l	%d2,%fp1\n"
"	addq.l	#1,%d2\n"
"	fmove.l	%d2,%fp2\n"
"	addq.l	#1,%d2\n"
"	fmove.l	%d2,%fp3\n"
"	addq.l	#1,%d2\n"
"	fmove.l	%d2,%fp4\n"
"	addq.l	#1,%d2\n"
"	fmove.l	%d2,%fp5\n"
"	addq.l	#1,%d2\n"
"	fmove.l	%d2,%fp6\n"
"	addq.l	#1,%d2\n"
"	fmove.l	%d2,%fp7\n"
"	move.l	%a1,%d2\n"
"	fmove.l	%d2,%fpcr\n"
"fploop_start:\n"
"	fadd.l	#1,%fp0\n"
"	fadd.l	#1,%fp1\n"
"	fadd.l	#1,%fp2\n"
"	fadd.l	#1,%fp3\n"
"	fadd.l	#1,%fp4\n"
"	fadd.l	#1,%fp5\n"
"	fadd.l	#1,%fp6\n"
"	fadd.l	#1,%fp7\n"
"	fsub.l	#1,%fp0\n"
"	fsub.l	#1,%fp1\n"
"	fsub.l	#1,%fp2\n"
"	fsub.l	#1,%fp3\n"
"	fsub.l	#1,%fp4\n"
"	fsub.l	#1,%fp5\n"
"	fsub.l	#1,%fp6\n"
"	fsub.l	#1,%fp7\n"
"	move.l	%d0,%d2\n"
"	fcmp.l	%d2,%fp0\n"
"	fjne	9f\n"
"	addq.l	#1,%d2\n"
"	fcmp.l	%d2,%fp1\n"
"	fjne	9f\n"
"	addq.l	#1,%d2\n"
"	fcmp.l	%d2,%fp2\n"
"	fjne	9f\n"
"	addq.l	#1,%d2\n"
"	fcmp.l	%d2,%fp3\n"
"	fjne	9f\n"
"	addq.l	#1,%d2\n"
"	fcmp.l	%d2,%fp4\n"
"	fjne	9f\n"
"	addq.l	#1,%d2\n"
"	fcmp.l	%d2,%fp5\n"
"	fjne	9f\n"
"	addq.l	#1,%d2\n"
"	fcmp.l	%d2,%fp6\n"
"	fjne	9f\n"
"	addq.l	#1,%d2\n"
"	fcmp.l	%d2,%fp7\n"
"	fjne	9f\n"
"	fmove.l	%fpcr,%d2\n"
"	cmp.l	%a1,%d2\n"
"	jne	9f\n"
"	subq.l	#1,%d1\n"
"	jne	fploop_start\n"
"fploop_end:\n"
"	moveq	#0,%d0\n"
"	jra	8f\n"
"9:	moveq	#1,%d0\n"
"8:	fmove.l	#0,%fpcr\n"
"	move.l	(%sp)+,%d2\n"
"	fmovem.x (%sp)+,%fp2-%fp7\n"
"	rts\n");

static int failed;
static volatile int hsig, hcode, hpc, hcalls;
static char *volatile resume;

#define fail(check, fmt, ...) do { \
        printf("FAIL %s: " fmt "\n", check, __VA_ARGS__); \
        failed++; \
    } while (0)

static void
on(int sig, void (*h)(int, int, struct sigcontext *))
{
    struct sigaction sa;

    memset(&sa, 0, sizeof sa);
    sa.sa_handler = (void (*)(int)) h;
    sigaction(sig, &sa, 0);
}

static void
faulted(int sig, int code, struct sigcontext *scp)
{
    hcalls++;
    hsig = sig;
    hcode = code;
    hpc = scp->sc_pc;
    scp->sc_pc = (int) resume;
}

static void
fault(const char *check, void (*f)(void), char *insn, char *next, int sig)
{
    int bad = failed;

    hcalls = hsig = hcode = hpc = 0;
    resume = next;
    f();
    if (hcalls != 1 || hsig != sig)
        fail(check, "%d signals, signal %d", hcalls, hsig);
    else if (hcode != NOTHING)
        fail(check, "code 0x%x", hcode);
    else if (hpc != (int) insn && hpc != (int) next)
        fail(check, "pc 0x%x, instruction at 0x%x", hpc, (int) insn);
    if (failed == bad)
        printf("%s ok\n", check);
}

static void
buserrs(void)
{
    fault("buserr read", rd, rd_insn, rd_next, SIGBUS);
    fault("buserr write", wr, wr_insn, wr_next, SIGBUS);
}

static void
addrerr(void)
{
    int bad = failed;

    hcalls = hsig = 0;
    resume = jodd_resume;
    jodd();
    if (hcalls != 1 || hsig != SIGBUS)
        fail("addrerr", "%d signals, signal %d", hcalls, hsig);
    if (failed == bad)
        printf("addrerr ok\n");
}

/* f, run in a child with the default action for sig, kills it with sig. */
static void
killed(const char *check, void (*f)(void), int sig)
{
    int pid, status = 0;

    fflush(stdout);
    pid = fork();
    if (pid == 0) {
        on(sig, (void (*)(int, int, struct sigcontext *)) SIG_DFL);
        f();
        _exit(0);
    }
    if (pid < 0 || wait(&status) != pid)
        fail(check, "fork %d", pid);
    else if (!WIFSIGNALED(status) || WTERMSIG(status) != sig)
        fail(check, "status 0x%x", status);
    else
        printf("%s ok\n", check);
}

static void
buserr_default(void)
{
    killed("buserr default", rd, SIGBUS);
}

/* n levels of about 1 KB of stack each; returns n. */
static int
deep(int n)
{
    volatile char pad[1000];

    pad[0] = n;
    pad[sizeof pad - 1] = n;
    return (n > 0 ? deep(n - 1) + 1 : 0) + pad[0] - pad[sizeof pad - 1];
}

static volatile int depth;

static void
overflow(void)
{
    depth = 1000000;                    /* far more than MAXMEM */
    deep(depth);
}

static void
segvs(void)
{
    fault("segv read", rd, rd_insn, rd_next, SIGSEGV);
    fault("segv write", wr, wr_insn, wr_next, SIGSEGV);
}

static void
segvkills(void)
{
    killed("segv default", rd, SIGSEGV);
    killed("segv stack", overflow, SIGSEGV);
}

static void
stack(void)
{
    int n;

    depth = 100;
    n = deep(depth);
    if (n != depth)
        fail("stack", "%d levels, not %d", n, depth);
    else
        printf("stack ok\n");
}

#define NCHILD  4

static char image[32768];

/* A fork child: its copy of image, then its own contents kept while the others run. */
static int
forkchild(int id)
{
    char st[4096];
    int i;

    for (i = 0; i < (int) sizeof image; i++)
        if (image[i] != 0x55)
            return 1;
    memset(image, id, sizeof image);
    memset(st, id, sizeof st);
    sleep(2);
    for (i = 0; i < (int) sizeof image; i++)
        if (image[i] != id)
            return 2;
    for (i = 0; i < (int) sizeof st; i++)
        if (st[i] != id)
            return 3;
    return 0;
}

static void
forks(void)
{
    int pid, i, n, status, bad = failed;
    volatile int mark = 0x1234;

    memset(image, 0x55, sizeof image);
    fflush(stdout);
    for (n = 0; n < NCHILD; n++) {
        pid = fork();
        if (pid == 0)
            _exit(forkchild(n + 1));
        if (pid < 0) {
            fail("fork", "fork %d: errno %d", n, errno);
            break;
        }
    }
    for (i = 0; i < n; i++) {
        status = 0;
        if (wait(&status) < 0)
            fail("fork", "wait %d: errno %d", i, errno);
        else if (status != 0)
            fail("fork", "child status 0x%x", status);
    }
    pid = vfork();
    if (pid == 0)
        _exit(7);
    status = 0;
    if (pid < 0 || wait(&status) != pid || status != 7 << 8)
        fail("fork", "vfork %d, status 0x%x", pid, status);
    for (i = 0; i < (int) sizeof image; i++)
        if (image[i] != 0x55) {
            fail("fork", "parent's image[%d] 0x%x", i, image[i]);
            break;
        }
    if (mark != 0x1234)
        fail("fork", "parent's stack 0x%x", mark);
    if (failed == bad)
        printf("fork ok\n");
}

static void
brks(void)
{
    char *p, *q;
    int i, bad = failed;

    p = sbrk(8192);
    if (p == (char *) -1) {
        fail("brk", "sbrk: errno %d", errno);
        return;
    }
    memset(p, 0xaa, 8192);
    sbrk(-8192);
    q = sbrk(8192);
    if (q != p)
        fail("brk", "break 0x%x, then 0x%x", (int) p, (int) q);
    else
        for (i = 0; i < 8192; i++)
            if (p[i] != 0) {
                fail("brk", "byte %d 0x%x after regrowing", i, p[i]);
                break;
            }
    sbrk(-8192);
    errno = 0;
    if (sbrk(16 << 20) != (char *) -1 || errno != ENOMEM)
        fail("brk", "16 MB more: errno %d", errno);
    if (failed == bad)
        printf("brk ok\n");
}

#define BIG     (6 << 20)

/* Every page of the big heap holds its own number. */
static int
bigcheck(int *p, int add)
{
    int i;

    for (i = 0; i < BIG / 4096; i++)
        if (p[i * 1024] != i + add)
            return i + 1;
    return 0;
}

static void
bigbrk(void)
{
    int *p, i, pid, status = 0, bad;

    p = (int *) sbrk(BIG);
    if (p == (int *) -1) {
        fail("bigbrk", "sbrk: errno %d", errno);
        return;
    }
    for (i = 0; i < BIG / 4096; i++)
        p[i * 1024] = i;
    fflush(stdout);
    pid = fork();
    if (pid == 0) {
        if (bigcheck(p, 0))
            _exit(1);
        for (i = 0; i < BIG / 4096; i++)
            p[i * 1024] = i + 7;
        _exit(bigcheck(p, 7) ? 2 : 0);
    }
    if (pid < 0 || wait(&status) != pid)
        fail("bigbrk", "fork %d: errno %d", pid, errno);
    else if (status != 0)
        fail("bigbrk", "child status 0x%x", status);
    else if ((bad = bigcheck(p, 0)) != 0)
        fail("bigbrk", "parent's page %d changed", bad - 1);
    else
        printf("bigbrk ok\n");
    sbrk(-BIG);
}

#define SWHEAP  (5 << 20)
#define SWGROW  (2 << 20)
#define NSWAP   3

/* Every page from p for n bytes holds its number plus add: 0, or page + 1. */
static int
pagecheck(int *p, int n, int add)
{
    int i;

    for (i = 0; i < n / 4096; i++)
        if (p[i * 1024] != i + add)
            return i + 1;
    return 0;
}

static void
pagefill(int *p, int n, int add)
{
    int i;

    for (i = 0; i < n / 4096; i++)
        p[i * 1024] = i + add;
}

/*
 * The child's part of swapfork: its copy of the heap, then 2 MB more
 * that read zeroes, all of it its own, kept over a sleep.
 */
static int
swapchild(int *p, int k)
{
    int *q, i;

    if (pagecheck(p, SWHEAP, 0))
        return 1;
    pagefill(p, SWHEAP, 1000 * k);
    q = (int *) sbrk(SWGROW);
    if (q == (int *) -1)
        return 2;
    for (i = 0; i < SWGROW / 4; i++)
        if (q[i] != 0)
            return 3;
    pagefill(q, SWGROW, 2000 * k);
    sleep(1);
    if (pagecheck(p, SWHEAP, 1000 * k) || pagecheck(q, SWGROW, 2000 * k))
        return 4;
    return 0;
}

static void
swapfork(void)
{
    int *p, k, pid, status, bad = failed;

    p = (int *) sbrk(SWHEAP);
    if (p == (int *) -1) {
        fail("swapfork", "sbrk: errno %d", errno);
        return;
    }
    pagefill(p, SWHEAP, 0);
    fflush(stdout);
    for (k = 1; k <= NSWAP; k++) {
        pid = fork();
        if (pid == 0)
            _exit(swapchild(p, k));
        if (pid < 0)
            fail("swapfork", "fork %d: errno %d", k, errno);
    }
    while ((pid = wait(&status)) > 0)
        if (status != 0)
            fail("swapfork", "child %d status 0x%x", pid, status);
    if ((k = pagecheck(p, SWHEAP, 0)) != 0)
        fail("swapfork", "parent's page %d changed", k - 1);
    if (failed == bad)
        printf("swapfork ok\n");
    sbrk(-SWHEAP);
}

#define NRES    3
#define RESMS   3000

/* Milliseconds from t0 to t1. */
static int
tvms(struct timeval *t0, struct timeval *t1)
{
    return (t1->tv_sec - t0->tv_sec) * 1000 + (t1->tv_usec - t0->tv_usec) / 1000;
}

/*
 * Several CPU-bound processes that fit in memory stay in core and take
 * turns at the clock's round robin (D110): each child spins for RESMS ms
 * and exits with its longest time off the CPU in units of 10 ms.
 */
static void
resident(void)
{
    struct timeval start, last, now;
    int k, pid, status, gap, worst = 0, bad = failed;

    fflush(stdout);
    for (k = 0; k < NRES; k++) {
        pid = fork();
        if (pid == 0) {
            gettimeofday(&start, 0);
            last = start;
            gap = 0;
            do {
                gettimeofday(&now, 0);
                if (tvms(&last, &now) > gap)
                    gap = tvms(&last, &now);
                last = now;
            } while (tvms(&start, &now) < RESMS);
            _exit(gap / 10 > 255 ? 255 : gap / 10);
        }
        if (pid < 0)
            fail("resident", "fork %d: errno %d", k, errno);
    }
    while ((pid = wait(&status)) > 0) {
        if (WIFSIGNALED(status))
            fail("resident", "child %d status 0x%x", pid, status);
        else if (WEXITSTATUS(status) > worst)
            worst = WEXITSTATUS(status);
    }
    if (worst >= 150)
        fail("resident", "a child was off the CPU for %d ms", worst * 10);
    if (failed == bad)
        printf("resident ok\n");
}

#define SWEXEC  ((9 << 20) / 2)

static void
swapexec(void)
{
    int *p, pid, status = 0, bad;

    p = (int *) sbrk(SWEXEC);
    if (p == (int *) -1) {
        fail("swapexec", "sbrk: errno %d", errno);
        return;
    }
    pagefill(p, SWEXEC, 0);
    fflush(stdout);
    pid = fork();
    if (pid == 0) {
        execl("/swapbig", "swapbig", (char *) 0);
        _exit(9);
    }
    if (pid < 0 || wait(&status) != pid)
        fail("swapexec", "fork %d: errno %d", pid, errno);
    else if (status != 0)
        fail("swapexec", "swapbig status 0x%x", status);
    else if ((bad = pagecheck(p, SWEXEC, 0)) != 0)
        fail("swapexec", "parent's page %d changed", bad - 1);
    else
        printf("swapexec ok\n");
    sbrk(-SWEXEC);
}

static volatile u_int hfpcr;
static volatile u_char hframe[2];

static void
fpehandler(int sig, int code, struct sigcontext *scp)
{
    u_int fpcr;

    hcalls++;
    hsig = sig;
    hcode = code;
    hpc = scp->sc_pc;
    asm volatile("fmove.l %%fpcr,%0" : "=d" (fpcr));
    hfpcr = fpcr;
    hframe[0] = scp->sc_fpstate.fps_frame[0];
    hframe[1] = scp->sc_fpstate.fps_frame[1];
    scp->sc_fpstate.fps_fpcr &= ~0xff00;        /* exceptions off */
}

static void
fpetest(void)
{
    union { double d; u_int w[2]; } r;
    volatile double x = 2.0;
    int bad = failed;

    hcalls = hsig = hcode = hpc = 0;
    hfpcr = 1;
    r.d = 0;
    fpe(&r.d);
    if (hcalls != 1 || hsig != SIGFPE)
        fail("fpe", "%d signals, signal %d", hcalls, hsig);
    else if (!(hcode & 0x400))
        fail("fpe", "code (FPSR) 0x%x without DZ", hcode);
    else if (hpc != (int) fpe_next)
        fail("fpe", "pc 0x%x, next FPU instruction at 0x%x", hpc, (int) fpe_next);
    else if (hfpcr != 0)
        fail("fpe", "handler FPCR 0x%x, not reset", hfpcr);
    else if (hframe[0] == 0 || hframe[1] != FPF_IDLE81)
        fail("fpe", "saved frame %02x %02x, not a 68881 idle frame", hframe[0], hframe[1]);
    else if (r.w[0] != 0x3ff00000 || r.w[1] != 0)
        /* trap enabled: fp0 keeps its 1 (MC68881UM 6.1.6) */
        fail("fpe", "fp0 %08x %08x after 1/0, not the unchanged 1", r.w[0], r.w[1]);
    else if ((x = x * x + 1) != 5.0)
        fail("fpe", "FPU after the exception: %d", (int) x);
    if (failed == bad)
        printf("fpe ok\n");
}

/* Run fploop for about sec seconds; the number of failed passes. */
static int
fpwork(int base, int mode, int sec)
{
    time_t end = time(0) + sec;
    int errors = 0;

    while (time(0) < end)
        errors += fploop(base, mode, 20000);
    return errors;
}

static long
nivcsw(void)
{
    struct rusage ru;

    getrusage(RUSAGE_SELF, &ru);
    return ru.ru_nivcsw;
}

static void
fpswitch(void)
{
    int pid, status = 0, errors;
    long sw;

    fflush(stdout);
    pid = fork();
    if (pid == 0) {
        sw = nivcsw();
        errors = fpwork(200, 0x10, 3);          /* round to zero */
        _exit(errors ? 1 : nivcsw() == sw ? 2 : 0);
    }
    sw = nivcsw();
    errors = fpwork(100, 0x20, 3);              /* round to minus infinity */
    sw = nivcsw() - sw;
    if (pid < 0 || wait(&status) != pid)
        fail("fpswitch", "fork %d", pid);
    else if (errors)
        fail("fpswitch", "parent: %d failed passes", errors);
    else if (!sw)
        fail("fpswitch", "%s", "parent was never preempted");
    else if (status == 2 << 8)
        fail("fpswitch", "%s", "child was never preempted");
    else if (status)
        fail("fpswitch", "child status 0x%x", status);
    else
        printf("fpswitch ok\n");
}

static volatile int inloop, badfpcr, badframe;

static void
alrm(int sig, int code, struct sigcontext *scp)
{
    u_int fpcr;

    hcalls++;
    if (scp->sc_pc >= (int) fploop_start && scp->sc_pc <= (int) fploop_end) {
        inloop++;
        if (scp->sc_fpstate.fps_fpcr != 0x30)
            badfpcr++;
        if (scp->sc_fpstate.fps_frame[0] == 0 ||
            scp->sc_fpstate.fps_frame[1] != FPF_IDLE81)
            badframe++;
    }
    asm volatile("fmove.l %%fpcr,%0" : "=d" (fpcr));
    if (fpcr != 0)
        badfpcr++;
    asm volatile("fmove.l #-1,%%fp0; fmove.x %%fp0,%%fp1; fmove.x %%fp0,%%fp2;"
                 "fmove.x %%fp0,%%fp3; fmove.x %%fp0,%%fp4; fmove.x %%fp0,%%fp5;"
                 "fmove.x %%fp0,%%fp6; fmove.x %%fp0,%%fp7; fmove.l #0x10,%%fpcr"
                 ::: "fp0", "fp1", "fp2", "fp3", "fp4", "fp5", "fp6", "fp7");
}

static void
fpsignal(void)
{
    struct itimerval it;
    int errors;

    hcalls = inloop = badfpcr = badframe = 0;
    on(SIGALRM, alrm);
    memset(&it, 0, sizeof it);
    it.it_interval.tv_usec = it.it_value.tv_usec = 30000;
    setitimer(ITIMER_REAL, &it, 0);
    errors = fpwork(300, 0x30, 3);              /* round to plus infinity */
    memset(&it, 0, sizeof it);
    setitimer(ITIMER_REAL, &it, 0);
    if (errors)
        fail("fpsignal", "%d failed passes in %d signals", errors, hcalls);
    else if (!inloop)
        fail("fpsignal", "none of %d signals came in the loop", hcalls);
    else if (badfpcr)
        fail("fpsignal", "%d bad FPCRs", badfpcr);
    else if (badframe)
        fail("fpsignal", "%d saved frames not 68881 idle", badframe);
    else
        printf("fpsignal ok\n");
}

static const struct {
    const char *name;
    void (*f)(void);
} checks[] = {
    { "buserr", buserrs },
    { "addrerr", addrerr },
    { "default", buserr_default },
    { "fpe", fpetest },
    { "fpswitch", fpswitch },
    { "fpsignal", fpsignal },
    { "stack", stack },
    { "fork", forks },
    { "brk", brks },
    { "segv", segvs },
    { "segvkill", segvkills },
    { "bigbrk", bigbrk },
    { "swapfork", swapfork },
    { "swapexec", swapexec },
    { "resident", resident },
};

/* Run the checks named as arguments, or all of them but the PMMU's (segv*, bigbrk). */
int
main(int argc, char **argv)
{
    static char buf[BUFSIZ];
    int i, j;

    /* Results go out at exit, after the kernel's lines for the faults. */
    setvbuf(stdout, buf, _IOFBF, sizeof buf);
    on(SIGBUS, faulted);
    on(SIGSEGV, faulted);
    on(SIGFPE, fpehandler);
    for (i = 0; i < (int) (sizeof checks / sizeof checks[0]); i++) {
        for (j = 1; j < argc && strcmp(argv[j], checks[i].name) != 0; j++)
            ;
        if ((argc == 1 && strncmp(checks[i].name, "segv", 4) != 0 &&
             strcmp(checks[i].name, "bigbrk") != 0 &&
             strncmp(checks[i].name, "swap", 4) != 0 &&
             strcmp(checks[i].name, "resident") != 0) || j < argc)
            checks[i].f();
    }
    return failed != 0;
}
