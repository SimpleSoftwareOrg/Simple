#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evdry/src/evdry_internal.h"

static bool table_slot_ok(const void *pointer, uint32_t cap, uint32_t need) {
    if (cap < need) return false;
    return need == 0 || (pointer != NULL && evdry_aligned(pointer));
}

static bool tables_hold(const evplan_tables *tables, const evdry_need_bytes *need) {
    if (!table_slot_ok(tables->kinds, tables->kind_cap, need->kinds)) return false;
    if (!table_slot_ok(tables->refs, tables->ref_cap, need->refs)) return false;
    return table_slot_ok(tables->instances, tables->instance_cap, need->instances);
}

static bool optional_buf_ok(const void *pointer, size_t bytes) {
    if (bytes == 0) return true;
    return pointer != NULL && evdry_aligned(pointer);
}

static bool twin_holds(const evdry_config *config) {
    if (config->twin.true_base == NULL || !evdry_aligned(config->twin.true_base)) return false;
    return config->twin.ops != NULL && config->twin.ops->begin != NULL && config->twin.ops->forget != NULL;
}

static bool config_args_hold(const evdry *dry, const evdry_config *config) {
    if (dry == NULL || config == NULL || config->system == NULL) return false;
    if (!evdry_place_holds(config->system, config->application, config->system_index)) return false;
    if (!twin_holds(config)) return false;
    if (!optional_buf_ok(config->table_mem, config->table_bytes)) return false;
    return optional_buf_ok(config->scratch, config->scratch_bytes);
}

static evdry_rc check_buffers(const evdry_config *config, const evdry_need_bytes *need, evdry_report *report) {
    if (config->table_bytes < need->table_bytes) return evdry_fail(report, EVDRY_MEMORY);
    if (config->twin.view_bytes < need->state_bytes) return evdry_fail(report, EVDRY_MEMORY);
    if (!tables_hold(&config->true_tables, need) || !tables_hold(&config->trial_tables, need)) {
        return evdry_fail(report, EVDRY_MEMORY);
    }
    return EVDRY_OK;
}

static evdry_rc run_graft(evdry *dry, const evdry_config *config, const evdry_need_bytes *need, evdry_report *report) {
    evgraft_args gargs = {.foreign = config->system, .apps = config->apps, .app_count = config->app_count,
                          .table_mem = config->table_mem, .table_bytes = need->graft_table_bytes,
                          .state_mem = config->twin.true_base, .state_bytes = need->state_bytes};
    evgraft_rc result = evgraft_graft(&dry->grafted, &gargs, report == NULL ? NULL : &report->graft);
    return result == EVGRAFT_OK ? EVDRY_OK : evdry_fail(report, EVDRY_GRAFT);
}

static evdry_rc build_plans(evdry *dry, const evdry_config *config, evdry_report *report) {
    evplan_args true_args = {.application = &dry->application, .mode = EVWIRE_STRICT, .tables = config->true_tables};
    evplan_args trial_args = {.application = &dry->application, .mode = EVWIRE_STRICT, .tables = config->trial_tables};
    evplan_rc result = evplan_build(&dry->true_plan, &true_args, report == NULL ? NULL : &report->wiring);
    if (result == EVPLAN_OK) {
        result = evplan_build(&dry->trial_plan, &trial_args, report == NULL ? NULL : &report->wiring);
    }
    if (result == EVPLAN_OK) return EVDRY_OK;
    if (report != NULL) report->plan = result;
    return evdry_fail(report, EVDRY_PLAN);
}

static void init_fields(evdry *dry, const evdry_config *config) {
    dry->trial_base = NULL;
    dry->scratch = config->scratch;
    dry->scratch_bytes = config->scratch_bytes;
    dry->blobs = config->blobs;
    dry->blob_context = config->blob_context;
    dry->pages = config->pages;
    dry->page_count = config->page_count;
    dry->next_seq = 1;
    dry->check_states = config->check_states;
    dry->open = true;
    dry->spoiled = false;
}

static void zero_tail(const evdry_config *config, const evdry_need_bytes *need) {
    if (config->twin.view_bytes > need->state_bytes) {
        memset((unsigned char *)config->twin.true_base + need->state_bytes, 0,
               config->twin.view_bytes - need->state_bytes);
    }
}

static evdry_rc build_alone(evdry *dry, const evdry_config *config, const evdry_need_bytes *need, evdry_report *report) {
    evdry_standin_counts counts;
    evdry_standin_args sargs = {.counts = &counts, .bytes = config->table_bytes - need->graft_table_bytes};
    evdry_rc result;
    if (sargs.bytes > 0) sargs.memory = (unsigned char *)config->table_mem + need->graft_table_bytes;
    if (!evdry_foreign_counts(config->system, config->system_index, &counts)) return evdry_fail(report, EVDRY_LIMIT);
    result = run_graft(dry, config, need, report);
    if (result == EVDRY_OK) result = evdry_build_standin(dry, &sargs, report);
    return result == EVDRY_OK ? build_plans(dry, config, report) : result;
}

static evdry_rc build_in_place(evdry *dry, const evdry_config *config, evdry_report *report) {
    evdry_rc result;
    dry->application = *config->application;
    result = build_plans(dry, config, report);
    if (result != EVDRY_OK) return result;
    memset(dry->twin.true_base, 0, dry->twin.view_bytes);
    evdry_place_states(dry, &dry->true_plan);
    evdry_place_states(dry, &dry->trial_plan);
    evplan_clear_states(&dry->true_plan, dry->system_index);
    return EVDRY_OK;
}

static evdry_rc open_commit(evdry *dry, const evdry_config *config, const evdry_need_bytes *need,
                            evdry_report *report) {
    evdry_rc result;
    memset(dry, 0, sizeof *dry);
    dry->system_index = config->system_index;
    dry->twin = config->twin;
    result = config->application != NULL ? build_in_place(dry, config, report) : build_alone(dry, config, need, report);
    if (result != EVDRY_OK) return result;
    zero_tail(config, need);
    init_fields(dry, config);
    return EVDRY_OK;
}

evdry_rc evdry_open(evdry *dry, const evdry_config *config, evdry_report *report) {
    evdry_need_args nargs;
    evdry_need_bytes need;
    evdry_rc result;
    evdry_report_clear(report);
    if (!config_args_hold(dry, config)) return evdry_fail(report, EVDRY_ARG);
    nargs = (evdry_need_args){.system = config->system, .apps = config->apps, .app_count = config->app_count,
                              .application = config->application, .system_index = config->system_index};
    result = evdry_need(&nargs, &need, report);
    if (result != EVDRY_OK) return result;
    result = check_buffers(config, &need, report);
    if (result != EVDRY_OK) return result;
    return open_commit(dry, config, &need, report);
}

evdry_rc evdry_clear(evdry *dry) {
    if (dry == NULL || !dry->open) return EVDRY_ARG;
    if (dry->spoiled) return EVDRY_SPOILED;
    memset(dry->twin.true_base, 0, dry->twin.view_bytes);
    evplan_clear_states(&dry->true_plan, dry->system_index);
    evdry_reset_trial_plan(dry);
    dry->trial_base = NULL;
    dry->next_seq = 1;
    return EVDRY_OK;
}

void evdry_close(evdry *dry) {
    if (dry == NULL) return;
    dry->open = false;
    dry->true_plan.built = false;
    dry->trial_plan.built = false;
}

uint64_t evdry_next_seq(const evdry *dry) {
    if (dry == NULL || !dry->open) return 0;
    return dry->next_seq;
}

uint16_t evdry_system(const evdry *dry) {
    if (dry == NULL || !dry->open) return EV_NO_KIND;
    return dry->system_index;
}

const evplan *evdry_plan(const evdry *dry) {
    if (dry == NULL || !dry->open) return NULL;
    return &dry->true_plan;
}

const void *evdry_state(const evdry *dry, uint16_t selector, uint32_t *bytes) {
    if (bytes != NULL) *bytes = 0;
    if (dry == NULL || !dry->open) return NULL;
    return evplan_state(&dry->true_plan, dry->system_index, selector, bytes);
}
