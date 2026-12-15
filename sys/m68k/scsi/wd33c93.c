/*
 * WD33C93 SCSI host adapter driver (D84): the chip part.  The board
 * glue (a3000/ahsc.c) gives it the register ports and the DMA hooks.
 *
 * Every command is one Select-with-ATN-and-Transfer: the chip selects
 * the target, sends IDENTIFY (without the disconnect privilege), the
 * CDB, moves the data, takes the status byte and the COMMAND COMPLETE
 * message, and interrupts once at bus free (EDI).  Transfers are
 * asynchronous, reselection is off and the advanced features are not
 * used, so the code keeps to the original 33C93.  The sequence after
 * an unexpected phase follows NetBSD's sbic.c: a data phase is moved
 * by Transfer Info, and at a status phase the command is resumed at
 * command phase 0x46.
 *
 * hd_icmd polls every step.  hd_go runs a command with the glue's DMA
 * when it can reach the buffer and finishes it in wdc_intr(); without
 * DMA it polls, since in polled I/O the chip asks for each byte
 * through the data buffer ready bit and interrupts only at the end.
 * Either way the unit's intr function is called from wdc_finish(),
 * which also starts the next queued command, in a loop rather than by
 * recursion, as a polled command finishes inside hd_go.
 */
#include <sys/param.h>
#include <sys/user.h>
#include <sys/proc.h>
#include <sys/systm.h>
#include <sys/buf.h>
#include <sys/kernel.h>
#include <machine/scsi/scsi.h>
#include <machine/scsi/scsivar.h>
#include <machine/scsi/wd33c93reg.h>
#include <machine/scsi/wd33c93var.h>

#define WDC_POLL_US     5               /* poll period of the aux status */
#define WDC_WAIT_US     5000000         /* the longest one step may take */
#define WDC_RESET_US    100000          /* RESET to its interrupt */
#define WDC_SELTIMEO    250             /* selection timeout, ms */
#define WDC_MAXPAD      65536           /* data bytes past the buffer */
#define WDC_MAXRESUME   4               /* status phase resumes */
#define WDC_WATCHDOG    (30 * hz)       /* an interrupt-driven command */

enum { STEP_DONE, STEP_INTR, STEP_POLL };

static int  wdc_icmd(struct hba_softc *, int, struct scsi_cdb *, caddr_t,
                int, int);
static void wdc_start(struct device *, struct sq *, struct buf *, scdgo_fn,
                struct device *);
static int  wdc_go(struct device *, int, scintr_fn, struct device *,
                struct buf *, int);
static void wdc_rel(struct device *);
static void wdc_hbareset(struct hba_softc *, int);

static struct hbadriver wdcdriver = {
    wdc_icmd, 0, wdc_start, wdc_go, wdc_rel, wdc_hbareset,
};

static u_char
rreg(struct wdc_softc *sc, int reg)
{
    *sc->sc_asr = reg;
    return *sc->sc_data;
}

static void
wreg(struct wdc_softc *sc, int reg, int val)
{
    *sc->sc_asr = reg;
    *sc->sc_data = val;
}

/* The transfer count: three registers, through the address auto-increment. */
static u_int
rtc(struct wdc_softc *sc)
{
    u_int n;

    *sc->sc_asr = WD_TC_HI;
    n = *sc->sc_data << 16;
    n |= *sc->sc_data << 8;
    return n | *sc->sc_data;
}

static void
wtc(struct wdc_softc *sc, u_int n)
{
    *sc->sc_asr = WD_TC_HI;
    *sc->sc_data = n >> 16;
    *sc->sc_data = n >> 8;
    *sc->sc_data = n;
}

/*
 * Reset the chip and set it up.  The own ID register is read by RESET:
 * our ID and the clock divisor.  Return the RESET status, or -1 if the
 * chip did not interrupt.
 */
static int
wdc_reset(struct wdc_softc *sc)
{
    int fs, us;

    if (sc->sc_clkfreq <= 100)
        fs = WD_OWNID_FS_8_10;
    else if (sc->sc_clkfreq <= 150)
        fs = WD_OWNID_FS_12_15;
    else
        fs = WD_OWNID_FS_16_20;
    wreg(sc, WD_OWNID, fs | sc->sc_hba.hba_id);
    wreg(sc, WD_CMD, WD_CMD_RESET);
    for (us = 0; ! (*sc->sc_asr & WD_ASR_INT); us += WDC_POLL_US) {
        if (us >= WDC_RESET_US)
            return -1;
        udelay(WDC_POLL_US);
    }
    us = rreg(sc, WD_CSR);
    sc->sc_ctl = WD_CTL_POLLED;
    wreg(sc, WD_CONTROL, WD_CTL_EDI | sc->sc_ctl);
    wreg(sc, WD_TIMEOUT, WD_TIMEOUT_VAL(WDC_SELTIMEO, sc->sc_clkfreq));
    wreg(sc, WD_SYNC, 0);
    wreg(sc, WD_SRCID, 0);
    return us;
}

/*
 * Give up on the command: stop the DMA and reset the chip, which lets
 * go of the bus.
 */
static void
wdc_abort(struct wdc_softc *sc)
{
    if (sc->sc_dma) {
        (*sc->sc_dmastop)(sc, sc->sc_write);
        sc->sc_dma = 0;
    }
    wdc_reset(sc);
    sc->sc_stat = -1;
}

/* Move one byte through the data register, padding or dropping past the buffer. */
static void
wdc_pio(struct wdc_softc *sc)
{
    u_char c;

    if (sc->sc_write) {
        wreg(sc, WD_DATA, sc->sc_left > 0 ? *sc->sc_ptr++ : 0);
    } else {
        c = rreg(sc, WD_DATA);
        if (sc->sc_left > 0)
            *sc->sc_ptr++ = c;
    }
    if (sc->sc_left > 0)
        sc->sc_left--;
    else
        sc->sc_pad++;
}

/*
 * Wait for the chip to interrupt, moving the data it asks for in
 * polled I/O.  Return 0 on a timeout, or the auxiliary status.
 */
static int
wdc_wait(struct wdc_softc *sc)
{
    u_char asr;
    u_int us = 0;

    for (;;) {
        asr = *sc->sc_asr;
        if (asr & WD_ASR_INT)
            return asr;
        if ((asr & WD_ASR_DBR) && sc->sc_ctl == WD_CTL_POLLED) {
            if (sc->sc_pad > WDC_MAXPAD)
                return 0;
            wdc_pio(sc);
            us = 0;
            continue;
        }
        if (us >= WDC_WAIT_US)
            return 0;
        udelay(WDC_POLL_US);
        us += WDC_POLL_US;
    }
}

/*
 * Set up the chip and issue Select-with-ATN-and-Transfer.  With dma,
 * the glue's DMA moves the data if it can.  Return -1 for a command of
 * unknown length.
 */
static int
wdc_issue(struct wdc_softc *sc, int targ, struct scsi_cdb *cdb, caddr_t addr,
    int len, int write, int dma)
{
    int i, n, group = cdb->cdb_bytes[0] >> 5;

    n = SCSICMDLEN(cdb->cdb_bytes[0]);
    if (n == 0)
        return -1;
    sc->sc_active = 1;
    sc->sc_targ = targ;
    sc->sc_write = write;
    sc->sc_ptr = addr;
    sc->sc_left = len;
    sc->sc_pad = 0;
    sc->sc_resumes = 0;
    sc->sc_stat = -1;
    sc->sc_dma = 0;
    sc->sc_ctl = WD_CTL_POLLED;
    /* The DMA runs before the chip is told: it moves data inside the command. */
    if (dma && len > 0 && sc->sc_dmago && (*sc->sc_dmago)(sc, addr, len, write)) {
        sc->sc_dma = 1;
        sc->sc_ctl = WD_CTL_DMA;
    }
    wreg(sc, WD_CONTROL, WD_CTL_EDI | sc->sc_ctl);
    /* The chip knows the CDB length of groups 0, 1 and 5 only. */
    if (group != 0 && group != 1 && group != 5)
        wreg(sc, WD_OWNID, n);
    *sc->sc_asr = WD_CDB1;
    for (i = 0; i < n; i++)
        *sc->sc_data = cdb->cdb_bytes[i];
    wreg(sc, WD_TLUN, (cdb->cdb_bytes[1] >> 5) & 7);
    wtc(sc, len);
    wreg(sc, WD_DESTID, targ | (write ? 0 : WD_DESTID_DPD));
    wreg(sc, WD_CMDPHASE, WD_PHASE_START);
    wreg(sc, WD_CMD, WD_CMD_SEL_ATN_XFER);
    return 0;
}

/*
 * The chip interrupted: act on its status.  Return STEP_DONE when the
 * command is over (sc_stat is its status byte, or -1), STEP_INTR to
 * wait for the next interrupt, STEP_POLL to wait moving data in
 * polled I/O.
 */
static int
wdc_step(struct wdc_softc *sc)
{
    u_char csr = rreg(sc, WD_CSR);
    int phase = WD_CSR_PHASE(csr);
    u_int tc;

    /* The DMA is over at any interrupt: see how far it got. */
    if (sc->sc_dma) {
        tc = rtc(sc);
        if (tc <= sc->sc_left) {
            sc->sc_ptr += sc->sc_left - tc;
            sc->sc_left = tc;
        }
        (*sc->sc_dmastop)(sc, sc->sc_write);
        sc->sc_dma = 0;
    }
    switch (csr) {
    case WD_CSR_SEL_XFER:
        sc->sc_stat = rreg(sc, WD_TLUN);
        return STEP_DONE;
    case WD_CSR_SEL_TIMEOUT:
        sc->sc_stat = -1;
        return STEP_DONE;
    }
    switch (WD_CSR_GROUP(csr)) {
    case WD_CSR_XFER_DONE:
    case WD_CSR_UNEXP:
    case WD_CSR_SRV_REQ:
        switch (phase) {
        case WD_PHS_DATA_OUT:
        case WD_PHS_DATA_IN:
            if ((phase == WD_PHS_DATA_OUT) != (sc->sc_write != 0))
                break;
            /* The rest by Transfer Info in polled I/O, one byte at a time past the end. */
            if (sc->sc_ctl != WD_CTL_POLLED) {
                sc->sc_ctl = WD_CTL_POLLED;
                wreg(sc, WD_CONTROL, WD_CTL_EDI | sc->sc_ctl);
            }
            wtc(sc, sc->sc_left > 0 ? sc->sc_left : 1);
            wreg(sc, WD_CMD, WD_CMD_XFER_INFO);
            return STEP_POLL;
        case WD_PHS_STATUS:
            if (++sc->sc_resumes > WDC_MAXRESUME)
                break;
            wtc(sc, 0);
            wreg(sc, WD_CMDPHASE, WD_PHASE_STATUS);
            wreg(sc, WD_CMD, WD_CMD_SEL_ATN_XFER);
            return STEP_INTR;
        }
        break;
    }
    printf("%s: target %d: SCSI status 0x%x, phase 0x%x\n",
        sc->sc_hba.hba_dev.dv_xname, sc->sc_targ, csr,
        rreg(sc, WD_CMDPHASE));
    wdc_abort(sc);
    return STEP_DONE;
}

static void
wdc_timedout(struct wdc_softc *sc)
{
    printf("%s: target %d: timeout\n", sc->sc_hba.hba_dev.dv_xname,
        sc->sc_targ);
    wdc_abort(sc);
}

/* Run the issued command to its end by polling.  Return its status. */
static int
wdc_poll(struct wdc_softc *sc)
{
    for (;;) {
        if (! wdc_wait(sc)) {
            wdc_timedout(sc);
            break;
        }
        if (wdc_step(sc) == STEP_DONE)
            break;
    }
    sc->sc_active = 0;
    return sc->sc_stat;
}

/*
 * Hand finished hd_go commands to their units and start the next one
 * on the queue.  A command started here may finish at once (polled):
 * wdc_done() then leaves it to this loop.
 */
static void
wdc_finish(struct wdc_softc *sc)
{
    struct hba_softc *hba = &sc->sc_hba;
    struct sq *sq;

    sc->sc_finishing = 1;
    while (sc->sc_done) {
        sc->sc_done = 0;
        (*hba->hba_intr)(hba->hba_intrdev, sc->sc_dstat, sc->sc_dresid);
        if ((sq = hba->hba_head) != NULL) {
            hba->hba_head = sq->sq_forw;
            (*sq->sq_dgo)(sq->sq_dev, &sc->sc_cdb);
        } else
            hba->hba_busy = 0;
    }
    sc->sc_finishing = 0;
}

static void
wdc_done(struct wdc_softc *sc)
{
    sc->sc_done = 1;
    sc->sc_dstat = sc->sc_stat;
    sc->sc_dresid = sc->sc_left;
    if (! sc->sc_finishing)
        wdc_finish(sc);
}

/*
 * No interrupt came for an interrupt-driven command.
 */
static void
wdc_watchdog(caddr_t arg)
{
    struct wdc_softc *sc = (struct wdc_softc *) arg;
    int s = splbio();

    if (sc->sc_active) {
        wdc_timedout(sc);
        sc->sc_active = 0;
        wdc_done(sc);
    }
    splx(s);
}

/*
 * The board's interrupt: return 1 if the chip interrupted.
 */
int
wdc_intr(struct wdc_softc *sc)
{
    if (! (*sc->sc_asr & WD_ASR_INT))
        return 0;
    if (! sc->sc_active) {
        (void) rreg(sc, WD_CSR);
        return 1;
    }
    for (;;) {
        switch (wdc_step(sc)) {
        case STEP_INTR:
            return 1;
        case STEP_POLL:
            if (wdc_wait(sc))
                continue;
            wdc_timedout(sc);
            break;
        }
        break;
    }
    untimeout(wdc_watchdog, (caddr_t) sc);
    sc->sc_active = 0;
    wdc_done(sc);
    return 1;
}

/*
 * hd_icmd: run a command by polling, at splbio.
 */
static int
wdc_icmd(struct hba_softc *hba, int targ, struct scsi_cdb *cdb, caddr_t addr,
    int len, int rw)
{
    struct wdc_softc *sc = (struct wdc_softc *) hba;
    int s = splbio(), stat = -1;

    if (! sc->sc_active &&
        wdc_issue(sc, targ, cdb, addr, len, ! (rw & B_READ), 0) == 0)
        stat = wdc_poll(sc);
    splx(s);
    return stat;
}

/* hd_start: the bus for a unit, now or when the hba is free. */
static void
wdc_start(struct device *self, struct sq *sq, struct buf *bp, scdgo_fn dgo,
    struct device *dev)
{
    struct wdc_softc *sc = (struct wdc_softc *) self;
    struct hba_softc *hba = &sc->sc_hba;

    if (! hba->hba_busy) {
        hba->hba_busy = 1;
        (*dgo)(dev, &sc->sc_cdb);
        return;
    }
    sq->sq_dgo = dgo;
    sq->sq_dev = dev;
    sq->sq_forw = NULL;
    if (hba->hba_head == NULL)
        hba->hba_head = sq;
    else
        hba->hba_tail->sq_forw = sq;
    hba->hba_tail = sq;
}

/*
 * hd_go: run the command the unit put in sc_cdb on bp's data.  Return
 * nonzero if it could not be started.
 */
static int
wdc_go(struct device *self, int targ, scintr_fn intr, struct device *dev,
    struct buf *bp, int pad)
{
    struct wdc_softc *sc = (struct wdc_softc *) self;
    struct hba_softc *hba = &sc->sc_hba;

    if (sc->sc_active)
        return 1;
    hba->hba_intr = intr;
    hba->hba_intrdev = dev;
    if (wdc_issue(sc, targ, &sc->sc_cdb, bp->b_addr, bp->b_bcount,
        ! (bp->b_flags & B_READ), 1) != 0)
        return 1;
    if (sc->sc_dma) {
        timeout(wdc_watchdog, (caddr_t) sc, WDC_WATCHDOG);
        return 0;
    }
    wdc_poll(sc);
    wdc_done(sc);
    return 0;
}

/* hd_rel: the unit gives the bus back without using it. */
static void
wdc_rel(struct device *self)
{
    struct wdc_softc *sc = (struct wdc_softc *) self;
    struct hba_softc *hba = &sc->sc_hba;
    struct sq *sq;

    if ((sq = hba->hba_head) != NULL) {
        hba->hba_head = sq->sq_forw;
        (*sq->sq_dgo)(sq->sq_dev, &sc->sc_cdb);
    } else
        hba->hba_busy = 0;
}

/* hd_reset: reset the chip, as after a timeout. */
static void
wdc_hbareset(struct hba_softc *hba, int verbose)
{
    struct wdc_softc *sc = (struct wdc_softc *) hba;

    if (verbose)
        printf("%s: reset\n", hba->hba_dev.dv_xname);
    wdc_reset(sc);
}

/*
 * Reset the chip and probe the targets.  The glue has filled in the
 * ports, the clock, the DMA hooks, the name and our ID.  Return -1 if
 * the chip does not answer.
 */
int
wdc_attach(struct wdc_softc *sc)
{
    int csr;

    sc->sc_hba.hba_driver = &wdcdriver;
    csr = wdc_reset(sc);
    if (csr != WD_CSR_RESET && csr != WD_CSR_RESET_EAF)
        return -1;
    scsi_hbaattach(&sc->sc_hba);
    return 0;
}
