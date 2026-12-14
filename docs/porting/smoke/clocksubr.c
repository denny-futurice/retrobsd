/*
 * sys/m68k/clock_subr.c: seconds since 1970 to calendar fields and back,
 * at known dates, and out of range fields refused.
 */
#include "ttest.h"
#include <machine/clock_subr.h>

static const struct {
    time_t secs;
    struct clock_ymdhms dt;
} dates[] = {
    { 0,          { 1970,  1,  1, 4,  0,  0,  0 } },
    { 951782400,  { 2000,  2, 29, 2,  0,  0,  0 } },
    { 1000000000, { 2001,  9,  9, 0,  1, 46, 40 } },
    { 1234567890, { 2009,  2, 13, 5, 23, 31, 30 } },
    { 1709251199, { 2024,  2, 29, 4, 23, 59, 59 } },
    { 2145916799, { 2037, 12, 31, 4, 23, 59, 59 } },
};

static const struct clock_ymdhms bad[] = {
    { 1969, 12, 31, 0, 23, 59, 59 },
    { 2038,  1,  1, 0,  0,  0,  0 },
    { 2023,  2, 29, 0,  0,  0,  0 },
    { 2100,  2, 29, 0,  0,  0,  0 },
    { 2024,  0,  1, 0,  0,  0,  0 },
    { 2024, 13,  1, 0,  0,  0,  0 },
    { 2024,  4, 31, 0,  0,  0,  0 },
    { 2024,  1,  0, 0,  0,  0,  0 },
    { 2024,  1,  1, 0, 24,  0,  0 },
    { 2024,  1,  1, 0,  0, 60,  0 },
    { 2024,  1,  1, 0,  0,  0, 60 },
};

void
got_signal(int sig)
{
    check("no signal", 0);
}

int
main()
{
    struct clock_ymdhms dt;
    int i, tosecs = 1, toymd = 1, refused = 1;

    ttest_init();
    for (i = 0; i < sizeof dates / sizeof dates[0]; i++) {
        if (clock_ymdhms_to_secs(&dates[i].dt) != dates[i].secs)
            tosecs = 0;
        clock_secs_to_ymdhms(dates[i].secs, &dt);
        if (dt.dt_year != dates[i].dt.dt_year || dt.dt_mon != dates[i].dt.dt_mon ||
            dt.dt_day != dates[i].dt.dt_day || dt.dt_wday != dates[i].dt.dt_wday ||
            dt.dt_hour != dates[i].dt.dt_hour || dt.dt_min != dates[i].dt.dt_min ||
            dt.dt_sec != dates[i].dt.dt_sec)
            toymd = 0;
    }
    for (i = 0; i < sizeof bad / sizeof bad[0]; i++)
        if (clock_ymdhms_to_secs(&bad[i]) != -1)
            refused = 0;
    check("to secs", tosecs);
    check("to ymdhms", toymd);
    check("bad fields refused", refused);
    report("clocksubr");
}
