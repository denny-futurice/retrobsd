/*
 * Memory disk for swap (D41) and an embedded root (D78).
 *
 * md0 is the physical memory above the user window, from USER_DATA_END to
 * the end of the RAM the kernel runs from, KERNEL_DATA_START + physmem.
 * With option MD_ROOT, the kernel image carries a root filesystem image,
 * linked at USER_DATA_END (mdroot_start to mdroot_end, see the board's
 * kernel.ld); md1 is that image, used in place, and md0 starts after it.
 *
 * The strategy routine copies with bcopy() and finishes the request at
 * once, so I/O never waits.  Any byte count is accepted, as by vd: swap
 * moves the u area and segments of arbitrary size.  There are no
 * partitions: kconfig numbers unit n as minor n << 3, so md0 is minor 0
 * and md1 minor 8.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/buf.h>
#include <sys/conf.h>
#include <sys/kconfig.h>
#include <sys/errno.h>
#include <machine/md.h>

#define MD_END          (KERNEL_DATA_START + physmem)

#ifdef MD_ROOT
#define NMD             2
extern char mdroot_start[], mdroot_end[];
#define MD_START        (((u_int) mdroot_end + DEV_BSIZE - 1) & ~(DEV_BSIZE - 1))
#else
#define NMD             1
#define MD_START        USER_DATA_END
#endif

static struct {
    caddr_t addr;                       /* start of the disk */
    long nblocks;                       /* size in DEV_BSIZE blocks, 0 if none */
} md[NMD];

/*
 * The unit of a minor number, or -1 if there is no such disk.
 */
static int
mdunit(dev_t dev)
{
    int unit = minor(dev) >> 3;

    if ((minor(dev) & 7) != 0 || unit >= NMD || md[unit].nblocks == 0)
        return -1;
    return unit;
}

void
mdstrategy(struct buf *bp)
{
    long nblk = btod(bp->b_bcount);
    int unit = mdunit(bp->b_dev);
    long mdkbytes;
    caddr_t addr;

    if (unit < 0) {
        bp->b_error = ENXIO;
        goto bad;
    }
    mdkbytes = md[unit].nblocks;
    /*
     * Make sure the transfer is within the disk: return an EOF exactly
     * at its end, or truncate if part of it fits.
     */
    if (bp->b_blkno + nblk > mdkbytes) {
        if (bp->b_blkno == mdkbytes) {
            bp->b_resid = bp->b_bcount;
            biodone(bp);
            return;
        }
        nblk = mdkbytes - bp->b_blkno;
        if (nblk <= 0) {
            bp->b_error = EINVAL;
            goto bad;
        }
        bp->b_bcount = nblk << DEV_BSHIFT;
    }
    addr = md[unit].addr + (bp->b_blkno << DEV_BSHIFT);
    if (bp->b_flags & B_READ)
        bcopy(addr, bp->b_addr, bp->b_bcount);
    else
        bcopy(bp->b_addr, addr, bp->b_bcount);
    bp->b_resid = 0;
    biodone(bp);
    return;

bad:
    bp->b_flags |= B_ERROR;
    biodone(bp);
}

int
mdopen(dev_t dev, int flag, int mode)
{
    if (mdunit(dev) < 0)
        return ENXIO;
    return 0;
}

int
mdclose(dev_t dev, int flag, int mode)
{
    return 0;
}

/*
 * Size in kbytes.
 */
daddr_t
mdsize(dev_t dev)
{
    int unit = mdunit(dev);

    return unit < 0 ? 0 : md[unit].nblocks;
}

int
mdioctl(dev_t dev, u_int cmd, caddr_t addr, int flag)
{
    return EINVAL;
}

static int
mdprobe(void *arg)
{
    struct conf_device *config = arg;
    int unit = config->dev_unit;
    u_int start, end;

    switch (unit) {
    case 0:
        start = MD_START;
        end = MD_END;
        break;
#ifdef MD_ROOT
    case 1:
        start = (u_int) mdroot_start;
        end = (u_int) mdroot_end;
        break;
#endif
    default:
        return 0;
    }
    if (end <= start + DEV_BSIZE)
        return 0;
    md[unit].addr = (caddr_t) start;
    md[unit].nblocks = (end - start) >> DEV_BSHIFT;
    printf("md%d: at %08x, %u kbytes\n", unit, start, (u_int) md[unit].nblocks);
    return 1;
}

struct driver mddriver = {
    "md", mdprobe,
};
