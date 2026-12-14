/*
 * Conversion between seconds since 1970 (UTC) and the calendar fields of
 * a time of day clock chip, for the boards' inittodr() and resettodr().
 */
#ifndef _MACHINE_CLOCK_SUBR_H_
#define _MACHINE_CLOCK_SUBR_H_

struct clock_ymdhms {
    int dt_year;        /* 1970 to 2037 */
    int dt_mon;         /* 1 to 12 */
    int dt_day;         /* 1 to 31 */
    int dt_wday;        /* 0 to 6, Sunday is 0 */
    int dt_hour;        /* 0 to 23 */
    int dt_min;         /* 0 to 59 */
    int dt_sec;         /* 0 to 59 */
};

/*
 * Seconds since 1970, or -1 if a field is out of range.  dt_wday is
 * not checked.
 */
time_t clock_ymdhms_to_secs(const struct clock_ymdhms *dt);

/*
 * The calendar fields of secs, which is at least 0.
 */
void clock_secs_to_ymdhms(time_t secs, struct clock_ymdhms *dt);

#endif /* _MACHINE_CLOCK_SUBR_H_ */
