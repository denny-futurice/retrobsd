/*
 * Machine dependent constants for the Motorola 68030 (QEMU virt).
 *
 * Copyright (c) 1986 Regents of the University of California.
 * All rights reserved.  The Berkeley software License Agreement
 * specifies the terms and conditions for redistribution.
 */
#ifndef ENDIAN

/*
 * Definitions for byte order,
 * according to byte significance from low address to high.
 */
#define LITTLE          1234            /* least-significant byte first (vax) */
#define BIG             4321            /* most-significant byte first */
#define PDP             3412            /* LSB first in word, MSW first in long (pdp) */
#define ENDIAN          BIG             /* byte order on m68k */

/*
 * The time for a process to be blocked before being very swappable.
 * This is a number of seconds which the system takes as being a non-trivial
 * amount of real time.  You probably shouldn't change this;
 * it is used in subtle ways (fractions and multiples of it are, that is, like
 * half of a ``long time'', almost a long time, etc.)
 * It is related to human patience and other factors which don't really
 * change over time.
 */
#define MAXSLP          20

/*
 * Clock ticks per second. The HZ value must be an integer factor of 1000.
 */
#ifndef HZ
#define HZ              200
#endif

/*
 * System parameter formulae.
 */
#ifndef NBUF
#define NBUF            10                      /* number of i/o buffers */
#endif
#ifndef MAXUSERS
#define MAXUSERS        1                       /* number of user logins */
#endif
#ifndef NPROC
#define NPROC           25                      /* number of processes */
#endif
#ifndef NINODE
#define NINODE          24
#endif
#ifndef NFILE
#define NFILE           24
#endif
#define NNAMECACHE      (NINODE * 11/10)
#define NCALL           (16 + 2 * MAXUSERS)
#define NCLIST          32                      /* number or CBSIZE blocks */
#ifndef SMAPSIZ
#define SMAPSIZ         NPROC                   /* size of swap allocation map */
#endif

/*
 * Disk blocks.
 */
#define DEV_BSIZE       1024            /* the same as MAXBSIZE */
#define DEV_BSHIFT      10              /* log2(DEV_BSIZE) */
#define DEV_BMASK       (DEV_BSIZE-1)

/* Bytes to disk blocks */
#define btod(x)         (((x) + DEV_BSIZE-1) >> DEV_BSHIFT)

/*
 * Memory map (D16, D73).  Without an MMU every process runs in the same
 * fixed user region and is swapped whole.  The board places the map with
 * KERNEL_DATA_START, in the RAM the kernel runs from:
 *
 *      KERNEL_DATA_START       vector table, kernel text, data, bss and stack
 *      + 0x00080000            USER_DATA_START: user text, data, bss, heap
 *      + 0x000c0000            USER_DATA_END: top of the user stack
 *
 * The PMMU kernel maps each process's pages into the same addresses, with
 * USER_DATA_END at + 0x00880000: an 8 MB window (D101, D107).  Userland
 * is built without a model and links to the 256 KB window, so the same
 * binaries run under both kernels; only heap and stack grow beyond it.
 *
 * QEMU virt has RAM from 0.  The A3000's motherboard fast RAM fills down
 * from 0x07FFFFFF (Ramsey); 0x07000000 is 16 MB, WinUAE's a3000mem_size=16
 * (mbresmem_size puts it at 0x08000000).
 * A Config may set it with options "KERNEL_DATA_START=...".  Userland is
 * built per board too (D78): src/elf32-m68k.ld includes this file, and
 * the A3000 userland is built with -DA3000 in a board tree (make a3000).
 *
 * The linker scripts include this file through cpp (D73): keep the part
 * outside KERNEL to preprocessor lines.
 */
#ifndef KERNEL_DATA_START
#   if defined(A3000)
#       define KERNEL_DATA_START    0x07000000
#   elif defined(VIRT) || !defined(KERNEL)
#       define KERNEL_DATA_START    0x00000000
#   else
#       error "no board: KERNEL_DATA_START is unknown"
#   endif
#endif
#define KERNEL_DATA_SIZE        (512*1024)
#define KERNEL_DATA_END         (KERNEL_DATA_START + KERNEL_DATA_SIZE)

#if defined(PMMU_68030)
#define USER_DATA_SIZE          (8*1024*1024)
#else
#define USER_DATA_SIZE          (256*1024)
#endif
#define USER_DATA_START         KERNEL_DATA_END
#define USER_DATA_END           (USER_DATA_START + USER_DATA_SIZE)

/*
 * The board's I/O block, the 16 MB that the PMMU model's TT1 maps for
 * the kernel, cache inhibited (D99, D101).  The A3000's low 16 MB hold
 * chip RAM, Zorro II, the CIAs, the custom chips and the ROM; virt's
 * Goldfish and virtio devices are at 0xff000000.
 */
#if defined(A3000)
#define IO_BLOCK_START          0x00000000
#else
#define IO_BLOCK_START          0xff000000
#endif

/*
 * MAXMEM is the most core a process may have: text, data, heap and stack
 * together (D46).  It is the whole user window.
 */
#define MAXMEM                  USER_DATA_SIZE

#define stacktop(siz)           (USER_DATA_END)
#define stackbas(siz)           (USER_DATA_END-(siz))

/*
 * User area: a user structure, followed by the kernel
 * stack.  The number for USIZE is determined empirically.
 * It is larger than on PIC32 because 68030 exception stack
 * frames are up to 92 bytes.
 */
#define USIZE           4096
#define SSIZE           2048            /* initial stack size (bytes) */

/*
 * Collect kernel statistics by default.
 */
#if !defined(UCB_METER) && !defined(NO_UCB_METER)
#define UCB_METER
#endif

#ifdef KERNEL

/*
 * Status register bits.
 */
#define PSL_T           0x8000          /* trace on every instruction (T1) */
#define PSL_T0          0x4000          /* trace on change of flow */
#define PSL_S           0x2000          /* supervisor mode */
#define PSL_M           0x1000          /* master stack */
#define PSL_IPL         0x0700          /* interrupt priority mask */
#define PSL_IPL7        0x0700          /* all interrupts masked */
#define PSL_CCR         0x001f          /* condition codes X N Z V C */
#define PSL_C           0x0001          /* carry: syscall error (D23) */
#define PSL_LOWIPL      PSL_S           /* supervisor, all interrupts enabled */
#define PSL_HIGHIPL     (PSL_S | PSL_IPL7)
#define PSL_USERSR      (PSL_CCR | PSL_T)       /* bits user code may set (D22) */

/*
 * Macros to decode processor status word.
 */
#define USERMODE(ps)    (((ps) & PSL_S) == 0)
#define BASEPRI(ps)     (((ps) & PSL_IPL) == 0)

/*
 * Interrupt priority levels (D100), as on the PDP-11: handlers nest, an
 * interrupt at a higher level preempts a handler at a lower one.  A
 * handler below spltty runs at spltty (trap.c intr()), so spltty covers
 * every device whose handler reaches the tty or buffer code, and splbio
 * is not above it.  The clock is level 6 on both boards; callouts run at
 * level 1 (kern_clock.c hardclock()).
 *   A3000 (Paula): serial transmit 1, keyboard and SCSI 2, vertical
 *   blank 3, serial receive 5: splbio 2, spltty 5.
 *   virt (Goldfish PICs): tty 1, virtio 2 to 5: splbio = spltty = 5.
 */
#define IPL_SOFTCLOCK   1
#if defined(A3000)
#define IPL_BIO         2
#define IPL_TTY         5
#else
#define IPL_BIO         5
#define IPL_TTY         5
#endif
#define IPL_CLOCK       6
#define IPL_HIGH        7
#if IPL_BIO > IPL_TTY
#error "splbio above spltty"
#endif
#define PSL_IPLN(n)     (PSL_S | (n) << 8)

/* Set the status register to `s' and return the previous value. */
static inline int
_spl(int s)
{
    int sr;

    __asm__ volatile ("moveq #0,%0; movew %%sr,%0; movew %1,%%sr"
        : "=&d" (sr) : "di" (s) : "memory");
    return sr;
}

/* Raise the interrupt level to that of `s', never lower it. */
static inline int
_splraise(int s)
{
    int sr;

    __asm__ volatile ("moveq #0,%0; movew %%sr,%0" : "=&d" (sr) : : "memory");
    if ((sr & PSL_IPL) < (s & PSL_IPL))
        __asm__ volatile ("movew %0,%%sr" : : "di" (s) : "memory");
    return sr;
}

#define splsoftclock()  _splraise(PSL_IPLN(IPL_SOFTCLOCK))
#define splbio()        _splraise(PSL_IPLN(IPL_BIO))
#define spltty()        _splraise(PSL_IPLN(IPL_TTY))
#define splclock()      _splraise(PSL_IPLN(IPL_CLOCK))
#define splhigh()       _spl(PSL_HIGHIPL)
#define spllowersoftclock() _spl(PSL_IPLN(IPL_SOFTCLOCK))
/* No network: splnet() lowers, its callers use it to let interrupts in. */
#define splnet()        _spl(PSL_LOWIPL)
#define spl0()          _spl(PSL_LOWIPL)
#define splx(s)         _spl(s)

#define noop()          __asm__ volatile ("nop")

/*
 * 68030 caches (D99): startup.S turns both on.  Clear the instruction
 * cache after writing code that may already be in it, and the data cache
 * after a device has written memory the CPU may have cached.  The clear
 * bits read as 0, so setting them leaves the rest of CACR alone.
 */
#define CACR_CI         0x0008          /* clear instruction cache */
#define CACR_CD         0x0800          /* clear data cache */

static inline void
_cacr_set(int bits)
{
    int cacr;

    __asm__ volatile ("movec %%cacr,%0; or.l %1,%0; movec %0,%%cacr"
        : "=&d" (cacr) : "i" (bits) : "memory");
}

#define icache_clear()  _cacr_set(CACR_CI)
#define dcache_clear()  _cacr_set(CACR_CD)

/*
 * Wait for something to happen.
 */
void idle(void);

/*
 * Microsecond delay routine.
 */
void udelay(unsigned usec);

/*
 * Setup system timer for `hz' timer interrupts per second.
 */
void clkstart(void);

/*
 * The clock tick, from the interrupt dispatch in trap.c.
 */
struct trapframe;
void clockintr(struct trapframe *tf);

/*
 * Copy the live user FPU state to u.u_fpstate (locore.S), for fork().
 */
void savefpu(void);
void restorefpu(void);

/*
 * Turn a trap frame into format 0 for the exit path (trap.c).
 */
void trimframe(struct trapframe *tf);

/*
 * Probe for a bus error (locore.S); nofault is where trap() resumes a
 * kernel bus error, 0 when none is expected.
 */
int badaddr(void *addr, int size);
extern unsigned nofault;

#endif /* KERNEL */

#endif /* ENDIAN */
