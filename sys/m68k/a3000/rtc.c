/*
 * Battery-backed clock of the Amiga 3000, a Ricoh RP5C01, after NetBSD's
 * amiga/dev/a34kbbc.c (v1.23): hold the count, then read or write the
 * BCD digits.
 *
 * The chip holds UTC, or with option RTC_OFFSET local time that many
 * minutes west of Greenwich, as AmigaOS keeps it (NetBSD's rtc_offset).
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/kernel.h>
#include <machine/clock_subr.h>
#include <machine/a3000/a3000.h>

#ifndef RTC_OFFSET
#define RTC_OFFSET      0
#endif

#define BCD(r)          (RTC(r) & 0xf)
#define BCD2(r)         (BCD((r) + 1) * 10 + BCD(r))

/*
 * Read the chip, with the count held.  Returns -1 if the time read is
 * not a valid date.
 */
static time_t
rtc_read()
{
    struct clock_ymdhms dt;
    int h24, pm;
    time_t secs;

    RTC(RTC_MODE) = RTC_MODE_BANK1;
    h24 = RTC(RTC_24H) & 1;
    RTC(RTC_MODE) = 0;

    dt.dt_sec = BCD2(RTC_SEC1);
    dt.dt_min = BCD2(RTC_MIN1);
    pm = 0;
    if (h24)
        dt.dt_hour = BCD2(RTC_HOUR1);
    else {
        pm = BCD(RTC_HOUR10) & RTC_HOUR10_PM;
        dt.dt_hour = ((BCD(RTC_HOUR10) & 1) * 10 + BCD(RTC_HOUR1)) % 12;
    }
    dt.dt_day = BCD2(RTC_DAY1);
    dt.dt_mon = BCD2(RTC_MON1);
    dt.dt_year = 1900 + BCD2(RTC_YEAR1);
    RTC(RTC_MODE) = RTC_MODE_TIMER;

    if (pm)
        dt.dt_hour += 12;
    if (dt.dt_year < 1970)
        dt.dt_year += 100;
    secs = clock_ymdhms_to_secs(&dt);
    if (secs < 0)
        return -1;
    return secs + RTC_OFFSET * 60L;
}

/*
 * Set the time of day from the clock chip.  base is the root filesystem
 * time, used instead if the chip has no valid time or reads earlier.
 */
void
inittodr(time_t base)
{
    time_t secs = rtc_read();
    int ok = secs >= 0 && secs >= base;

    time.tv_sec = ok ? secs : base;
    time.tv_usec = 0;
    lbolt = 0;
    if (! ok)
        printf("WARNING: RTC behind file system time -- CHECK AND RESET THE DATE!\n");
}

/*
 * Write the time of day to the chip, in 24 hour mode.
 */
void
resettodr()
{
    struct clock_ymdhms dt;
    time_t secs = time.tv_sec - RTC_OFFSET * 60L;
    int s;

    if (secs < 0)
        return;
    clock_secs_to_ymdhms(secs, &dt);

    s = splhigh();
    RTC(RTC_MODE) = RTC_MODE_BANK1;
    RTC(RTC_24H) = 1;
    RTC(RTC_LEAP) = dt.dt_year % 4;
    RTC(RTC_MODE) = 0;
    RTC(RTC_SEC1) = dt.dt_sec % 10;
    RTC(RTC_SEC10) = dt.dt_sec / 10;
    RTC(RTC_MIN1) = dt.dt_min % 10;
    RTC(RTC_MIN10) = dt.dt_min / 10;
    RTC(RTC_HOUR1) = dt.dt_hour % 10;
    RTC(RTC_HOUR10) = dt.dt_hour / 10;
    RTC(RTC_WDAY) = dt.dt_wday;
    RTC(RTC_DAY1) = dt.dt_day % 10;
    RTC(RTC_DAY10) = dt.dt_day / 10;
    RTC(RTC_MON1) = dt.dt_mon % 10;
    RTC(RTC_MON10) = dt.dt_mon / 10;
    RTC(RTC_YEAR1) = dt.dt_year % 10;
    RTC(RTC_YEAR10) = dt.dt_year / 10 % 10;
    RTC(RTC_MODE) = RTC_MODE_TIMER;
    splx(s);
}
