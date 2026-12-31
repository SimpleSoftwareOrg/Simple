#include "lib/base/core/narrow.h"
#include "lib/mod/clock/catalog/clockwake.h"

enum { CLOCKWAKE_MICROS = 1000000 };

uint32_t clockwake_fold(uint32_t wake_s, const clock_wake *wake) {
    uint32_t asked = wake->after_s > 1u ? wake->after_s : 1u;
    if (wake_s == 0 || asked < wake_s) return asked;
    return wake_s;
}

uint32_t clockwake_end(int64_t time_us, uint32_t wait_s) {
    int64_t end_s = time_us / CLOCKWAKE_MICROS + wait_s;
    uint32_t out = 0;
    if (time_us < CLOCKWAKE_MICROS || !core_narrow_u32((uint64_t)end_s, &out)) return 0;
    return out;
}

uint32_t clockwake_left(uint32_t end_s, uint32_t wait_s, int64_t time_us) {
    int64_t left_s = (int64_t)end_s - time_us / CLOCKWAKE_MICROS;
    uint32_t out = 0;
    if (end_s == 0 || left_s < 1 || left_s > wait_s || !core_narrow_u32((uint64_t)left_s, &out)) return 0;
    return out;
}

clockwake_need clockwake_data(int64_t until_s, bool time_known) {
    clockwake_need need = {.seconds = CLOCKWAKE_UNKNOWN_S, .data_time = true};
    if (!time_known) return need;
    if (until_s >= 1 && until_s < CLOCKWAKE_DATA_MAX_S) {
        need.seconds = core_at_most_u32((uint64_t)until_s, CLOCKWAKE_DATA_MAX_S);
        return need;
    }
    need.seconds = until_s < 1 ? 1u : CLOCKWAKE_DATA_MAX_S;
    return need;
}

clockwake_need clockwake_least(clockwake_need first, clockwake_need second) {
    if (first.seconds == 0) return second;
    if (second.seconds == 0) return first;
    if (second.seconds < first.seconds) return second;
    if (second.seconds == first.seconds && !second.data_time) return second;
    return first;
}
