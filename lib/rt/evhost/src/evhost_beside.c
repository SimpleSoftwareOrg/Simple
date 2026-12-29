#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/src/evhost_internal.h"

typedef struct place_span {
    const void *start;
    uint64_t bytes;
} place_span;

static bool spans_meet(place_span left, place_span right) {
    uintptr_t first = (uintptr_t)left.start;
    uintptr_t second = (uintptr_t)right.start;
    if (left.start == NULL || right.start == NULL) return false;
    return first < second + right.bytes && second < first + left.bytes;
}

static place_span heads_of(const evhost_config *config) {
    return (place_span){config->head_rows, (uint64_t)config->head_cap * sizeof *config->head_rows};
}

static place_span memory_of(const evhost_config *config) {
    return (place_span){config->memory.bytes, config->memory.size};
}

static place_span state_of(const evplan_instance *instance) {
    return (place_span){instance->state, instance->module->state_bytes};
}

static bool memory_apart(const evhost_config *left, const evhost_config *right) {
    if (spans_meet(memory_of(left), memory_of(right)) || spans_meet(heads_of(left), heads_of(right))) return false;
    return !evplan_tables_meet(&left->tables, &right->tables);
}

static bool meets_a_state(const evplan *plan, place_span wanted) {
    for (uint16_t system = 0; system < evplan_system_count(plan); system++) {
        uint16_t count = evplan_instance_count(plan, system);
        for (uint16_t number = 0; number < count; number++) {
            if (spans_meet(state_of(evplan_instance_at(plan, system, number)), wanted)) return true;
        }
    }
    return false;
}

static bool states_apart(const evplan *serving, const evplan *fresh) {
    for (uint16_t system = 0; system < evplan_system_count(fresh); system++) {
        uint16_t count = evplan_instance_count(fresh, system);
        for (uint16_t number = 0; number < count; number++) {
            if (meets_a_state(serving, state_of(evplan_instance_at(fresh, system, number)))) return false;
        }
    }
    return true;
}

static evhost_rc open_checks(const evhost *serving, const evhost_config *config) {
    evhost_rc result;
    if (serving == NULL || config == NULL || config->resume != NULL) return EVHOST_ARG;
    if (!serving->open) return EVHOST_NOT_OPEN;
    result = evhost_config_check(config);
    if (result != EVHOST_OK) return result;
    return evhost_same_file(&serving->config, config) && memory_apart(&serving->config, config) ? EVHOST_OK : EVHOST_ARG;
}

static evhost_rc open_plan(evhost_beside *beside) {
    evhost *folding = &beside->folding;
    evplan_args args = {.application = folding->config.application, .mode = EVWIRE_STRICT, .tables = folding->config.tables};
    evplan_rc built = evplan_build_beside(&folding->plan, &args, &beside->report.wiring);
    if (built != EVPLAN_OK) return built == EVPLAN_MEMORY ? EVHOST_MEMORY : EVHOST_WIRING;
    if (!evhost_waits_hold(folding)) return EVHOST_ARG;
    if (!states_apart(&beside->serving->plan, &folding->plan)) return EVHOST_STATES;
    for (uint16_t system = 0; system < evplan_system_count(&folding->plan); system++) evplan_clear_states(&folding->plan, system);
    return evhost_layout(folding) ? EVHOST_OK : EVHOST_MEMORY;
}

static evhost_rc open_file(evhost_beside *beside) {
    evhost *folding = &beside->folding;
    const evhost_config *config = &folding->config;
    rawfile_open_args args = {.files = config->files, .random = config->random, .name = config->file_name, .guard = config->guard,
                              .group_max = config->group_bytes, .read_only = true, .buffer = folding->area,
                              .buffer_bytes = folding->area_cap, .visit = evhost_walk_visit};
    rawfile_rc result = rawfile_reader_open(&beside->reader, &folding->file, &args);
    beside->report.file = result;
    if (result != RAWFILE_OK) return evhost_file_failure(result);
    if (folding->file.value != beside->serving->file.value) return EVHOST_PLACE;
    return evhost_limits(folding);
}

evhost_rc evhost_beside_open(evhost_beside *beside, const evhost *serving, const evhost_config *config) {
    evhost_rc result;
    if (beside == NULL) return EVHOST_ARG;
    memset(beside, 0, sizeof *beside);
    beside->report.system = EVHOST_NONE;
    result = open_checks(serving, config);
    if (result == EVHOST_OK) {
        beside->serving = serving;
        beside->folding.config = *config;
        result = open_plan(beside);
    }
    if (result == EVHOST_OK) result = open_file(beside);
    beside->open = result == EVHOST_OK;
    beside->report.result = result;
    if (result != EVHOST_OK) rawfile_close(&beside->folding.file);
    return result;
}

static uint64_t cost_since(const evhost_beside *beside, const evhost_behind *from) {
    uint64_t bytes = beside->reader.start - from->bytes;
    uint64_t records = beside->reader.opened.records - from->records;
    return records * EVHOST_FOLD_RECORD_COST + bytes * EVHOST_FOLD_BYTE_COST;
}

static evhost_rc fold_group(evhost_beside *beside, uint64_t end) {
    evhost_walk walk = {.host = &beside->folding, .report = &beside->report, .result = EVHOST_OK, .counting = false};
    bool found = false;
    rawfile_rc result;
    beside->reader.args.context = &walk;
    result = rawfile_reader_next(&beside->reader, end, &found);
    beside->reader.args.context = NULL;
    beside->report.file = result;
    if (result == RAWFILE_REFUSED) return walk.result;
    if (result != RAWFILE_OK) return evhost_file_failure(result);
    return found ? EVHOST_OK : EVHOST_CORRUPT;
}

static evhost_rc fold_turn(evhost_beside *beside, uint64_t cost, uint64_t end) {
    evhost_behind from = {.bytes = beside->reader.start, .records = beside->reader.opened.records};
    evhost_rc result = EVHOST_OK;
    while (result == EVHOST_OK && beside->reader.start < end && cost_since(beside, &from) < cost) result = fold_group(beside, end);
    if (result != EVHOST_OK && beside->report.file != RAWFILE_IO) evhost_beside_close(beside);
    beside->report.result = result;
    evhost_report_skipped(&beside->folding, &beside->report);
    return result;
}

evhost_rc evhost_beside_turn(evhost_beside *beside, uint64_t cost, evhost_behind *behind) {
    evhost_behind local = {.bytes = 0};
    evhost_behind from;
    evhost_rc result;
    uint64_t end;
    if (behind != NULL) *behind = local;
    if (beside == NULL) return EVHOST_ARG;
    if (!beside->open || !beside->serving->open) return EVHOST_NOT_OPEN;
    end = rawfile_synced_end(&beside->serving->file);
    from = (evhost_behind){.bytes = beside->reader.start, .records = beside->reader.opened.records};
    result = fold_turn(beside, cost, end);
    local.bytes = end > beside->reader.start ? end - beside->reader.start : 0;
    local.groups = beside->reader.opened.groups;
    local.records = beside->reader.opened.records;
    local.cost = cost_since(beside, &from);
    if (behind != NULL) *behind = local;
    return result;
}

void evhost_beside_close(evhost_beside *beside) {
    if (beside == NULL) return;
    rawfile_close(&beside->folding.file);
    beside->open = false;
}
