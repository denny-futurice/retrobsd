/*
 * The sdroot service in sys/m68k/scsi/sd.c (D85): the root is partition 1
 * of the first disk whose MBR gives it as a 2.11BSD file system, past a
 * disk without one, and stays as the Config set it when no disk has one.
 */
#include "ttest.h"
#include "scsistub.h"

#define SD1A            makedev(2, 9)

void sdrootattach(int);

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
    attach_hba();
    check("probe sd0", probe_sd(0));
    check("probe sd1", probe_sd(1));

    /* As the Config sets it; sd0 has a 2.11BSD partition 1. */
    rootdev = SD0A;
    sdrootattach(0);
    check("root on sd0a", rootdev == SD0A);

    /* sd0 has none, as an AmigaOS drive; sd1 has. */
    diska[0][446 + 4] = 0x06;
    bcopy(diska[0], diskb[0], 512);
    diskb[0][446 + 4] = 0xb7;
    sdrootattach(0);
    check("root on sd1a", rootdev == SD1A);

    /* Neither has: the root is left alone. */
    diskb[0][446 + 4] = 0x06;
    rootdev = SD0A;
    sdrootattach(0);
    check("root left", rootdev == SD0A);
    check("disks closed", sdsize(SD0A) == 0 && sdsize(SD1A) == 0);
    check("expected commands only", ! badcmd);
    report("sdroot");
}
