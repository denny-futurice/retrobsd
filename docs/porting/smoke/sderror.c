/*
 * sys/m68k/scsi/sd.c errors (D82): CHECK CONDITION is followed by REQUEST
 * SENSE; a medium error fails at once, a recovered error or unit
 * attention is retried up to SDRETRY (2) times, and a target that does
 * not answer fails without sense.  The disk keeps working afterwards.
 */
#include "ttest.h"
#include "scsistub.h"

static u_char data[DEV_BSIZE];

void
got_signal(int sig)
{
    check("no signal", 0);
}

int
main()
{
    int n, s;

    ttest_init();
    noproc = 1;
    attach_hba();
    check("probe sd0", probe_sd(0));
    check("open sd0", sdopen(SD0, 0, 0) == 0);

    /* Medium error: no retry. */
    fail_count = 1;
    fail_key = 3;
    n = ncmds;
    s = nsense;
    check("medium error", xfer(SD0, 1, data, DEV_BSIZE, 1) == EIO);
    check("read and sense", ncmds == n + 2 && nsense == s + 1);

    /* Recovered error once: the retry succeeds. */
    fail_count = 1;
    fail_key = 1;
    s = nsense;
    check("recovered", xfer(SD0, 1, data, DEV_BSIZE, 1) == 0 &&
        sector_ok(data, 2));
    check("sensed once", nsense == s + 1);

    /* Unit attention every time: three tries, then EIO. */
    fail_count = 5;
    fail_key = 6;
    s = nsense;
    check("attention", xfer(SD0, 1, data, DEV_BSIZE, 1) == EIO);
    check("three tries", fail_count == 2 && nsense == s + 3);
    fail_count = 0;

    /* No target: no sense. */
    fail_select = 1;
    s = nsense;
    check("no target", xfer(SD0, 1, data, DEV_BSIZE, 1) == EIO);
    check("not sensed", nsense == s);

    check("works after", xfer(SD0, 2, data, DEV_BSIZE, 1) == 0 &&
        sector_ok(data, 4));
    check("bus free", hba.hba_busy == 0 && ! pendingcmd);
    check("expected commands only", ! badcmd);
    report("sderror");
}
