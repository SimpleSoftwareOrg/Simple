#include <stddef.h>

#include "lib/base/core/narrow.h"
#include "lib/io/reqtime/sums/timesums.h"

enum { FIRST_BITS = 8, HALVES = 2, OF_HUNDRED = 100 };

uint32_t timesums_class(uint32_t length_us) {
    uint32_t bits = 0;
    uint32_t found;
    if (length_us >> FIRST_BITS == 0) return 0;
    for (uint32_t rest = length_us >> FIRST_BITS; rest > 1u; rest >>= 1u) bits++;
    found = 1u + HALVES * bits + (length_us >> (bits + FIRST_BITS - 1u) & 1u);
    return found < TIMESUMS_CLASSES ? found : TIMESUMS_CLASSES - 1u;
}

uint32_t timesums_border(uint32_t length_class) {
    uint32_t next = length_class + 1u;
    uint32_t bits;
    if (next >= TIMESUMS_CLASSES) return UINT32_MAX;
    bits = (next - 1u) / HALVES + FIRST_BITS;
    return (1u << bits) + ((next & 1u) == 0 ? 1u << (bits - 1u) : 0u);
}

uint8_t timesums_day_bit(int64_t day) { return 1u << ((uint64_t)day % TIMESUMS_DAYS) & UINT8_MAX; }

const timesums_day *timesums_day_of(const timesums *sums, int64_t day) {
    const timesums_day *held = day <= 0 ? NULL : &sums->days[(uint64_t)day % TIMESUMS_DAYS];
    return held != NULL && held->day == day ? held : NULL;
}

const timesums_hour *timesums_hour_of(const timesums *sums, int64_t hour) {
    const timesums_hour *held = hour <= 0 ? NULL : &sums->hours[(uint64_t)hour % TIMESUMS_HOURS];
    return held != NULL && held->hour == hour ? held : NULL;
}

static uint32_t most_of(const uint32_t *classes, uint64_t hundredths, uint32_t worst_us) {
    uint64_t wanted = (hundredths + OF_HUNDRED - 1u) / OF_HUNDRED;
    uint64_t passed = 0;
    for (uint32_t index = 0; index < TIMESUMS_CLASSES; index++) {
        passed += classes[index];
        if (passed >= wanted && wanted > 0) return core_at_most_u32(timesums_border(index), worst_us);
    }
    return worst_us;
}

uint32_t timesums_most(const timesums_day *day, uint32_t name, uint32_t of_hundred) {
    const timesums_total *total = &day->totals[name];
    return most_of(day->classes[name], (uint64_t)total->count * of_hundred, total->worst_us);
}

uint32_t timesums_taps_most(const timesums_taps *taps, uint32_t of_hundred) {
    uint64_t drawn = 0;
    for (uint32_t index = 0; index < TIMESUMS_CLASSES; index++) drawn += taps->classes[index];
    return most_of(taps->classes, drawn * of_hundred, taps->worst_us);
}

uint32_t timesums_slow_count(const timesums *sums) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < TIMESUMS_LAST; index++) count += sums->slow >> index & 1u;
    return count;
}

static const timesums_day *sized_day(const timesums *sums, int64_t day) {
    const timesums_day *held = timesums_day_of(sums, day);
    return held == NULL || held->log_bytes == 0 || held->log_bytes > INT64_MAX ? NULL : held;
}

bool timesums_grown(const timesums *sums, int64_t day, int64_t *bytes) {
    static const int64_t MICROS = 1000000;
    static const int64_t DAY_S = 86400;
    const timesums_day *before = sized_day(sums, day - 1);
    const timesums_day *after = sized_day(sums, day);
    if (before == NULL || after == NULL || after->log_bytes < before->log_bytes) return false;
    const int64_t grown = (int64_t)(after->log_bytes - before->log_bytes);
    const int64_t between_s = (after->log_us - before->log_us) / MICROS;
    *bytes = between_s <= DAY_S ? grown : grown / between_s * DAY_S + grown % between_s * DAY_S / between_s;
    return true;
}
