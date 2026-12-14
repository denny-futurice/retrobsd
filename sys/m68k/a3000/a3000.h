/*
 * Amiga 3000 hardware: the custom chips (Paula), the two 8520 CIAs and
 * the motherboard memory (D73).  From the Amiga Hardware Reference
 * Manual and the A3000 technical reference; checked against WinUAE.
 */
#ifndef _MACHINE_A3000_H_
#define _MACHINE_A3000_H_

/*
 * Motherboard fast RAM (Ramsey) fills down from here; the kernel runs
 * in it from KERNEL_DATA_START (machparam.h).  Chip RAM is at 0.
 */
#define A3000_FASTRAM_END       0x08000000

/*
 * Fat Gary: bit 7 of GARY_TOENB set makes a bus timeout (an access to
 * nothing) a bus error instead of ending the cycle (D76).  Nothing is
 * at GARY_NOTHING.
 */
#define GARY_TOENB              (*(volatile u_char *) 0xde0001)
#define GARY_TOENB_BERR         0x80
#define GARY_NOTHING            0xd00000

/*
 * Battery-backed clock, a Ricoh RP5C01 (RF5C01A): sixteen 4-bit
 * registers in the low nibble of every fourth byte (NetBSD amiga/dev/
 * rtc.h).  Registers 0 to 12 are BCD digits, low digit first; the
 * mode in RTC_MODE selects bank 0, the time, or bank 1, the alarm with
 * the 12/24 hour select and the leap year counter.  Clearing TIMER_EN
 * holds the count so the digits read and write as one.
 */
#define RTC_BASE        0xdc0003
#define RTC(r)          (*(volatile unsigned char*) (RTC_BASE + ((r) << 2)))

#define RTC_SEC1        0       /* bank 0 */
#define RTC_SEC10       1
#define RTC_MIN1        2
#define RTC_MIN10       3
#define RTC_HOUR1       4
#define RTC_HOUR10      5       /* bit 1 is PM in 12 hour mode */
#define RTC_WDAY        6
#define RTC_DAY1        7
#define RTC_DAY10       8
#define RTC_MON1        9
#define RTC_MON10       10
#define RTC_YEAR1       11
#define RTC_YEAR10      12
#define RTC_MODE        13
#define RTC_TEST        14
#define RTC_RESET       15

#define RTC_24H         10      /* bank 1: bit 0 set for 24 hours */
#define RTC_LEAP        11      /* bank 1: year % 4 */

#define RTC_MODE_BANK1  0x01
#define RTC_MODE_TIMER  0x08    /* TIMER_EN: the clock counts */
#define RTC_HOUR10_PM   0x02

/*
 * Custom chip registers, 16 bits wide.  The write registers for the
 * interrupt and DMA controls take SETCLR in bit 15: set, it sets the
 * other bits written as 1; clear, it clears them.
 */
#define CUSTOM_BASE     0xdff000
#define CUSTOM(r)       (*(volatile unsigned short*) (CUSTOM_BASE + (r)))

#define SERDATR         0x018   /* serial data and status, read */
#define INTENAR         0x01c   /* interrupt enable, read */
#define INTREQR         0x01e   /* interrupt request, read */
#define SERDAT          0x030   /* serial data, write */
#define SERPER          0x032   /* serial period, write */
#define DMACON          0x096   /* DMA control, write */
#define INTENA          0x09a   /* interrupt enable, write */
#define INTREQ          0x09c   /* interrupt request, write */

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

/* DMACON: every DMA channel and the master enable */
#define DMA_ALL         0x7fff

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
#define CIA_CR_KEEP     0xc0

/*
 * The CIA timers count the E clock, a tenth of the CPU clock of the
 * original Amigas: 709379 Hz on PAL, 715909 Hz on NTSC machines.
 * loadbsd passes the frequency in d4 (D75); without it, PAL.
 */
#define ECLOCK_PAL      709379
extern u_int eclock;

#endif /* _MACHINE_A3000_H_ */
