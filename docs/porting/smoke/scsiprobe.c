/*
 * sys/m68k/scsi/scsi_subr.c and sd.c attach (D82): the target probe skips
 * the hba's own ID, empty targets, units that are not connected and
 * LUNs past 0; disks are numbered in target order, a non-disk and a disk
 * with 2048-byte blocks are left out, and a unit attention on READ
 * CAPACITY is retried.
 */
#include "ttest.h"
#include "scsistub.h"

void
got_signal(int sig)
{
    check("no signal", 0);
}

int
main()
{
    ttest_init();
    noproc = 1;
    check("no sd0 before the probe", ! probe_sd(0));
    attach_hba();
    check("expected commands only", ! badcmd);
    check("LUN 0 only", nluns == 0);
    check("bus free", hba.hba_busy == 0 && ! pendingcmd);
    check("attention cleared", b_attention == 0);
    check("probe sd0", probe_sd(0));
    check("probe sd1", probe_sd(1));
    check("no sd2", ! probe_sd(2));

    /* sd0 is target 2, with the MBR; sd1 is target 6. */
    check("open sd0", sdopen(SD0, 0, 0) == 0);
    check("sd0 size", sdsize(SD0) == DISKA / 2);
    check("sd0a", sdopen(SD0A, 0, 0) == 0);
    check("open sd1", sdopen(SD1, 0, 0) == 0);
    check("sd1 size", sdsize(SD1) == DISKB / 2);
    check("no sd1a", sdopen(makedev(2, 9), 0, 0) == ENXIO);
    check("no sd2 open", sdopen(makedev(2, 16), 0, 0) == ENXIO);
    report("scsiprobe");
}
