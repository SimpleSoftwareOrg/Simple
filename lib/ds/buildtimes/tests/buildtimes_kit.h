#ifndef LIB_DS_BUILDTIMES_TESTS_BUILDTIMES_KIT_H
#define LIB_DS_BUILDTIMES_TESTS_BUILDTIMES_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/buildtimes/buildtimes.h"

enum { BUILDTIMES_PLAIN_MOST = 10000 };

typedef struct buildtimes_plain {
    buildtimes_goal goal;
    uint32_t times_ms[BUILDTIMES_PLAIN_MOST];
    uint32_t count;
    uint64_t faults;
    uint64_t since_ms;
    bool missed;
} buildtimes_plain;

__attribute__((warn_unused_result)) buildtimes_goal buildtimes_kit_goal(void);
__attribute__((warn_unused_result)) buildtimes_line buildtimes_kit_line(uint64_t at_ms, uint32_t ended_ms);
__attribute__((warn_unused_result)) bool buildtimes_kit_feed(buildtimes_series *series, uint32_t count, uint32_t ended_ms);

void buildtimes_plain_begin(buildtimes_plain *plain, const buildtimes_goal *goal);
__attribute__((warn_unused_result)) bool buildtimes_plain_add(buildtimes_plain *plain, const buildtimes_line *line);
__attribute__((warn_unused_result)) bool buildtimes_plain_agrees(const buildtimes_plain *plain, const buildtimes_series *series);

#endif
