/*
 * Calendar conversion for the time of day clock chips: proleptic
 * Gregorian, UTC, from 1970 to the end of 2037 where a 32-bit time_t
 * runs out.
 */
#include <sys/param.h>
#include <machine/clock_subr.h>

#define SECDAY          (24L * 60 * 60)

static const short monthdays[12] = {
    31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
};

static int
isleap(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

static int
days_in_month(int year, int mon)
{
    return monthdays[mon - 1] + (mon == 2 && isleap(year));
}

/* Leap years from 1 to year */
static int
nleap(int year)
{
    return year / 4 - year / 100 + year / 400;
}

time_t
clock_ymdhms_to_secs(const struct clock_ymdhms *dt)
{
    long days;
    int mon;

    if (dt->dt_year < 1970 || dt->dt_year > 2037 ||
        dt->dt_mon < 1 || dt->dt_mon > 12 ||
        dt->dt_day < 1 || dt->dt_day > days_in_month(dt->dt_year, dt->dt_mon) ||
        dt->dt_hour < 0 || dt->dt_hour > 23 ||
        dt->dt_min < 0 || dt->dt_min > 59 ||
        dt->dt_sec < 0 || dt->dt_sec > 59)
        return -1;

    days = (dt->dt_year - 1970) * 365L + nleap(dt->dt_year - 1) - nleap(1969);
    for (mon = 1; mon < dt->dt_mon; mon++)
        days += days_in_month(dt->dt_year, mon);
    days += dt->dt_day - 1;
    return ((days * 24 + dt->dt_hour) * 60 + dt->dt_min) * 60 + dt->dt_sec;
}

void
clock_secs_to_ymdhms(time_t secs, struct clock_ymdhms *dt)
{
    long days = secs / SECDAY;
    long rem = secs % SECDAY;
    int n;

    dt->dt_hour = rem / 3600;
    dt->dt_min = rem / 60 % 60;
    dt->dt_sec = rem % 60;
    dt->dt_wday = (days + 4) % 7;          /* 1 January 1970 was a Thursday */

    for (dt->dt_year = 1970; days >= (n = 365 + isleap(dt->dt_year)); dt->dt_year++)
        days -= n;
    for (dt->dt_mon = 1; days >= (n = days_in_month(dt->dt_year, dt->dt_mon)); dt->dt_mon++)
        days -= n;
    dt->dt_day = days + 1;
}
