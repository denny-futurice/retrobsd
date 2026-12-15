/*
 * sys/m68k/scsi/sd.c transfers of part of a sector, as swap does (D82):
 * the whole sectors go first and the partial one through the bounce
 * buffer, zero padded on write; reads copy out only what was asked.
 */
#include "ttest.h"
#include "scsistub.h"

static u_char data[2 * DEV_BSIZE];

void
got_signal(int sig)
{
    check("no signal", 0);
}

static int
filled(const u_char *p, int n, int c)
{
    while (n--)
        if (*p++ != c)
            return 0;
    return 1;
}

int
main()
{
    int n;

    ttest_init();
    noproc = 1;
    attach_hba();
    check("probe sd0", probe_sd(0));
    check("open sd0", sdopen(SD0, 0, 0) == 0);

    /* 700 bytes from sector 4: one whole sector and 188 bytes. */
    for (n = 0; n < sizeof(data); n++)
        data[n] = 0xee;
    n = ncmds;
    check("read 700", xfer(SD0, 2, data, 700, 1) == 0);
    check("two commands", ncmds == n + 2);
    check("whole sector", sector_ok(data, 4));
    check("partial sector", bcmp(data + 512, diska[5], 188) == 0);
    check("rest untouched", filled(data + 700, sizeof(data) - 700, 0xee));

    /* 300 bytes: the partial sector only. */
    for (n = 0; n < sizeof(data); n++)
        data[n] = 0xee;
    n = ncmds;
    check("read 300", xfer(SD0, 3, data, 300, 1) == 0);
    check("one command", ncmds == n + 1);
    check("300 bytes", bcmp(data, diska[6], 300) == 0);
    check("rest untouched", filled(data + 300, sizeof(data) - 300, 0xee));

    /* 700 bytes to sector 8: the rest of sector 9 becomes zero. */
    for (n = 0; n < 700; n++)
        data[n] = n * 5;
    check("write 700", xfer(SD0, 4, data, 700, 0) == 0);
    check("written", bcmp(diska[8], data, 700) == 0);
    check("zero padded", filled(diska[9] + 188, 512 - 188, 0));
    check("next untouched", sector_ok(diska[10], 10));
    check("expected commands only", ! badcmd);
    report("sdbytes");
}
