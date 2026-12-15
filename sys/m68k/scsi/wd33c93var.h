/*
 * WD33C93 SCSI host adapter driver (D84): the chip part, shared by the
 * boards that carry the chip.  A board's glue fills in the softc (the
 * two register ports, the clock, its DMA hooks, the name and our SCSI
 * ID), calls wdc_attach() and passes its interrupts to wdc_intr().
 */
#ifndef _MACHINE_SCSI_WD33C93VAR_H_
#define _MACHINE_SCSI_WD33C93VAR_H_

struct wdc_softc {
    struct hba_softc sc_hba;            /* first: the SCSI layer casts to it */

    /* Filled in by the glue. */
    volatile u_char *sc_asr;            /* address (write), aux status (read) */
    volatile u_char *sc_data;           /* register data */
    int     sc_clkfreq;                 /* input clock, 100 kHz units */
    /*
     * Start DMA of len bytes at addr, to the target if write.  Return 0
     * if the glue's DMA cannot reach that buffer; the driver then uses
     * polled I/O.  Null for a board without DMA.
     */
    int     (*sc_dmago)(struct wdc_softc *, caddr_t addr, int len, int write);
    void    (*sc_dmastop)(struct wdc_softc *, int write);

    /* The command on the bus. */
    struct scsi_cdb sc_cdb;             /* hd_go's command, from the unit */
    int     sc_active;                  /* a command is running */
    int     sc_targ;                    /* its target */
    int     sc_write;                   /* data goes to the target */
    int     sc_dma;                     /* the glue's DMA is running */
    int     sc_ctl;                     /* the control register's mode */
    caddr_t sc_ptr;                     /* the next data byte */
    int     sc_left;                    /* data bytes still to move */
    int     sc_pad;                     /* bytes padded or dropped past it */
    int     sc_resumes;                 /* status phase resumes so far */
    int     sc_stat;                    /* status byte, or -1 */

    /* A finished hd_go command, for wdc_finish(). */
    int     sc_done;
    int     sc_dstat, sc_dresid;
    int     sc_finishing;
};

int     wdc_attach(struct wdc_softc *);
int     wdc_intr(struct wdc_softc *);

#endif /* _MACHINE_SCSI_WD33C93VAR_H_ */
