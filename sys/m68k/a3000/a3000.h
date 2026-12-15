/*
 * Amiga 3000 hardware: Fat Gary, the clock and the motherboard memory
 * (D73); the custom chips and CIAs are in amiga/custom.h.  From the
 * A3000 technical reference; checked against WinUAE.
 */
#ifndef _MACHINE_A3000_H_
#define _MACHINE_A3000_H_

/* The custom chips and the CIAs, shared with the other Amigas. */
#include <machine/amiga/custom.h>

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

#endif /* _MACHINE_A3000_H_ */
