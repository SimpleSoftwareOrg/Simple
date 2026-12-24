#include <string.h>

#include "systems/desk/work/run_rules/run_rules.h"

static bool run_page_hash_set(const uint8_t *hash) {
    uint8_t seen = 0;
    for (uint32_t idx = 0; idx < WORK_HASH_BYTES; idx++) {
        seen |= hash[idx];
    }
    return seen != 0u;
}

static bool run_page_screen_known(const work_page_plan_loaded *plan, uint8_t screen) {
    return screen < plan->screen_count && plan->screen_controls[screen] > 0u;
}

bool run_page_header_ok(const work_page_plan_loaded *plan, uint32_t tail_bytes) {
    return plan->step_count > 0u && plan->step_count <= WORK_PAGE_STEPS_MAX && plan->screen_count <= WORK_PAGE_SCREENS_MAX &&
           tail_bytes == (uint32_t)plan->step_count * WORK_PAGE_STEP_BYTES && run_page_hash_set(plan->plan_hash) && run_page_hash_set(plan->site_hash);
}

bool run_page_plan_ok(const work_page_plan_loaded *plan, ev_bytes tail) {
    if (!run_page_header_ok(plan, tail.len)) {
        return false;
    }
    for (uint32_t idx = 0; idx < plan->step_count; idx++) {
        work_page_step step;
        memcpy(&step, tail.bytes + idx * WORK_PAGE_STEP_BYTES, sizeof step);
        if (!run_page_screen_known(plan, step.screen) || step.control >= WORK_PAGE_CONTROLS_MAX) {
            return false;
        }
    }
    return true;
}
