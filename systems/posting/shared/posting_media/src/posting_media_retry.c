#include <stdint.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/shared/posting_media/posting_media.h"

enum { BACKOFF_GROWTH = 2 };

uint32_t posting_media_backoff_s(uint32_t base_s, uint32_t cap_s, uint8_t count) {
    uint32_t value = base_s;
    if (value == 0 || cap_s == 0) return 0;
    if (value >= cap_s) return cap_s;
    for (uint8_t step = 0; step < count; step++) {
        if (value >= cap_s / BACKOFF_GROWTH) return cap_s;
        value = value * BACKOFF_GROWTH;
    }
    return value > cap_s ? cap_s : value;
}

uint32_t posting_media_left_after(uint32_t left_s, uint8_t fresh, uint64_t step_s) {
    uint32_t step = 0;
    if (fresh != 0) return left_s;
    if (step_s >= (uint64_t)left_s) return 0;
    memcpy(&step, &step_s, sizeof step);
    return left_s - step;
}

uint32_t posting_media_clamp_wait(uint32_t wait_s) {
    return wait_s > POSTING_MEDIA_WAIT_MAX_S ? POSTING_MEDIA_WAIT_MAX_S : wait_s;
}

int64_t posting_media_time_utc(int64_t time_us) {
    if (time_us == INT64_MIN) return 0;
    return time_us / CORE_MICROS_PER_SECOND;
}
