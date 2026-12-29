/* stand-in (tests/portable/macsdk/README) */
#ifndef STANDIN_TIME_H
#define STANDIN_TIME_H
#include <sys/types.h>
__BEGIN_DECLS
struct tm {
    int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst;
    long tm_gmtoff;
    char *tm_zone;
};
struct timespec { time_t tv_sec; long tv_nsec; };
#define CLOCKS_PER_SEC 1000000
time_t time(time_t *);
clock_t clock(void);
struct tm *localtime(const time_t *);
struct tm *localtime_r(const time_t *__restrict, struct tm *__restrict);
struct tm *gmtime(const time_t *);
time_t mktime(struct tm *);
size_t strftime(char *__restrict, size_t, const char *__restrict, const struct tm *__restrict);
double difftime(time_t, time_t);
int nanosleep(const struct timespec *, struct timespec *);
__END_DECLS
#endif
