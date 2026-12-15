#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_WAIT_ICASH_WAIT_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_WAIT_ICASH_WAIT_H

#include <stdbool.h>
#include <stdint.h>

enum { ICASH_WAIT_STREAK_MAX = 8 };

typedef struct icash_wait {
    uint32_t seconds;
    bool data_time;
} icash_wait;

icash_wait icash_wait_plain(uint32_t seconds);
icash_wait icash_wait_larger(icash_wait first, icash_wait second);
icash_wait icash_wait_smaller(icash_wait first, icash_wait second);
icash_wait icash_wait_data(int64_t until_utc, int64_t now_utc);
uint32_t icash_wait_doubled(uint32_t base, uint8_t streak, uint32_t cap);
uint8_t icash_wait_streak(uint8_t streak);

#endif
