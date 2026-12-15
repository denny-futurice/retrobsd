/*
 * Amiga custom chips (Agnus, Denise, Paula) and the two 8520 CIAs,
 * shared by the Amiga boards (D86, 06-graphics-console.md E1).  From the
 * Amiga Hardware Reference Manual, appendix A (register summary) and
 * chapters 2, 3 and 6; checked against WinUAE.  No kernel types, so that
 * the WinUAE ROM tests can include it.
 */
#ifndef _MACHINE_AMIGA_CUSTOM_H_
#define _MACHINE_AMIGA_CUSTOM_H_

/*
 * Custom chip registers, 16 bits wide.  The write registers for the
 * interrupt and DMA controls take SETCLR in bit 15: set, it sets the
 * other bits written as 1; clear, it clears them.  A pointer register
 * pair (xxxPTH, xxxPTL) is written as one longword with CUSTOML().
 */
#define CUSTOM_BASE     0xdff000
#define CUSTOM(r)       (*(volatile unsigned short*) (CUSTOM_BASE + (r)))
#define CUSTOML(r)      (*(volatile unsigned long*) (CUSTOM_BASE + (r)))

#define DMACONR         0x002   /* DMA control and blitter status, read */
#define VPOSR           0x004   /* LOF and the high vertical position bits */
#define VHPOSR          0x006   /* vertical and horizontal position */
#define SERDATR         0x018   /* serial data and status, read */
#define INTENAR         0x01c   /* interrupt enable, read */
#define INTREQR         0x01e   /* interrupt request, read */
#define SERDAT          0x030   /* serial data, write */
#define SERPER          0x032   /* serial period, write */
#define BLTCON0         0x040   /* blitter: shift A, channels, minterm */
#define BLTCON1         0x042   /* blitter: shift B, mode */
#define BLTAFWM         0x044   /* first word mask for A */
#define BLTALWM         0x046   /* last word mask for A */
#define BLTCPTH         0x048   /* channel pointers, high then low word */
#define BLTBPTH         0x04c
#define BLTAPTH         0x050
#define BLTDPTH         0x054
#define BLTSIZE         0x058   /* height << 6 | width in words: starts */
#define BLTCMOD         0x060   /* modulos, bytes, even */
#define BLTBMOD         0x062
#define BLTAMOD         0x064
#define BLTDMOD         0x066
#define BLTCDAT         0x070   /* channel data, for a channel without DMA */
#define BLTBDAT         0x072
#define BLTADAT         0x074
#define COP1LCH         0x080   /* copper list 1, high then low word */
#define COP1LCL         0x082
#define COPJMP1         0x088   /* strobe: restart the copper at COP1LC */
#define DIWSTRT         0x08e   /* display window start, V7-0 H7-0 */
#define DIWSTOP         0x090   /* display window stop, V7-0 H7-0 */
#define DDFSTRT         0x092   /* display data fetch start */
#define DDFSTOP         0x094   /* display data fetch stop */
#define DMACON          0x096   /* DMA control, write */
#define INTENA          0x09a   /* interrupt enable, write */
#define INTREQ          0x09c   /* interrupt request, write */
#define BPLPTH(n)       (0x0e0 + 4 * (n))   /* bitplane n pointer, n from 0 */
#define BPLPTL(n)       (0x0e2 + 4 * (n))
#define BPLCON0         0x100   /* bitplane control: mode, depth */
#define BPLCON1         0x102   /* horizontal scroll */
#define BPLCON2         0x104   /* priorities */
#define BPL1MOD         0x108   /* modulo, odd planes */
#define BPL2MOD         0x10a   /* modulo, even planes */
#define SPRPOS(n)       (0x140 + 8 * (n))   /* sprite n */
#define SPRCTL(n)       (0x142 + 8 * (n))
#define SPRDATA(n)      (0x144 + 8 * (n))
#define SPRDATB(n)      (0x146 + 8 * (n))
#define COLOR(n)        (0x180 + 2 * (n))   /* 12 bits, 0RGB */
#define BEAMCON0        0x1dc   /* ECS: beam counter control (PAL) */

#define SETCLR          0x8000

/* SERDATR status bits; the data is in the low 8 or 9 bits */
#define SERDATR_OVRUN   0x8000  /* receive overrun */
#define SERDATR_RBF     0x4000  /* receive buffer full */
#define SERDATR_TBE     0x2000  /* transmit buffer empty */
#define SERDATR_TSRE    0x1000  /* transmit shift register empty */

/* SERDAT: 8 data bits and one stop bit */
#define SERDAT_STOP     0x100

/*
 * SERPER = colour clock / baud - 1, at most SERPER_MAX (bit 15 selects
 * 9-bit data); the colour clock is 3546895 Hz on PAL and 3579545 Hz on
 * NTSC machines, five times the E clock.  SERPER_9600 is right for both
 * to within 1%, for the console before the E clock is known.
 */
#define SERPER_9600     368
#define SERPER_MAX      0x7fff

/*
 * INTENA and INTREQ bits, and the CPU level each source interrupts at
 * (Paula encodes the highest enabled request on the IPL lines; there
 * are no vectors, the CPU takes the autovector).
 */
#define INT_TBE         0x0001  /* level 1: serial transmit buffer empty */
#define INT_DSKBLK      0x0002  /* level 1: disk block done */
#define INT_SOFT        0x0004  /* level 1: software */
#define INT_PORTS       0x0008  /* level 2: CIA-A and expansion INT2 */
#define INT_COPER       0x0010  /* level 3: copper */
#define INT_VERTB       0x0020  /* level 3: vertical blank */
#define INT_BLIT        0x0040  /* level 3: blitter done */
#define INT_AUD         0x0780  /* level 4: audio channels 0 to 3 */
#define INT_RBF         0x0800  /* level 5: serial receive buffer full */
#define INT_DSKSYNC     0x1000  /* level 5: disk sync */
#define INT_EXTER       0x2000  /* level 6: CIA-B and expansion INT6 */
#define INT_INTEN       0x4000  /* master enable (INTENA only) */
#define INT_ALL         0x3fff  /* every source */

#define INT_LEVEL1      (INT_TBE | INT_DSKBLK | INT_SOFT)
#define INT_LEVEL2      INT_PORTS
#define INT_LEVEL3      (INT_COPER | INT_VERTB | INT_BLIT)
#define INT_LEVEL4      INT_AUD
#define INT_LEVEL5      (INT_RBF | INT_DSKSYNC)
#define INT_LEVEL6      INT_EXTER

/* DMACON bits; DMACONR also has the blitter status */
#define DMA_BBUSY       0x4000  /* DMACONR: blitter busy */
#define DMA_DMAEN       0x0200  /* master enable */
#define DMA_BPLEN       0x0100  /* bitplanes */
#define DMA_COPEN       0x0080  /* copper */
#define DMA_BLTEN       0x0040  /* blitter */
#define DMA_ALL         0x7fff  /* every channel and the master enable */

/* VPOSR: long frame (interlace), V8 */
#define VPOSR_LOF       0x8000
#define VPOSR_V8        0x0001

/* BPLCON0 */
#define BPLCON0_HIRES   0x8000
#define BPLCON0_BPU(n)  ((n) << 12)     /* planes, 0 to 6 */
#define BPLCON0_COLOR   0x0200  /* composite colour enable */
#define BPLCON0_LACE    0x0004

/* BEAMCON0 (ECS Agnus; the OCS ignores it) */
#define BEAMCON0_PAL    0x0020

/*
 * BLTCON0: A shift in bits 15-12, the channels used, the minterm in the
 * low byte (bit 7 for A B C, ..., bit 0 for !A !B !C).  BLTCON1: B shift
 * in bits 15-12, descending mode.
 */
#define BLTCON0_ASH(n)  ((n) << 12)
#define BLTCON0_USEA    0x0800
#define BLTCON0_USEB    0x0400
#define BLTCON0_USEC    0x0200
#define BLTCON0_USED    0x0100
#define BLTCON1_BSH(n)  ((n) << 12)
#define BLTCON1_DESC    0x0002
#define BLTSIZE_HW(h, w) (((h) & 0x3ff) << 6 | ((w) & 0x3f))    /* 1024, 64 as 0 */

/*
 * Copper instructions, two words each (HRM chapter 2): MOVE is the
 * register offset and the value; WAIT is the vertical and horizontal
 * position with bit 0 set, then the compare mask with bit 0 clear (bit
 * 15 set: do not wait for the blitter); END waits for a position never
 * reached.
 */
#define COP_WAIT(v, h)  ((((v) & 0xff) << 8) | ((h) & 0xfe) | 1)
#define COP_WAITMASK    0xfffe
#define COP_END         0xffff

/*
 * The 8520 CIAs, 8 bits wide, one register per 256 bytes.  CIA-A is on
 * the odd bytes and interrupts at level 2 (INT_PORTS), CIA-B on the even
 * bytes at level 6 (INT_EXTER).
 */
#define CIAA_BASE       0xbfe001
#define CIAB_BASE       0xbfd000
#define CIA(base, r)    (*(volatile unsigned char*) ((base) + ((r) << 8)))

#define CIA_TALO        4       /* timer A */
#define CIA_TAHI        5
#define CIA_TBLO        6       /* timer B */
#define CIA_TBHI        7
#define CIA_SDR         12      /* serial data: the keyboard on CIA-A */
#define CIA_ICR         13      /* interrupt control: read clears it */
#define CIA_CRA         14      /* control, timer A */
#define CIA_CRB         15      /* control, timer B */

/*
 * ICR: write bit 7 set to enable the sources written as 1, clear to
 * disable.  A read returns the pending sources, bit 7 set if any is
 * enabled, and clears them all.
 */
#define CIA_ICR_SETCLR  0x80
#define CIA_ICR_TA      0x01    /* timer A underflow */
#define CIA_ICR_TB      0x02    /* timer B underflow */
#define CIA_ICR_SP      0x08    /* serial port: a byte in, or out */
#define CIA_ICR_ALL     0x1f

/*
 * CRA and CRB.  The timers count the E clock (INMODE 0), set START and
 * LOAD to load the latch and run; in one-shot mode the CIA clears
 * START at the underflow.  Bits 6 and 7 select the serial port and TOD
 * modes and are kept.
 */
#define CIA_CR_START    0x01
#define CIA_CR_RUNMODE  0x08    /* one-shot */
#define CIA_CR_LOAD     0x10    /* load the latch now (strobe) */
#define CIA_CRA_SPMODE  0x40    /* CRA: serial port output (CIA-A: KDAT low) */
#define CIA_CR_KEEP     0xc0

/*
 * The CIA timers count the E clock, a tenth of the CPU clock of the
 * original Amigas: 709379 Hz on PAL, 715909 Hz on NTSC machines.
 * loadbsd passes the frequency in d4 (D75); without it, PAL.
 */
#define ECLOCK_PAL      709379
extern unsigned int eclock;

#endif /* _MACHINE_AMIGA_CUSTOM_H_ */
