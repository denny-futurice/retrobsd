/*
 * PMMU faults decoded as the kernel will (M12): each fault is a bus error
 * (vector 2) with a format A or B frame, busfault() in frame.h finds the
 * address, function code and direction, and mmu_faultkind() (ptestr) tells
 * an invalid page from a write-protected one and from a bus error with the
 * page valid (MC68030UM 8.2, 9.7.4).  Data faults in supervisor and user
 * space (moves), a read-modify-write (tas) on a write-protected page, an
 * instruction fetch from an invalid page by a jump and by running into it,
 * and Fat Gary's bus timeout on a valid page (0xde0001 bit 7, as uae-buserr).
 */
#include "mmu.h"

#define CODE    (VA + 0x0000)   /* valid, ends in nops */
#define INVAL   (VA + 0x1000)   /* invalid */
#define WPROT   (VA + 0x2000)   /* write protected */
#define NOBUS   (VA + 0x3000)   /* valid, onto nothing */
#define NOTHING 0xd00000

static u_short code[2048] __attribute__((aligned(4096)));
static u_int wp[1024] __attribute__((aligned(4096)));
static struct space sup, usr;
static const char *n = "uae-mmufault";

static void s_read_inval(void) { (void)*(volatile u_int *)(INVAL + 4); }
static void s_write_wprot(void) { *(volatile u_int *)(WPROT + 8) = 1; }
static void s_tas_wprot(void) { __asm__ volatile("tas %0" :: "m"(*(volatile char *)(WPROT + 12))); }
static void u_read_inval(void) { (void)uread(INVAL + 16); }
static void u_write_wprot(void) { uwrite(WPROT + 20, 1); }
static void s_read_nobus(void) { (void)*(volatile u_int *)(NOBUS + 24); }
static void jump_inval(void) { ((void (*)(void))INVAL)(); }
static void run_into_inval(void) { ((void (*)(void))(INVAL - 8))(); }

/*
 * On a mismatch the value reported is the vector, or 0xf0000000 | format,
 * 0xe0000000 | SSW (not decoded), the address, 0xc0000000 | fc << 16 |
 * flags, or 0xd0000000 | kind.
 */
static int check(const char *what, void (*fn)(void), u_int addr, int fc, int flags, int kind)
{
    struct trapframe tf;
    struct busfault bf;
    int v = probe(fn), k;

    u_short *d = (u_short *)&tf.tf_sr;
    int i;

    for (i = 0; i < 46; i++)
        d[i] = probe_frame[i];
    if (v != 2) {
        fail(n, what, v);
        return 0;
    }
    if (tf.tf_format != 0xa && tf.tf_format != 0xb) {
        fail(n, what, 0xf0000000 | tf.tf_format);
        return 0;
    }
    if (!busfault(&tf, &bf)) {
        fail(n, what, 0xe0000000 | FRAME_SSW());
        return 0;
    }
    if (bf.bf_addr != addr) {
        fail(n, what, bf.bf_addr);
        return 0;
    }
    if (bf.bf_fc != fc || bf.bf_flags != flags) {
        fail(n, what, 0xc0000000 | bf.bf_fc << 16 | bf.bf_flags);
        return 0;
    }
    k = mmu_faultkind(&bf);
    if (k != kind) {
        fail(n, what, 0xd0000000 | k);
        return 0;
    }
    return 1;
}

void start(void)
{
    int i;

    for (i = 2044; i < 2048; i++)
        code[i] = 0x4e71;               /* nop, into the invalid page */
    *(volatile u_char *)0xde0001 = 0x80;    /* Gary: bus error on timeout */
    space_init(&sup);
    space_init(&usr);
    space_map(&sup, CODE, (u_int)code, 0);
    space_map(&sup, WPROT, (u_int)wp, PG_WP);
    space_map(&sup, NOBUS, NOTHING, PG_CI);
    space_map(&usr, WPROT, (u_int)wp, PG_WP);
    (void)space_pte(&sup, INVAL);
    (void)space_pte(&usr, INVAL);
    mmu_settt0(TT_LOW);
    mmu_setsrp(&sup.rp);
    mmu_setcrp(&usr.rp);
    mmu_settc(TC_TEST);
    if (*(volatile u_int *)(WPROT + 8) != 0) {
        fail(n, "read of the write-protected page", *(volatile u_int *)(WPROT + 8));
        goto out;
    }
    if (check("supervisor read, invalid", s_read_inval, INVAL + 4, FC_SDATA, 0, MF_INVALID) &&
        check("supervisor write, protected", s_write_wprot, WPROT + 8, FC_SDATA, BF_WRITE,
              MF_PROTECT) &&
        check("tas, protected", s_tas_wprot, WPROT + 12, FC_SDATA, BF_WRITE, MF_PROTECT) &&
        check("user read, invalid", u_read_inval, INVAL + 16, FC_UDATA, 0, MF_INVALID) &&
        check("user write, protected", u_write_wprot, WPROT + 20, FC_UDATA, BF_WRITE,
              MF_PROTECT) &&
        check("supervisor read, bus error", s_read_nobus, NOBUS + 24, FC_SDATA, 0, MF_BUSERR) &&
        check("jump, invalid", jump_inval, INVAL, FC_SPROG, BF_INSN, MF_INVALID) &&
        check("run into, invalid", run_into_inval, INVAL, FC_SPROG, BF_INSN, MF_INVALID) &&
        wp[2] == 0 && wp[3] == 0 && wp[5] == 0)
        result = "uae-mmufault ok";
out:
    mmu_settc(0);
    mmu_settt0(0);
}
