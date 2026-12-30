#ifndef LIB_IO_REQTIME_SUMS_TIMESUMS_INTERNAL_H
#define LIB_IO_REQTIME_SUMS_TIMESUMS_INTERNAL_H

#include "lib/io/reqtime/sums/timesums.h"

void timesums_answered(timesums *sums, int64_t day, const timerow *row);
void timesums_tapped(timesums *sums, timesums_day *day, const timetap *tap);

#endif
