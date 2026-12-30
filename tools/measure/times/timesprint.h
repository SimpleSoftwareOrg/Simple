#ifndef TOOLS_MEASURE_TIMES_TIMESPRINT_H
#define TOOLS_MEASURE_TIMES_TIMESPRINT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/io/reqtime/row/timerow.h"
#include "lib/io/reqtime/row/timetap.h"

enum { TIMESPRINT_LINE_BYTES = 288 };

typedef struct timesprint {
    bool (*write)(void *context, const char *text, size_t length);
    void *context;
    uint64_t rows;
    uint64_t others;
    uint64_t skipped;
    uint32_t held;
    bool taps;
    bool failed;
    uint8_t reserved[2];
    unsigned char window[TIMEROW_BYTES];
    char text[TIMESPRINT_LINE_BYTES];
} timesprint;

__attribute__((warn_unused_result)) bool timesprint_head(timesprint *print);
__attribute__((warn_unused_result)) bool timesprint_take(timesprint *print, const unsigned char *bytes, size_t len);
void timesprint_end(timesprint *print);

#endif
