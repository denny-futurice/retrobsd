/*
 * sys/m68k/scsi/sd.c transfers (D82): reads and writes reach the disk
 * through the hba's start, go and interrupt; requests queue on the disk
 * and on the hba and all finish; sector 0 refuses writes.
 */
#include "ttest.h"
#include "scsistub.h"

static u_char data[4][DEV_BSIZE];

void
got_signal(int sig)
{
    check("no signal", 0);
}

int
main()
{
    struct buf b[4];
    int i;

    ttest_init();
    noproc = 1;
    attach_hba();
    check("probe sd0", probe_sd(0));
    check("probe sd1", probe_sd(1));
    check("open sd0", sdopen(SD0, 0, 0) == 0);
    check("open sd1", sdopen(SD1, 0, 0) == 0);

    check("read", xfer(SD0, 1, data[0], DEV_BSIZE, 1) == 0 &&
        sector_ok(data[0], 2) && sector_ok(data[0] + 512, 3));

    /* Three requests on sd0 and one on sd1, then wait for them. */
    setbuf(&b[0], SD0, 10, data[0], DEV_BSIZE, 1);
    setbuf(&b[1], SD0, 20, data[1], DEV_BSIZE, 1);
    setbuf(&b[2], SD0, 30, data[2], DEV_BSIZE, 1);
    setbuf(&b[3], SD1, 5, data[3], DEV_BSIZE, 1);
    ndone = 0;
    for (i = 0; i < 4; i++)
        sdstrategy(&b[i]);
    check("none done yet", ndone == 0);
    check("sd1 queued on the hba", maxqueue == 1);
    biowait(&b[2]);
    biowait(&b[3]);
    check("all done", ndone == 4);
    for (i = 0; i < 4; i++)
        check("no error", geterror(&b[i]) == 0 && b[i].b_resid == 0);
    check("data", sector_ok(data[0], 20) && sector_ok(data[1] + 512, 41) &&
        sector_ok(data[2], 60) && sector_ok(data[3] + 512, 11));
    check("bus free", hba.hba_busy == 0 && ! pendingcmd);

    /* A write through partition a lands at its offset. */
    check("open sd0a", sdopen(SD0A, 0, 0) == 0);
    for (i = 0; i < DEV_BSIZE; i++)
        data[0][i] = i * 3;
    check("write", xfer(SD0A, 5, data[0], DEV_BSIZE, 0) == 0);
    check("written", bcmp(diska[PA_START + 10], data[0], DEV_BSIZE) == 0);
    check("next untouched", sector_ok(diska[PA_START + 12], PA_START + 12));
    check("sector 0", xfer(SD0, 0, data[0], DEV_BSIZE, 0) == EROFS);
    check("expected commands only", ! badcmd);
    report("sdrw");
}
