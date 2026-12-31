#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evdry/src/evdry_internal.h"

static uintptr_t ptr_address(const void *pointer) {
    uintptr_t address = 0;
    memcpy(&address, &pointer, sizeof address);
    return address;
}

static void *shift_mutable(const evdry *dry, void *pointer, unsigned char *trial_base) {
    uintptr_t address = ptr_address(pointer);
    uintptr_t base = ptr_address(dry->twin.true_base);
    if (pointer == NULL || address < base || address - base >= dry->twin.view_bytes) return pointer;
    return trial_base + (address - base);
}

static const void *shift_const(const evdry *dry, const void *pointer, unsigned char *trial_base) {
    uintptr_t address = ptr_address(pointer);
    uintptr_t base = ptr_address(dry->twin.true_base);
    if (pointer == NULL || address < base || address - base >= dry->twin.view_bytes) return pointer;
    return trial_base + (address - base);
}

static void rebase_instance(const evdry *dry, const evplan_instance *src, evplan_instance *dst,
                            unsigned char *trial_base) {
    dst->state = shift_mutable(dry, src->state, trial_base);
    for (uint32_t index = 0; index < src->view.read_count; index++) {
        dst->reads[index].state = shift_const(dry, src->reads[index].state, trial_base);
    }
}

void evdry_rebase_trial(evdry *dry, void *trial_base) {
    uint16_t count = evplan_instance_count(&dry->true_plan, dry->system_index);
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *src = evplan_instance_at(&dry->true_plan, dry->system_index, number);
        evplan_instance *dst = evplan_instance_at(&dry->trial_plan, dry->system_index, number);
        if (src != NULL && dst != NULL) rebase_instance(dry, src, dst, trial_base);
    }
    dry->trial_base = trial_base;
}

void evdry_reset_trial_plan(evdry *dry) {
    uint16_t count = evplan_instance_count(&dry->true_plan, dry->system_index);
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *src = evplan_instance_at(&dry->true_plan, dry->system_index, number);
        evplan_instance *dst = evplan_instance_at(&dry->trial_plan, dry->system_index, number);
        if (src == NULL || dst == NULL) continue;
        dst->state = src->state;
        for (uint32_t index = 0; index < src->view.read_count; index++) {
            dst->reads[index].state = src->reads[index].state;
        }
    }
}

static evdry_rc map_step_rc(evstep_rc step) {
    if (step == EVSTEP_DONE) return EVDRY_OK;
    if (step == EVSTEP_REFUSED) return EVDRY_REFUSED;
    if (step == EVSTEP_NO_ROOM) return EVDRY_NO_ROOM;
    if (step == EVSTEP_NOT_INPUT) return EVDRY_NOT_INPUT;
    if (step == EVSTEP_INVALID) return EVDRY_INVALID;
    return EVDRY_ARG;
}

static evdry_rc forget_trial(evdry *dry, evdry_rc step_result) {
    if (!dry->twin.ops->forget(dry->twin.context)) {
        dry->spoiled = true;
        return EVDRY_TWIN;
    }
    return step_result;
}

static bool try_args_ok(const evdry *dry, const evstep_input *input, const evstep_area *area,
                        const evstep_result *result) {
    if (dry == NULL || !dry->open) return false;
    return input != NULL && area != NULL && result != NULL;
}

evdry_rc evdry_try(evdry *dry, const evstep_input *input, evstep_area *area, evstep_result *result) {
    evstep_engine engine;
    void *trial_base;
    evstep_rc step;
    if (!try_args_ok(dry, input, area, result)) return EVDRY_ARG;
    if (dry->spoiled) return EVDRY_SPOILED;
    if (input->system != dry->system_index) return EVDRY_SYSTEM;
    trial_base = dry->twin.ops->begin(dry->twin.context);
    if (trial_base == NULL) return EVDRY_TWIN;
    if (!evdry_aligned(trial_base)) return forget_trial(dry, EVDRY_TWIN);
    if (trial_base != dry->trial_base) evdry_rebase_trial(dry, trial_base);
    engine = (evstep_engine){.plan = &dry->trial_plan, .scratch = dry->scratch, .scratch_bytes = dry->scratch_bytes,
                             .check_states = dry->check_states, .blobs = dry->blobs, .blob_context = dry->blob_context,
                             .pages = dry->pages, .page_count = dry->page_count, .near = NULL};
    step = evstep_run(&engine, input, area, result);
    return forget_trial(dry, map_step_rc(step));
}
