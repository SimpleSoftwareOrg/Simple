#include "lib/drv/boxuse/src/boxuse_parts.h"
#include "lib/fmt/kernkeys/kernkeys.h"

enum { BOXUSE_NEAR_PARTS = 20, BOXUSE_HALF_DIVISOR = 2 };

static const uint32_t BOXUSE_THIN_STEP = 2u;
static const uint32_t BOXUSE_MIDDLE_DIVISOR = 2u;

static const boxuse_amount boxuse_nothing = {0, false};

static void boxuse_thin(boxuse *use) {
    use->kept = BOXUSE_SAMPLES / BOXUSE_HALF_DIVISOR;
    use->stride *= BOXUSE_THIN_STEP;
    for (uint32_t place = 0; place < use->kept; place++) {
        use->samples[place] = use->samples[BOXUSE_THIN_STEP * place];
    }
}

static void boxuse_keep(boxuse *use, uint64_t sample) {
    use->highest = sample > use->highest ? sample : use->highest;
    if (use->sampled % use->stride == 0u) {
        if (use->kept == BOXUSE_SAMPLES) {
            boxuse_thin(use);
        }
        use->samples[use->kept] = sample;
        use->kept++;
    }
    use->sampled++;
}

void boxuse_sample(boxuse *use) {
    boxuse_amount own = {0, true};
    boxuse_amount shared = {0, true};
    boxuse_amount sum;
    core_str_t text;
    if (!boxuse_read(use, "memory.stat", &text) || !kernkeys_find(text, core_str_from_cstr("anon"), &own.value)
        || !kernkeys_find(text, core_str_from_cstr("shmem"), &shared.value)) {
        return;
    }
    sum = boxuse_added(own, shared);
    boxuse_keep(use, sum.known ? sum.value : UINT64_MAX);
}

static bool boxuse_is_middle(const boxuse *use, uint64_t sample) {
    uint32_t middle = (use->kept - 1u) / BOXUSE_MIDDLE_DIVISOR;
    uint32_t below = 0;
    uint32_t same = 0;
    for (uint32_t place = 0; place < use->kept; place++) {
        below += use->samples[place] < sample ? 1u : 0u;
        same += use->samples[place] == sample ? 1u : 0u;
    }
    return below <= middle && middle < below + same;
}

boxuse_amount boxuse_memory_at_rest(const boxuse *use) {
    for (uint32_t place = 0; place < use->kept; place++) {
        if (boxuse_is_middle(use, use->samples[place])) {
            return (boxuse_amount){use->samples[place], true};
        }
    }
    return boxuse_nothing;
}

static bool boxuse_peak_is_own(const boxuse *use) {
    boxuse_amount before = use->start.peak;
    boxuse_amount after = use->now.peak;
    return before.known && after.known && (before.value == 0u || after.value > before.value);
}

static bool boxuse_is_near(uint64_t peak, uint64_t limit) {
    return peak >= limit - limit / BOXUSE_NEAR_PARTS;
}

boxuse_amount boxuse_highest_memory(boxuse *use) {
    boxuse_amount stops = boxuse_grown(use->start.stops, use->now.stops);
    kernlimit limit;
    core_str_t text;
    if (!boxuse_peak_is_own(use) || !boxuse_read(use, "memory.max", &text) || !kernkeys_limit(text, &limit) || limit.period_us != 0u) {
        return boxuse_nothing;
    }
    if (limit.none || !boxuse_is_near(use->now.peak.value, limit.amount) || (stops.known && stops.value > 0u)) {
        return use->now.peak;
    }
    return (boxuse_amount){use->highest, stops.known && use->kept > 0u};
}
