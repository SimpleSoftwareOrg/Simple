#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/sim/placesim/src/placesim_internal.h"

typedef struct moving_sums {
    uint64_t operations;
    uint64_t disk_kib;
    uint64_t link_kib;
} moving_sums;

static uint64_t known(uint32_t amount) {
    return amount == DEMAND_UNKNOWN ? 0 : amount;
}

static bool lasts_too_long(uint64_t amount, uint32_t per_s) {
    return per_s != 0 && amount / per_s > PLACESIM_WORK_MOST_MS / PLACESIM_WHOLE;
}

static bool add_all(const placesim_plan *plan, moving_sums *sums) {
    const placesim_moving *moving = plan->moving;
    for (uint32_t job = 0; job < plan->job_count; job++) {
        const demand *truth = &plan->jobs[job].truth;
        uint32_t set = moving->inputs[job].set;
        if (set > moving->set_count) return false;
        sums->operations += known(truth->disk_operations);
        sums->disk_kib += known(truth->disk_kib);
        sums->link_kib += known(truth->network_kib);
        if (set != 0) sums->link_kib += moving->set_kib[set - 1u];
    }
    return true;
}

bool placesim_moving_holds(const placesim_plan *plan) {
    moving_sums sums = {0, 0, 0};
    if (plan->moving == NULL) return true;
    if (plan->moving->set_count > PLACESIM_SETS || !add_all(plan, &sums)) return false;
    for (uint32_t index = 0; index < plan->machine_count; index++) {
        const placesim_pace *pace = &plan->moving->paces[index];
        if (lasts_too_long(sums.operations, pace->disk_operations_per_s)) return false;
        if (lasts_too_long(sums.disk_kib, pace->disk_kib_per_s)) return false;
        if (lasts_too_long(sums.link_kib, pace->link_kib_per_s)) return false;
    }
    return true;
}
