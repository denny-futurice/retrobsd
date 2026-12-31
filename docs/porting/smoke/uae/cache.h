/*
 * WinUAE cache tests (D99): CACR and TT1 set-up, and the two ways a
 * 68030 cache goes stale, in fast RAM at 0x07000000 (a3000mem_size).
 */
#define CACR_EI 0x0001
#define CACR_CI 0x0008
#define CACR_ED 0x0100
#define CACR_CD 0x0800
#define CACR_WA 0x2000

#define DATA 0x07000100UL
#define CODE 0x07000200UL

static inline void set_cacr(unsigned long v)
{
    __asm__ volatile ("movec %0,%%cacr" : : "d"(v) : "memory");
}

static inline void set_tt1(unsigned long v)
{
    static unsigned long tt;

    tt = v;
    __asm__ volatile ("pmove %0,%%tt1" : : "m"(tt) : "memory");
}

/* A long read in user data space (FC 1), as a user program reads. */
static inline unsigned long rd_user(unsigned long a)
{
    unsigned long v;

    __asm__ volatile ("moveq #1,%%d1; movec %%d1,%%sfc; moves.l (%1),%0"
        : "=d"(v) : "a"(a) : "d1", "memory");
    return v;
}

/*
 * The user reads DATA, the supervisor (FC 5) writes it with a long or
 * a word, the user reads it again with cacr: return the second read.
 * The memory holds 2 (long) or 0x00020001 (word); 1 is stale.
 */
static inline unsigned long alias(unsigned long cacr, int word)
{
    set_cacr(CACR_CI | CACR_CD);
    *(volatile unsigned long *)DATA = 1;
    set_cacr(cacr | CACR_CD);
    rd_user(DATA);
    if (word)
        *(volatile unsigned short *)DATA = 2;
    else
        *(volatile unsigned long *)DATA = 2;
    return rd_user(DATA);
}

/*
 * Run "moveq #1,d0; rts" from CODE, write moveq #2 over it and run it
 * again: return the second result (1 is stale), with the third, after
 * clearing the instruction cache, in the upper half.
 */
static inline unsigned long icache(void)
{
    volatile unsigned short *p = (volatile unsigned short *)CODE;
    int (*f)(void) = (int (*)(void))CODE;
    unsigned long b, c;

    set_cacr(CACR_CI | CACR_CD);
    p[0] = 0x7001;
    p[1] = 0x4e75;
    set_cacr(CACR_EI | CACR_CI);
    f();
    p[0] = 0x7002;
    b = f();
    set_cacr(CACR_EI | CACR_CI);
    c = f();
    set_cacr(CACR_CI | CACR_CD);
    return c << 16 | b;
}
