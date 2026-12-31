/*
 * The 68030 PMMU: register and descriptor layouts and the primitives in
 * mmu030.S (M12, D101).  PMMU builds only: QEMU's 68030 has no PMMU (D25),
 * so this is tested on WinUAE (uae-mmu, uae-mmutt, uae-mmufault).
 * References are to the MC68030 User's Manual, section 9.
 */
#ifndef _MACHINE_MMU030_H_
#define _MACHINE_MMU030_H_

#include <machine/frame.h>

/* Translation control register (9.7.2). */
#define TC_E            0x80000000      /* translation enabled */
#define TC_SRE          0x02000000      /* supervisor root pointer enabled */
#define TC_FCL          0x01000000      /* function code lookup */
#define TC_PS(n)        ((n) << 20)     /* page size, log2 bytes */
#define TC_IS(n)        ((n) << 16)     /* initial shift */
#define TC_TIA(n)       ((n) << 12)     /* table index bits, levels A-D */
#define TC_TIB(n)       ((n) << 8)
#define TC_TIC(n)       ((n) << 4)
#define TC_TID(n)       (n)

/* Transparent translation registers TT0 and TT1 (9.7.3). */
#define TT_BASE(a)      ((a) & 0xff000000)      /* logical address base */
#define TT_MASK(m)      (((m) & 0xff) << 16)    /* address bits ignored */
#define TT_E            0x8000          /* enabled */
#define TT_CI           0x0400          /* cache inhibit */
#define TT_RW           0x0200          /* read (1) or write (0), if not RWM */
#define TT_RWM          0x0100          /* match reads and writes */
#define TT_FCBASE(fc)   ((fc) << 4)
#define TT_FCMASK(m)    (m)
/* Supervisor function codes only: FC base 4, FC2 compared (mask 3). */
#define TT_SUPER        (TT_FCBASE(4) | TT_FCMASK(3))
#define TT_ANYFC        TT_FCMASK(7)

/* Root pointers CRP and SRP (9.7.1): limit, then the root table address. */
struct mmu_rootptr {
    u_int   rp_limit;               /* L/U, limit, descriptor type */
    u_int   rp_addr;                /* root table, 16-byte aligned */
};
#define RP_LOWER        0x80000000      /* limit is a lower limit */
#define RP_LIMIT(n)     (((n) & 0x7fff) << 16)
#define RP_NOLIMIT      RP_LIMIT(0x7fff)        /* upper limit, all indexes */

/* Short-format descriptors (9.5.1): the low two bits are the type. */
#define DT_INVALID      0
#define DT_PAGE         1               /* page, or early termination */
#define DT_TABLE4       2               /* table of short descriptors */
#define DT_TABLE8       3               /* table of long descriptors */
#define DT_MASK         3
#define PG_WP           0x04            /* write protected */
#define PG_U            0x08            /* used */
#define PG_M            0x10            /* modified, page descriptors only */
#define PG_CI           0x40            /* cache inhibit, page descriptors only */
#define PG_FRAME        0xffffff00      /* page address */
#define TBL_ADDR        0xfffffff0      /* table address */

/* MMU status register after ptest (9.7.4, table 9-3). */
#define MMUSR_B         0x8000          /* bus error during the search */
#define MMUSR_L         0x4000          /* limit violation */
#define MMUSR_S         0x2000          /* supervisor only */
#define MMUSR_W         0x0800          /* write protected */
#define MMUSR_I         0x0400          /* invalid */
#define MMUSR_M         0x0200          /* modified */
#define MMUSR_T         0x0040          /* transparent, level 0 only */
#define MMUSR_N         0x0007          /* levels searched */

/* Function codes (table 4-1). */
#define FC_UDATA        1
#define FC_UPROG        2
#define FC_SDATA        5
#define FC_SPROG        6

/* mmu030.S.  Loading TC, CRP or SRP also flushes the ATC. */
void    mmu_settc(u_int tc);
u_int   mmu_gettc(void);
void    mmu_setcrp(const struct mmu_rootptr *rp);
void    mmu_setsrp(const struct mmu_rootptr *rp);
void    mmu_settt0(u_int tt);
void    mmu_settt1(u_int tt);
void    mmu_flushall(void);             /* every ATC entry */
void    mmu_flushuser(void);            /* user entries, FC 0-3 */
void    mmu_flushfc(int fc);            /* entries of one function code */
void    mmu_flushva(int fc, u_int va);  /* one page of one function code */
u_short mmu_ptestr(int fc, u_int va);   /* table search, MMUSR */

/*
 * Why a bus error happened, from a table search for the faulting address:
 * an invalid descriptor (or a limit violation) on the way, a write to a
 * write-protected page, or a bus error with the page valid.  A bus error
 * during the search itself counts as a bus error.  A read-modify-write
 * cycle counts as a write: write protection stops it too (9.4, the ATC
 * entry's WP bit), and busfault() sets BF_WRITE for it.
 */
#define MF_INVALID      1
#define MF_PROTECT      2
#define MF_BUSERR       3

static inline int
mmu_faultkind(const struct busfault *bf)
{
    u_short sr = mmu_ptestr(bf->bf_fc, bf->bf_addr);

    if (sr & MMUSR_B)
        return MF_BUSERR;
    if (sr & MMUSR_I)
        return MF_INVALID;
    if ((sr & MMUSR_W) && (bf->bf_flags & BF_WRITE))
        return MF_PROTECT;
    return MF_BUSERR;
}

#endif /* _MACHINE_MMU030_H_ */
