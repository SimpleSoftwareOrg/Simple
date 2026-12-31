#include "lib/sim/boxsim/tests/boxkit.h"

#include <stddef.h>
#include <string.h>

const boxsim_limits BOXKIT_LIMITS = {.memory_bytes = BOXKIT_ROOMY, .disk_bytes = BOXKIT_ROOMY};

static void note(boxkit *kit, const boxkit_seen *seen) {
    if (kit->seen_count < BOXKIT_SEEN) {
        kit->seen[kit->seen_count] = *seen;
        kit->seen_count++;
    }
}

static bool started(void *ctx, uint64_t name) {
    boxkit *kit = ctx;
    kit->state_at_start = boxsim_state_of(&kit->boxes, name);
    if (name == kit->refuse) {
        return false;
    }
    note(kit, &(boxkit_seen){.at_ms = kit->boxes.now_ms, .name = name, .started = 1});
    if (name == kit->crash_at_start) {
        boxsim_crash(&kit->boxes);
    }
    return true;
}

static void ended(void *ctx, uint64_t name, const boxsim_end *end) {
    boxkit *kit = ctx;
    note(kit, &(boxkit_seen){.at_ms = kit->boxes.now_ms, .name = name, .end = *end});
    if (name == kit->crash_at_end) {
        boxsim_crash(&kit->boxes);
    }
}

static const boxsim_hooks_ops boxkit_hooks_ops = {.started = started, .ended = ended};

bool boxkit_open(boxkit *kit, const machinesim_profile *profile) {
    memset(kit, 0, sizeof *kit);
    kit->refuse = BOXSIM_NEVER;
    kit->crash_at_start = BOXSIM_NEVER;
    kit->crash_at_end = BOXSIM_NEVER;
    return boxsim_init(&kit->boxes, profile, &(boxsim_hooks){kit, &boxkit_hooks_ops}, 0);
}

boxsim_rc boxkit_start(boxkit *kit, uint64_t name, const boxsim_script *script) {
    return boxsim_start(&kit->boxes, name, &BOXKIT_LIMITS, script);
}

void boxkit_run_to(boxkit *kit, uint64_t end_ms) {
    uint64_t at_ms = boxsim_next_ms(&kit->boxes);
    while (at_ms <= end_ms) {
        boxsim_advance(&kit->boxes, at_ms);
        at_ms = boxsim_next_ms(&kit->boxes);
    }
    boxsim_advance(&kit->boxes, end_ms);
}

const boxkit_seen *boxkit_end_of(const boxkit *kit, uint64_t name) {
    static const boxkit_seen NONE = {.at_ms = BOXSIM_NEVER};
    const boxkit_seen *found = &NONE;
    for (uint32_t index = 0; index < kit->seen_count; index++) {
        if (kit->seen[index].name == name && kit->seen[index].started == 0) {
            found = &kit->seen[index];
        }
    }
    return found;
}

bool boxkit_ended(const boxkit *kit, uint64_t name, boxsim_cause cause, uint64_t at_ms) {
    const boxkit_seen *seen = boxkit_end_of(kit, name);
    return seen->end.cause == cause && seen->at_ms >= at_ms && seen->at_ms - at_ms <= BOXKIT_NEAR_MS;
}

uint32_t boxkit_count(const boxkit *kit, uint64_t started_count) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < kit->seen_count; index++) {
        count += kit->seen[index].started == started_count ? 1u : 0u;
    }
    return count;
}
