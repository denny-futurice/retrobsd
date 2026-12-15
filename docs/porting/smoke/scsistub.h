/*
 * A fake SCSI host adapter, hba0, for the tests of sys/m68k/scsi
 * (scsi_subr.c and sd.c, D82), with the buffer cache routines sd.c calls.
 * Include in one file per test.
 *
 * It keeps the hba contract of scsivar.h and 4.4BSD's esp.c: icmd runs a
 * command at once; start hands the bus out at once or queues; go keeps
 * the command until biowait() runs the stub's "interrupt", which marks
 * the hba idle, calls the unit's intr routine with hba_busy still set and
 * then hands the bus to the next in the queue.
 *
 * hba0 is ID 7 and has, at LUN 0:
 *   target 2  disk A, DISKA 512-byte sectors, an MBR in sector 0 with
 *             partition 1 at PA_START and 2 at PB_START  -> sd0
 *   target 3  answers, but INQUIRY says no unit is connected
 *   target 4  a tape: not configured
 *   target 5  a disk with 2048-byte blocks: not usable
 *   target 6  disk B, DISKB sectors, no MBR; its first READ CAPACITY gets
 *             a unit attention                                 -> sd1
 * Every sector other than A's sector 0 holds 64 lines "%07d\n" of its
 * sector number.  Other targets do not answer selection.
 */
#include <sys/buf.h>
#include <sys/conf.h>
#include <sys/kconfig.h>
#include <sys/disk.h>
#include <sys/dk.h>
#include <sys/ioctl.h>
#include <sys/errno.h>
#include <machine/disklabel.h>
#include <machine/scsi/scsi.h>
#include <machine/scsi/disk.h>
#include <machine/scsi/scsivar.h>
#include <machine/scsi/sd.h>

#define DISKA           128
#define DISKB           64
#define PA_START        16
#define PA_SIZE         64
#define PB_START        80
#define PB_SIZE         32
#define HBA_ID          7

#define SD0             makedev(2, 0)
#define SD0A            makedev(2, 1)
#define SD0B            makedev(2, 2)
#define SD0C            makedev(2, 3)
#define SD1             makedev(2, 8)

extern struct driver sddriver;

static u_char diska[DISKA][512], diskb[DISKB][512];

/* What the tests look at and set. */
int ncmds;                      /* commands run, of all kinds */
int nsense;                     /* REQUEST SENSEs */
int nluns;                      /* commands to a LUN other than 0 */
int badcmd;                     /* a command the stub did not expect */
int maxqueue;                   /* longest hba queue seen */
int fail_count;                 /* fail the next READ/WRITEs ... */
int fail_key;                   /* ... with CHECK CONDITION and this key */
int fail_select;                /* the next READ/WRITE gets no target */
static int sense_key;           /* for the next REQUEST SENSE */
static int b_attention = 1;

/*
 * The hba.
 */
static struct hba_softc hba;
static struct scsi_cdb cdbspace;
static struct {
    int targ;
    struct buf *bp;
} pending;
static int pendingcmd;

static void
put32(u_char *p, u_int v)
{
    p[0] = v >> 24;
    p[1] = v >> 16;
    p[2] = v >> 8;
    p[3] = v;
}

static void
inquiry(u_char *p, int len, int type, int qual)
{
    struct scsi_inq_ansi si;
    u_char *b = (u_char *) &si;
    int i;

    for (i = 0; i < sizeof(si); i++)
        b[i] = ' ';
    si.si_type = type | qual;
    si.si_qual = 0;
    si.si_version = 2;
    si.si_v2info = 2;
    si.si_len = sizeof(si) - 5;
    bcopy("STUB", si.si_vendor, 4);
    bcopy("FAKE DISK", si.si_product, 9);
    bcopy("1.0", si.si_rev, 3);
    bcopy(&si, p, len < sizeof(si) ? len : sizeof(si));
}

/* Check condition with key. */
static int
check_cond(int key)
{
    sense_key = key;
    return STS_CHECKCOND;
}

/*
 * Run one command on target targ; return the status, or -1 if no target
 * answers.
 */
static int
run(int targ, struct scsi_cdb *cdb, caddr_t addr, int len, int rw)
{
    struct scsi_cdb10 *c10 = CDB10(cdb);
    u_char (*disk)[512];
    u_int lba, n, nsec, blksize;

    if (targ != 2 && targ != 3 && targ != 4 && targ != 5 && targ != 6)
        return -1;
    ncmds++;
    if (cdb->cdb_bytes[1] >> 5)
        nluns++;
    disk = targ == 2 ? diska : diskb;
    nsec = targ == 2 ? DISKA : DISKB;
    blksize = targ == 5 ? 2048 : 512;
    switch (cdb->cdb_bytes[0]) {
    case CMD_TEST_UNIT_READY:
        return STS_GOOD;
    case CMD_REQUEST_SENSE:
        nsense++;
        bzero(addr, len);
        addr[0] = 0x70;                 /* class 7, code 0 */
        addr[2] = sense_key;
        sense_key = 0;
        return STS_GOOD;
    case CMD_INQUIRY:
        if (targ == 3)
            inquiry((u_char *) addr, len, TYPE_NP, TYPE_QUAL_NOTCONN);
        else
            inquiry((u_char *) addr, len, targ == 4 ? TYPE_SAD : TYPE_DAD, 0);
        return STS_GOOD;
    case CMD_READ_CAPACITY:
        if (targ == 6 && b_attention) {
            b_attention = 0;
            return check_cond(6);
        }
        if (len != 8 || rw != B_READ) {
            badcmd = 1;
            return STS_GOOD;
        }
        put32((u_char *) addr, nsec - 1);
        put32((u_char *) addr + 4, blksize);
        return STS_GOOD;
    case CMD_READ10:
    case CMD_WRITE10:
        if (fail_select) {
            fail_select--;
            return -1;
        }
        if (fail_count) {
            fail_count--;
            return check_cond(fail_key);
        }
        lba = (c10->cdb_lbah << 24) | (c10->cdb_lbahm << 16) |
            (c10->cdb_lbalm << 8) | c10->cdb_lbal;
        n = (c10->cdb_lenh << 8) | c10->cdb_lenl;
        if (n == 0 || lba + n > nsec || len != n * 512 ||
            rw != (cdb->cdb_bytes[0] == CMD_READ10 ? B_READ : 0)) {
            badcmd = 1;
            return check_cond(5);       /* illegal request */
        }
        if (rw == B_READ)
            bcopy(disk[lba], addr, len);
        else
            bcopy(addr, disk[lba], len);
        return STS_GOOD;
    }
    badcmd = 1;
    return check_cond(5);
}

static int
stub_icmd(struct hba_softc *h, int targ, struct scsi_cdb *cdb, caddr_t addr,
    int len, int rw)
{
    if (targ == HBA_ID || pendingcmd)
        badcmd = 1;
    return run(targ, cdb, addr, len, rw);
}

static void
stub_start(struct device *self, struct sq *sq, struct buf *bp, scdgo_fn dgo,
    struct device *dev)
{
    struct sq *q;
    int n;

    if (hba.hba_busy == 0) {
        hba.hba_busy = 1;
        (*dgo)(dev, &cdbspace);
        return;
    }
    sq->sq_dgo = dgo;
    sq->sq_dev = dev;
    sq->sq_forw = NULL;
    if (hba.hba_head == NULL)
        hba.hba_head = sq;
    else
        hba.hba_tail->sq_forw = sq;
    hba.hba_tail = sq;
    for (n = 0, q = hba.hba_head; q; q = q->sq_forw)
        n++;
    if (n > maxqueue)
        maxqueue = n;
}

static int
stub_go(struct device *self, int targ, scintr_fn intr, struct device *dev,
    struct buf *bp, int pad)
{
    if (! hba.hba_busy || pendingcmd || pad != 0)
        badcmd = 1;
    hba.hba_intr = intr;
    hba.hba_intrdev = dev;
    pending.targ = targ;
    pending.bp = bp;
    pendingcmd = 1;
    return 0;
}

static void
stub_rel(struct device *self)
{
    struct sq *sq;

    if ((sq = hba.hba_head) != NULL) {
        hba.hba_head = sq->sq_forw;
        (*sq->sq_dgo)(sq->sq_dev, &cdbspace);
    } else
        hba.hba_busy = 0;
}

static struct hbadriver stubdriver = {
    stub_icmd, 0, stub_start, stub_go, stub_rel, 0,
};

/* The interrupt: finish the command given to go. */
static void
stub_intr(void)
{
    struct buf *bp = pending.bp;
    struct sq *sq;
    int stat;

    if (! pendingcmd)
        return;
    pendingcmd = 0;
    stat = run(pending.targ, &cdbspace, bp->b_addr, bp->b_bcount,
        bp->b_flags & B_READ);
    (*hba.hba_intr)(hba.hba_intrdev, stat, 0);
    if ((sq = hba.hba_head) != NULL) {
        hba.hba_head = sq->sq_forw;
        (*sq->sq_dgo)(sq->sq_dev, &cdbspace);
    } else
        hba.hba_busy = 0;
}

static void
fill_sector(u_char *p, u_int n)
{
    int i, j;
    u_int v;

    for (i = 0; i < 64; i++) {
        for (j = 6, v = n; j >= 0; j--, v /= 10)
            p[i * 8 + j] = '0' + v % 10;
        p[i * 8 + 7] = '\n';
    }
}

static void
mbr_entry(u_char *e, int type, u_int start, u_int size)
{
    e[4] = type;
    e[8] = start;
    e[9] = start >> 8;
    e[12] = size;
    e[13] = size >> 8;
}

/* Fill the disks and attach hba0, as its driver's probe would. */
static void
attach_hba(void)
{
    int i;

    for (i = 0; i < DISKA; i++)
        fill_sector(diska[i], i);
    for (i = 0; i < DISKB; i++)
        fill_sector(diskb[i], i);
    bzero(diska[0], 512);
    mbr_entry(diska[0] + 446, 0xb7, PA_START, PA_SIZE);
    mbr_entry(diska[0] + 446 + 16, 0xb8, PB_START, PB_SIZE);
    diska[0][510] = 0x55;
    diska[0][511] = 0xaa;

    bcopy("hba0", hba.hba_dev.dv_xname, 5);
    hba.hba_id = HBA_ID;
    hba.hba_driver = &stubdriver;
    scsi_hbaattach(&hba);
}

/* Then the sd units, as autoconfiguration does. */
static int
probe_sd(int unit)
{
    struct conf_device cd;

    bzero(&cd, sizeof(cd));
    cd.dev_driver = &sddriver;
    cd.dev_unit = unit;
    return (*sddriver.d_init)(&cd);
}

/*
 * The buffer cache routines.  biowait() runs the stub interrupt until
 * the buffer is done.
 */

/* The counters themselves are in kern_clock.c. */
void
dk_alloc(int *dkn, int slots, char *name)
{
    *dkn = dk_n < DK_NDRIVE ? dk_n++ : -1;
}

void
bflush(dev_t dev)
{
}

int ndone;

void
biodone(struct buf *bp)
{
    ndone++;
    bp->b_flags |= B_DONE;
}

void
biowait(struct buf *bp)
{
    while (! (bp->b_flags & B_DONE)) {
        if (! pendingcmd) {
            check("biowait: nothing on the bus", 0);
            bp->b_flags |= B_DONE | B_ERROR;
            break;
        }
        stub_intr();
    }
}

int
geterror(struct buf *bp)
{
    if (bp->b_flags & B_ERROR)
        return bp->b_error ? bp->b_error : EIO;
    return 0;
}

static struct buf ebuf;
static char ebufdata[DEV_BSIZE];

struct buf *
geteblk()
{
    bzero(&ebuf, sizeof(ebuf));
    ebuf.b_addr = ebufdata;
    ebuf.b_flags = B_BUSY;
    return &ebuf;
}

void
brelse(struct buf *bp)
{
}

/* Set up bp for a transfer of n bytes at 1 KB block blkno. */
static __attribute__((unused)) void
setbuf(struct buf *bp, dev_t dev, daddr_t blkno, void *addr, int n, int read)
{
    bzero(bp, sizeof(*bp));
    bp->b_dev = dev;
    bp->b_blkno = blkno;
    bp->b_addr = addr;
    bp->b_bcount = n;
    bp->b_flags = B_BUSY | (read ? B_READ : B_WRITE);
}

/* Transfer and wait; return the error. */
static __attribute__((unused)) int
xfer(dev_t dev, daddr_t blkno, void *addr, int n, int read)
{
    struct buf b;

    setbuf(&b, dev, blkno, addr, n, read);
    sdstrategy(&b);
    biowait(&b);
    return geterror(&b);
}

/* The 512 bytes at p are the pattern of sector n. */
static __attribute__((unused)) int
sector_ok(const u_char *p, u_int n)
{
    u_char want[512];

    fill_sector(want, n);
    return bcmp(p, want, 512) == 0;
}
