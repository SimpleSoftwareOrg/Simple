#include "systems/factory_work/run/steps/steps.h"

static uint64_t steps_low(void) {
    return ((uint64_t)1 << STEPS_SHIFT) - 1u;
}

uint64_t steps_id(uint64_t run_id, uint8_t field) {
    if (run_id == 0u || run_id > steps_low()) return 0;
    if (field == 0u || field > STEPS_FIELD_MAX) return 0;
    return ((uint64_t)1 << STEPS_MARK_SHIFT) | ((uint64_t)field << STEPS_SHIFT) | run_id;
}

uint8_t steps_field(uint64_t step) {
    if ((step >> STEPS_MARK_SHIFT) != 1u || (step & steps_low()) == 0u) return 0;
    return (step >> STEPS_SHIFT) & STEPS_FIELD_MAX;
}

uint64_t steps_run(uint64_t step) {
    return steps_field(step) != 0u ? (step & steps_low()) : 0u;
}

bool steps_is(uint64_t step, uint8_t first, uint8_t last) {
    uint8_t field = steps_field(step);
    return field != 0u && field >= first && field <= last;
}
