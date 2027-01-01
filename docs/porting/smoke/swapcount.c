/*
 * sys/kernel/vm_swp.c, swap() (D108): a driver that moves fewer bytes
 * than asked, in whole blocks, gets the rest in further requests, each
 * at the address and block where the last one stopped, both ways; a
 * driver that moves everything gets one request.  The swap device here
 * is a fake one over an array.
 */
#include <sys/param.h>
#include <sys/user.h>
#include <sys/proc.h>
#include <sys/buf.h>
#include <sys/conf.h>
#include <sys/systm.h>
#include <sys/vm.h>
#include "ktest.h"

#define NBLK            16
#define SIZE            (10 * DEV_BSIZE + 300)  /* not a whole number of blocks */
#define FIRST           3                       /* the image's first block */

struct vmrate cnt;
dev_t swapdev = makedev(0, 0);

static u_char disk[NBLK * DEV_BSIZE];
static u_char image[SIZE], back[SIZE];
static struct buf hdr;
static int limit;                       /* most bytes per request, 0: all */
static int nreq, bad;

static void
fakestrategy(struct buf *bp)
{
    u_char *d = disk + bp->b_blkno * DEV_BSIZE;
    int n = bp->b_bcount;

    if (limit && n > limit)
        n = limit;
    if (bp->b_blkno != FIRST + nreq * limit / DEV_BSIZE ||
        bp->b_addr != (caddr_t) ((bp->b_flags & B_READ ? back : image) + nreq * limit) ||
        bp->b_bcount != SIZE - nreq * limit)
        bad++;
    if (bp->b_flags & B_READ)
        bcopy(d, bp->b_addr, n);
    else
        bcopy(bp->b_addr, d, n);
    bp->b_resid = bp->b_bcount - n;
    bp->b_flags |= B_DONE;
    nreq++;
}

const struct bdevsw bdevsw[] = {
    { 0, 0, fakestrategy, 0, 0, 0 },
};
const struct cdevsw cdevsw[1];

struct buf *
geteblk()
{
    return &hdr;
}

void
brelse(struct buf *bp)
{
}

int
geterror(struct buf *bp)
{
    return 0;
}

void
sleep(caddr_t chan, int pri)
{
}

void
wakeup(caddr_t chan)
{
}

/* Write image out and read it back with the given limit per request. */
static void
round(const char *what, int lim, int nwant)
{
    int i;

    for (i = 0; i < SIZE; i++)
        image[i] = i * 7 + lim;
    bzero(disk, sizeof disk);
    bzero(back, sizeof back);
    limit = lim;
    nreq = bad = 0;
    swap(FIRST, (size_t) image, SIZE, B_WRITE);
    check(what, nreq == nwant && bad == 0);
    check("written where asked",
        bcmp(disk + FIRST * DEV_BSIZE, image, SIZE) == 0 &&
        disk[FIRST * DEV_BSIZE - 1] == 0 && disk[FIRST * DEV_BSIZE + SIZE] == 0);
    nreq = bad = 0;
    swap(FIRST, (size_t) back, SIZE, B_READ);
    check(what, nreq == nwant && bad == 0);
    check("read back", bcmp(back, image, SIZE) == 0);
}

int
main(void)
{
    startup();
    round("whole transfer in one request", 0, 1);
    round("three blocks a request", 3 * DEV_BSIZE, 4);
    round("one block a request", DEV_BSIZE, 11);
    report("swapcount");
    return 0;
}
