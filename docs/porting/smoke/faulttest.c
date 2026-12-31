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
 */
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
buserr(const char *check, void (*f)(void), char *insn, char *next)
{
    int bad = failed;

    hcalls = hsig = hcode = hpc = 0;
    resume = next;
    f();
    if (hcalls != 1 || hsig != SIGBUS)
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
    buserr("buserr read", rd, rd_insn, rd_next);
    buserr("buserr write", wr, wr_insn, wr_next);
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

static void
buserr_default(void)
{
    int pid, status = 0;

    fflush(stdout);
    pid = fork();
    if (pid == 0) {
        on(SIGBUS, (void (*)(int, int, struct sigcontext *)) SIG_DFL);
        rd();
        _exit(0);
    }
    if (pid < 0 || wait(&status) != pid)
        fail("buserr default", "fork %d", pid);
    else if (!WIFSIGNALED(status) || WTERMSIG(status) != SIGBUS)
        fail("buserr default", "status 0x%x", status);
    else
        printf("buserr default ok\n");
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
};

/* Run the checks named as arguments, or all of them. */
int
main(int argc, char **argv)
{
    static char buf[BUFSIZ];
    int i, j;

    /* Results go out at exit, after the kernel's lines for the faults. */
    setvbuf(stdout, buf, _IOFBF, sizeof buf);
    on(SIGBUS, faulted);
    on(SIGFPE, fpehandler);
    for (i = 0; i < (int) (sizeof checks / sizeof checks[0]); i++) {
        for (j = 1; j < argc && strcmp(argv[j], checks[i].name) != 0; j++)
            ;
        if (argc == 1 || j < argc)
            checks[i].f();
    }
    return failed != 0;
}
