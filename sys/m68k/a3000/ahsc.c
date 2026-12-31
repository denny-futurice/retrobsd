/*
 * The A3000's built-in SCSI (D84): the SDMAC glue for the WD33C93
 * driver.  The chip's interrupt comes through the SDMAC on INT2
 * (Paula's PORTS, level 2).
 *
 * DMA is used for a buffer whose address and length are multiples of
 * four, which both SDMAC revisions move whole; anything else goes by
 * polled I/O.  A DMA read writes fast RAM behind the data cache, which
 * is cleared when it ends (D99).  The SDMAC takes physical addresses: a
 * buffer in u, on the kernel stack, goes by polled I/O too, since the
 * PMMU model maps u elsewhere (D102).
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/buf.h>
#include <sys/user.h>
#include <sys/kconfig.h>
#include <machine/a3000/a3000.h>
#include <machine/a3000/ahsc.h>
#include <machine/scsi/scsi.h>
#include <machine/scsi/scsivar.h>
#include <machine/scsi/wd33c93var.h>

#define FLUSH_US        1000            /* FLUSH to FIFO empty */

static struct wdc_softc ahsc;

static int
ahsc_dmago(struct wdc_softc *sc, caddr_t addr, int len, int write)
{
    if (((u_int) addr | len) & 3)
        return 0;
    if (addr >= (caddr_t) &u && addr < (caddr_t) &u + USIZE)
        return 0;
    SDMAC_W(SDMAC_CNTR) = CNTR_PDMD | CNTR_INTEN | (write ? CNTR_DDIR : 0);
    SDMAC_L(SDMAC_ACR) = (u_int) addr;
    SDMAC_W(SDMAC_ST_DMA) = 1;
    return 1;
}

/*
 * After a read the FIFO may hold the last bytes: FLUSH writes them out.
 * Then clear the end of process interrupt and stop.
 */
static void
ahsc_dmastop(struct wdc_softc *sc, int write)
{
    int us;

    if (! write) {
        SDMAC_W(SDMAC_FLUSH) = 1;
        for (us = 0; us < FLUSH_US; us++) {
            if (SDMAC_W(SDMAC_ISTR) & ISTR_FE_FLG)
                break;
            udelay(1);
        }
        dcache_clear();
    }
    SDMAC_W(SDMAC_CINT) = 1;
    SDMAC_W(SDMAC_SP_DMA) = 1;
}

/*
 * Level 2, INT_PORTS: the SDMAC's interrupt, if it is ours.
 */
void
ahscintr()
{
    u_short istr = SDMAC_W(SDMAC_ISTR);

    if (! (istr & (ISTR_INT_F | ISTR_INT_P)))
        return;
    if (istr & ISTR_E_INT)
        SDMAC_W(SDMAC_CINT) = 1;
    if (istr & ISTR_INTS)
        wdc_intr(&ahsc);
}

/*
 * Find the SDMAC, reset the WD33C93 and probe the SCSI bus with the
 * SDMAC's interrupt off, then let the chip interrupt.
 */
static int
ahscprobe(void *arg)
{
    struct conf_device *config = arg;

    if (config->dev_unit != 0)
        return 0;
    if (badaddr((void *) (SDMAC_BASE + SDMAC_ISTR), 2)) {
        printf("ahsc0: no SDMAC at %x\n", SDMAC_BASE);
        return 0;
    }
    SDMAC_W(SDMAC_CNTR) = CNTR_PDMD;
    SDMAC_W(SDMAC_DAWR) = DAWR_AHSC;
    bcopy("ahsc0", ahsc.sc_hba.hba_dev.dv_xname, 6);
    ahsc.sc_hba.hba_id = AHSC_ID;
    ahsc.sc_asr = (volatile u_char *) (SDMAC_BASE + SDMAC_SASR);
    ahsc.sc_data = (volatile u_char *) (SDMAC_BASE + SDMAC_SCMD);
    ahsc.sc_clkfreq = AHSC_CLKFREQ;
    ahsc.sc_dmago = ahsc_dmago;
    ahsc.sc_dmastop = ahsc_dmastop;
    printf("ahsc0: WD33C93 SCSI at %x, ID %d\n", SDMAC_BASE, AHSC_ID);
    if (wdc_attach(&ahsc) < 0) {
        printf("ahsc0: no answer from the WD33C93\n");
        return 0;
    }
    SDMAC_W(SDMAC_CNTR) = CNTR_PDMD | CNTR_INTEN;
    CUSTOM(INTENA) = SETCLR | INT_PORTS;
    return 1;
}

struct driver ahscdriver = {
    "ahsc", ahscprobe,
};
