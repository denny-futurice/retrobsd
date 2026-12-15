/*
 * Western Digital WD33C93 SCSI bus interface controller (D84): the
 * registers and bits the driver uses, written from the WD33C93B data
 * sheet and checked against NetBSD's sbicreg.h.  The driver keeps to
 * the original 33C93's behaviour (the A3000 has a 33C93A): no
 * advanced features, so none of the B's queue tag or FIFO registers.
 *
 * The registers are reached through two host ports: the address
 * register (write) / auxiliary status (read), and the data port.
 * After a data port access the address register moves on to the
 * next register, except at the command, data and auxiliary status
 * registers.
 */
#ifndef _MACHINE_SCSI_WD33C93REG_H_
#define _MACHINE_SCSI_WD33C93REG_H_

/* Register numbers */
#define WD_OWNID        0x00    /* own ID at reset; CDB size afterwards */
#define WD_CONTROL      0x01
#define WD_TIMEOUT      0x02    /* selection timeout */
#define WD_CDB1         0x03    /* CDB1 to CDB12 at 0x03 to 0x0e */
#define WD_TLUN         0x0f    /* target LUN; the status byte after S&T */
#define WD_CMDPHASE     0x10    /* command phase of Select-and-Transfer */
#define WD_SYNC         0x11    /* synchronous transfer */
#define WD_TC_HI        0x12    /* 24-bit transfer count, MSB first */
#define WD_TC_MID       0x13
#define WD_TC_LO        0x14
#define WD_DESTID       0x15    /* destination ID */
#define WD_SRCID        0x16    /* source ID: reselection enables */
#define WD_CSR          0x17    /* SCSI status; reading clears ASR INT */
#define WD_CMD          0x18
#define WD_DATA         0x19

/* Own ID, sampled by RESET: the input clock divisor and our SCSI ID */
#define WD_OWNID_FS_8_10    0x00    /* 8 to 10 MHz */
#define WD_OWNID_FS_12_15   0x40    /* 12 to 15 MHz */
#define WD_OWNID_FS_16_20   0x80    /* 16 to 20 MHz */
#define WD_OWNID_EAF        0x08    /* advanced features: left off */

/* Auxiliary status */
#define WD_ASR_INT      0x80    /* interrupt pending: read WD_CSR */
#define WD_ASR_LCI      0x40    /* last command ignored */
#define WD_ASR_BSY      0x20    /* a level II command is running */
#define WD_ASR_CIP      0x10    /* the command register is busy */
#define WD_ASR_PE       0x02    /* parity error */
#define WD_ASR_DBR      0x01    /* data buffer ready, polled I/O */

/* Control */
#define WD_CTL_POLLED   0x00    /* data through the data register */
#define WD_CTL_DMA      0x80    /* data through the DMA handshake */
#define WD_CTL_EDI      0x08    /* one interrupt at the end, after bus free */
#define WD_CTL_IDI      0x04    /* intermediate disconnect interrupt */

/* Destination ID */
#define WD_DESTID_DPD   0x40    /* data phase direction: in to the host */

/* Selection timeout register value for ms milliseconds at clk 100 kHz */
#define WD_TIMEOUT_VAL(ms, clk) ((ms) * (clk) / 800 + 1)

/* Commands */
#define WD_CMD_RESET        0x00
#define WD_CMD_ABORT        0x01
#define WD_CMD_DISC         0x04
#define WD_CMD_SEL_ATN_XFER 0x08    /* Select-with-ATN-and-Transfer */
#define WD_CMD_XFER_INFO    0x20    /* Transfer Info */

/* Command phase values for Select-and-Transfer */
#define WD_PHASE_START  0x00    /* from selection */
#define WD_PHASE_STATUS 0x46    /* resume at the status phase */

/*
 * SCSI status (WD_CSR) values: a group in the high bits and, for most
 * groups, the SCSI bus phase in the low three bits.
 */
#define WD_CSR_RESET        0x00    /* RESET done */
#define WD_CSR_RESET_EAF    0x01    /* RESET done, advanced features on */
#define WD_CSR_SELECT       0x11    /* selection done */
#define WD_CSR_SEL_XFER     0x16    /* Select-and-Transfer done */
#define WD_CSR_XFER_DONE    0x18    /* | phase: Transfer Info done */
#define WD_CSR_UNEXP_DISC   0x41    /* the target went bus free */
#define WD_CSR_SEL_TIMEOUT  0x42    /* no target at that ID */
#define WD_CSR_UNEXP        0x48    /* | phase: an unexpected phase */
#define WD_CSR_DISC         0x85    /* disconnected */
#define WD_CSR_SRV_REQ      0x88    /* | phase: the target asks */

#define WD_CSR_GROUP(csr)   ((csr) & 0xf8)
#define WD_CSR_PHASE(csr)   ((csr) & 0x07)

/* SCSI bus phases */
#define WD_PHS_DATA_OUT     0
#define WD_PHS_DATA_IN      1
#define WD_PHS_COMMAND      2
#define WD_PHS_STATUS       3
#define WD_PHS_MESS_OUT     6
#define WD_PHS_MESS_IN      7

#endif /* _MACHINE_SCSI_WD33C93REG_H_ */
