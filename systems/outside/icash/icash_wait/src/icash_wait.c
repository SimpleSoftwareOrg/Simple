#include "systems/outside/icash/icash_wait/icash_wait.h"

#include "lib/mod/clock/catalog/clockwake.h"

icash_wait icash_wait_plain(uint32_t seconds) {
    return (icash_wait){.seconds = seconds, .data_time = false};
}

icash_wait icash_wait_larger(icash_wait first, icash_wait second) {
    if (first.seconds != second.seconds) return first.seconds > second.seconds ? first : second;
    return (icash_wait){.seconds = first.seconds, .data_time = first.data_time && second.data_time};
}

icash_wait icash_wait_smaller(icash_wait first, icash_wait second) {
    if (first.seconds != second.seconds) return first.seconds < second.seconds ? first : second;
    return (icash_wait){.seconds = first.seconds, .data_time = first.data_time && second.data_time};
}

icash_wait icash_wait_data(int64_t until_utc, int64_t now_utc) {
    icash_wait wait = {.seconds = 0, .data_time = true};
    if (until_utc <= now_utc) return wait;
    wait.seconds = clockwake_data(until_utc - now_utc, true).seconds;
    return wait;
}

uint32_t icash_wait_doubled(uint32_t base, uint8_t streak, uint32_t cap) {
    uint32_t shift = 0;
    uint32_t delay;
    if (streak > ICASH_WAIT_STREAK_MAX) shift = ICASH_WAIT_STREAK_MAX - 1u;
    else if (streak > 0) shift = streak - 1u;
    delay = base << shift;
    return delay < cap ? delay : cap;
}

uint8_t icash_wait_streak(uint8_t streak) {
    uint8_t next = streak;
    if (next < ICASH_WAIT_STREAK_MAX) next++;
    else next = ICASH_WAIT_STREAK_MAX;
    return next;
}
