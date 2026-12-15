/*
 * The A3000's SCSI DMA controller, the SDMAC, with the WD33C93A behind
 * it (D84).  Offsets and bits from NetBSD's amiga/dev/ahscreg.h,
 * checked against WinUAE's a2091.cpp.  The SDMAC reaches all of the
 * 32-bit address space; the old SDMAC (Ramsey before rev. F) moves
 * longwords and needs a longword-aligned address, the later one words.
 */
#ifndef _MACHINE_A3000_AHSC_H_
#define _MACHINE_A3000_AHSC_H_

#define SDMAC_BASE      0xdd0000
#define SDMAC_W(r)      (*(volatile unsigned short *) (SDMAC_BASE + (r)))
#define SDMAC_L(r)      (*(volatile unsigned int *) (SDMAC_BASE + (r)))

#define SDMAC_DAWR      0x02    /* DACK width, word */
#define SDMAC_CNTR      0x0a    /* control, word */
#define SDMAC_ACR       0x0c    /* DMA address, long */
#define SDMAC_ST_DMA    0x12    /* strobes: write anything */
#define SDMAC_FLUSH     0x16
#define SDMAC_CINT      0x1a
#define SDMAC_ISTR      0x1e    /* interrupt status, word */
#define SDMAC_SP_DMA    0x3e
#define SDMAC_SASR      0x41    /* WD33C93 address / aux status, byte */
#define SDMAC_SCMD      0x43    /* WD33C93 register data, byte */

#define DAWR_AHSC       3

#define CNTR_TCEN       0x20    /* terminal count enable */
#define CNTR_PREST      0x10    /* peripheral reset */
#define CNTR_PDMD       0x08    /* peripheral device: SCSI */
#define CNTR_INTEN      0x04    /* interrupt enable */
#define CNTR_DDIR       0x02    /* direction: host to peripheral */

#define ISTR_INT_F      0x80    /* interrupt follow */
#define ISTR_INTS       0x40    /* the WD33C93 interrupts */
#define ISTR_E_INT      0x20    /* end of process interrupt */
#define ISTR_INT_P      0x10    /* interrupt pending */
#define ISTR_FE_FLG     0x01    /* FIFO empty */

#define AHSC_ID         7       /* our SCSI ID */
#define AHSC_CLKFREQ    143     /* the WD33C93's clock, 14.3 MHz */

#ifdef KERNEL
void ahscintr(void);
#endif

#endif /* _MACHINE_A3000_AHSC_H_ */
