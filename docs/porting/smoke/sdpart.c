/*
 * sys/m68k/scsi/sd.c and disklabel.c partitions (D82): the MBR entries,
 * transfers offset into a partition and bounded by its end, missing
 * partitions, and a disk without an MBR.
 */
#include "ttest.h"
#include "scsistub.h"

static u_char data[2 * DEV_BSIZE];

void
got_signal(int sig)
{
    check("no signal", 0);
}

int
main()
{
    struct diskpart dp;
    struct buf b;

    ttest_init();
    noproc = 1;
    attach_hba();
    check("probe sd0", probe_sd(0));
    check("probe sd1", probe_sd(1));

    check("open sd0a", sdopen(SD0A, 0, 0) == 0);
    check("open sd0b", sdopen(SD0B, 0, 0) == 0);
    check("no sd0c", sdopen(SD0C, 0, 0) == ENXIO);
    bzero(&dp, sizeof(dp));
    check("sd0a entry", sdioctl(SD0A, DIOCGETPART, (caddr_t) &dp, 0) == 0 &&
        dp.dp_type == 0xb7 && dp.dp_offset == PA_START &&
        dp.dp_nsectors == PA_SIZE);
    check("sd0a size", sdsize(SD0A) == PA_SIZE / 2);
    check("sd0b entry", sdioctl(SD0B, DIOCGETPART, (caddr_t) &dp, 0) == 0 &&
        dp.dp_type == 0xb8 && dp.dp_offset == PB_START &&
        dp.dp_nsectors == PB_SIZE);
    check("sd0b size", sdsize(SD0B) == PB_SIZE / 2);

    check("sd0a data", xfer(SD0A, 0, data, DEV_BSIZE, 1) == 0 &&
        sector_ok(data, PA_START) && sector_ok(data + 512, PA_START + 1));
    check("sd0b data", xfer(SD0B, 1, data, DEV_BSIZE, 1) == 0 &&
        sector_ok(data, PB_START + 2));

    /* Past the end of sd0a: EOF at the end, truncated across it. */
    setbuf(&b, SD0A, PA_SIZE / 2, data, DEV_BSIZE, 1);
    sdstrategy(&b);
    check("eof", (b.b_flags & B_DONE) && geterror(&b) == 0 &&
        b.b_resid == DEV_BSIZE);
    setbuf(&b, SD0A, PA_SIZE / 2 - 1, data, 2 * DEV_BSIZE, 1);
    sdstrategy(&b);
    biowait(&b);
    check("truncated", geterror(&b) == 0 && b.b_bcount == DEV_BSIZE &&
        sector_ok(data + 512, PA_START + PA_SIZE - 1));
    setbuf(&b, SD0A, PA_SIZE / 2 + 1, data, DEV_BSIZE, 1);
    sdstrategy(&b);
    check("past the end", geterror(&b) == EINVAL);

    /* No MBR on sd1: only the whole disk. */
    check("sd1 raw", sdopen(SD1, 0, 0) == 0);
    check("no sd1a", sdopen(makedev(2, 9), 0, 0) == ENXIO);
    check("expected commands only", ! badcmd);
    report("sdpart");
}
