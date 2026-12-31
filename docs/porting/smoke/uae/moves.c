/*
 * The PMMU model's user access routines (sys/m68k/copy030.S, D105) on a
 * real PMMU: vm_copyin, vm_copyout, vm_copyinstr, vm_fubyte, vm_subyte
 * and vm_suword reach a user root through moves, copy across a page
 * boundary, and on an invalid or write-protected user page give EFAULT
 * (or -1) through u.u_onfault, having copied the bytes before the
 * fault; u_onfault is clear afterwards.  The bus error handler here
 * does what trap() does: it resumes a data fault in user data space at
 * u_onfault with the frame cut to format 0.
 */
#include "mmu.h"
#include <sys/param.h>
#include <sys/user.h>

#define NBPG    4096

#define UVA     VA              /* valid, ubuf[0] */
#define UVA1    (VA + 0x1000)   /* valid, ubuf[1] */
#define UINVAL  (VA + 0x2000)   /* invalid */
#define UWPROT  (VA + 0x3000)   /* write protected */

#define ENOENT  2
#define EFAULT  14

int vm_copyin(caddr_t ufrom, caddr_t kto, u_int n);
int vm_copyout(caddr_t kfrom, caddr_t uto, u_int n);
int vm_copyinstr(caddr_t ufrom, caddr_t kto, u_int maxlength, u_int *lencopied);
int vm_fubyte(caddr_t addr);
int vm_subyte(caddr_t addr, int byte);
int vm_suword(caddr_t addr, int word);

struct user u;
static u_char ubuf[2][NBPG] __attribute__((aligned(4096)));
static u_char wp[NBPG] __attribute__((aligned(4096)));
static u_char kbuf[2 * NBPG + 64];
static u_int vectors[256] __attribute__((aligned(4)));
static struct space sup, usr;
static const char *n = "uae-moves";

u_int old_berr, berr_adj;
static int nrecover;

/*
 * Bus error: berr_resume() turns the frame into format 0 at u_onfault and
 * gives the bytes to drop, or 0 to pass the error on to crt.S.
 */
__asm__(
"       .text\n"
"berr:  movem.l %d0-%d1/%a0-%a1,-(%sp)\n"
"       pea     16(%sp)\n"
"       jsr     berr_resume\n"
"       addq.l  #4,%sp\n"
"       move.l  %d0,berr_adj\n"
"       movem.l (%sp)+,%d0-%d1/%a0-%a1\n"
"       tst.l   berr_adj\n"
"       beq.s   1f\n"
"       adda.l  berr_adj,%sp\n"
"       rte\n"
"1:     move.l  old_berr,-(%sp)\n"
"       rts\n");
extern char berr[];

u_int berr_resume(u_short *hw)
{
    struct trapframe tf;
    struct busfault bf;
    u_short *d = (u_short *)&tf.tf_sr;
    u_int size;
    int i;

    for (i = 0; i < FMTBSIZE / 2; i++)
        d[i] = hw[i];
    if (!u.u_onfault || !busfault(&tf, &bf) || bf.bf_fc != FC_UDATA)
        return 0;
    size = tf.tf_format == 0xB ? FMTBSIZE : FMTASIZE;
    d = hw + (size - FMT0SIZE) / 2;
    d[3] = 0;                           /* format 0, vector 0 */
    d[2] = u.u_onfault;
    d[1] = u.u_onfault >> 16;
    d[0] = tf.tf_sr;
    u.u_onfault = 0;
    nrecover++;
    return size - FMT0SIZE;
}

static int fails;

static void expect(const char *what, int cond, u_int value)
{
    if (fails == 0 && !cond) {
        fail(n, what, value);
        fails++;
    }
    if (fails == 0 && u.u_onfault != 0) {
        fail(n, "u_onfault left set", u.u_onfault);
        fails++;
    }
}

static int same(const u_char *a, const u_char *b, int len)
{
    while (len-- > 0)
        if (*a++ != *b++)
            return 0;
    return 1;
}

void start(void)
{
    u_int *vbr, len;
    int i, r;

    __asm__ volatile("movec %%vbr,%0" : "=r"(vbr));
    for (i = 0; i < 256; i++)
        vectors[i] = vbr[i];
    old_berr = vbr[2];
    vectors[2] = (u_int)berr;
    __asm__ volatile("movec %0,%%vbr" :: "r"(vectors));

    for (i = 0; i < NBPG; i++)
        wp[i] = 0x5a;
    space_init(&sup);
    space_init(&usr);
    space_map(&usr, UVA, (u_int)ubuf[0], 0);
    space_map(&usr, UVA1, (u_int)ubuf[1], 0);
    (void)space_pte(&usr, UINVAL);
    space_map(&usr, UWPROT, (u_int)wp, PG_WP);
    mmu_settt0(TT_LOW);
    mmu_setsrp(&sup.rp);
    mmu_setcrp(&usr.rp);
    mmu_settc(TC_TEST);

    /* Across the page boundary, longs then a misaligned tail. */
    for (i = 0; i < (int)sizeof(kbuf); i++)
        kbuf[i] = i * 7 + 1;
    r = vm_copyout((caddr_t)kbuf, (caddr_t)UVA + 1, 2 * NBPG - 2);
    expect("copyout", r == 0 && same(&ubuf[0][1], kbuf, NBPG - 1) &&
           same(ubuf[1], kbuf + NBPG - 1, NBPG - 1), r);
    for (i = 0; i < 2 * NBPG; i++)
        ubuf[i / NBPG][i % NBPG] = i * 3 + 2;
    r = vm_copyin((caddr_t)UVA + 3, (caddr_t)kbuf, 2 * NBPG - 5);
    expect("copyin", r == 0 && same(kbuf, &ubuf[0][3], NBPG - 3) &&
           same(kbuf + NBPG - 3, ubuf[1], NBPG - 2), r);

    /* Into the invalid page: EFAULT, the bytes before it copied. */
    for (i = 0; i < (int)sizeof(kbuf); i++)
        kbuf[i] = 0;
    r = vm_copyin((caddr_t)UVA1 + 0xff0, (caddr_t)kbuf, 32);
    expect("copyin, invalid", r == EFAULT && nrecover == 1 &&
           same(kbuf, &ubuf[1][0xff0], 16) && kbuf[16] == 0, r);
    r = vm_copyout((caddr_t)kbuf + 64, (caddr_t)UVA1 + 0xff8, 16);
    expect("copyout, invalid", r == EFAULT && nrecover == 2 &&
           same(&ubuf[1][0xff8], kbuf + 64, 8), r);
    r = vm_copyout((caddr_t)kbuf, (caddr_t)UWPROT + 4, 1);
    expect("copyout, protected", r == EFAULT && nrecover == 3 && wp[4] == 0x5a, r);

    /* Strings. */
    for (i = 0; i < 6; i++)
        ubuf[0][0x100 + i] = "hello"[i];
    r = vm_copyinstr((caddr_t)UVA + 0x100, (caddr_t)kbuf, 64, &len);
    expect("copyinstr", r == 0 && len == 6 && same(kbuf, (u_char *)"hello", 6), r);
    r = vm_copyinstr((caddr_t)UVA + 0x100, (caddr_t)kbuf + 32, 3, &len);
    expect("copyinstr, too long", r == ENOENT && len == 3, r);
    for (i = NBPG - 4; i < NBPG; i++)
        ubuf[1][i] = 'x';
    r = vm_copyinstr((caddr_t)UVA1 + NBPG - 4, (caddr_t)kbuf, 64, &len);
    expect("copyinstr, invalid", r == EFAULT && nrecover == 4 && len == 4, r);

    /* Bytes and words. */
    expect("fubyte", vm_fubyte((caddr_t)UVA + 0x101) == 'e', 0);
    r = vm_fubyte((caddr_t)UINVAL + 1);
    expect("fubyte, invalid", r == -1 && nrecover == 5, r);
    r = vm_subyte((caddr_t)UVA + 0x200, 0xa5);
    expect("subyte", r == 0 && ubuf[0][0x200] == 0xa5, r);
    r = vm_subyte((caddr_t)UWPROT + 9, 1);
    expect("subyte, protected", r == -1 && nrecover == 6 && wp[9] == 0x5a, r);
    r = vm_suword((caddr_t)UVA + 0x204, 0x12345678);
    expect("suword", r == 0 && *(u_int *)&ubuf[0][0x204] == 0x12345678, r);
    r = vm_suword((caddr_t)UWPROT + 12, 1);
    expect("suword, protected", r == -1 && nrecover == 7 && wp[12] == 0x5a, r);
    r = vm_suword((caddr_t)UINVAL - 2, 1);
    expect("suword, into invalid", r == -1 && nrecover == 8, r);

    if (fails == 0)
        result = "uae-moves ok";
    mmu_settc(0);
    mmu_settt0(0);
    __asm__ volatile("movec %0,%%vbr" :: "r"(vbr));
}
