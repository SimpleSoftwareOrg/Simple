#include <string.h>

#include "lib/rt/evrehearse/src/evrehearse_internal.h"

enum { RUN_ALIGN = 8, RUN_SLOTS = 5, RUN_IMPORT_BYTES = 4, RUN_IMPORT_STATE_AT = 2, RUN_IMPORT_ENDED = 2 };

static uint32_t run_slot(uint32_t group_bytes) {
    return (group_bytes + RAWFILE_COMMIT_BYTES + RUN_ALIGN - 1u) / RUN_ALIGN * RUN_ALIGN;
}

size_t evrehearse_memory_bytes(uint32_t group_bytes) {
    if (group_bytes < RAWFILE_MIN_GROUP_BYTES || group_bytes > RAWFILE_MAX_GROUP_BYTES) return 0;
    return (size_t)RUN_SLOTS * run_slot(group_bytes);
}

unsigned char *evrehearse_tried(const evrehearse *run) {
    return run->config.memory + run->slot_bytes;
}

unsigned char *evrehearse_made(const evrehearse *run) {
    return evrehearse_tried(run) + run->slot_bytes;
}

unsigned char *evrehearse_stored(const evrehearse *run) {
    return evrehearse_made(run) + run->slot_bytes;
}

unsigned char *evrehearse_talked(const evrehearse *run) {
    return evrehearse_stored(run) + run->slot_bytes;
}

evrehearse_rc evrehearse_stop(evrehearse *run, evrehearse_rc result, const rawfile_record *record) {
    run->report.stopped_at = (evrehearse_place){.seq = record->head.seq, .offset = record->offset, .system = record->system,
                                                .kind = record->head.kind, .version = ev_head_version(&record->head)};
    run->report.result = result;
    return result;
}

static evrehearse_rc run_take(evrehearse *run, const rawfile_record *record) {
    uint16_t system = run->step.place.system;
    evdry *dry = run->config.systems[system];
    evrehearse_row *row = evrehearse_at(run, system, record->head.kind);
    if (row == NULL) return evrehearse_stop(run, EVREHEARSE_KIND, record);
    run->report.dry = evrehearse_is_fresh(run, record) ? evdry_skip(dry, record) : evdry_take(dry, record);
    if (run->report.dry != EVDRY_OK) return evrehearse_stop(run, EVREHEARSE_TAKE, record);
    evrehearse_wait(run, record);
    row->stored++;
    return EVREHEARSE_DONE;
}

static evrehearse_rc run_keep(evrehearse *run, const rawfile_record *record) {
    if (record->bytes == NULL || record->size > run->slot_bytes - run->step.stored_bytes) return evrehearse_stop(run, EVREHEARSE_CORRUPT, record);
    memcpy(evrehearse_stored(run) + run->step.stored_bytes, record->bytes, record->size);
    run->step.stored_bytes += record->size;
    if (record->type == RAWFILE_EVENT && record->head.kind == EV_KIND_STEP_REFUSED) run->stored_refused = true;
    if (run->asker != 0 && !evrehearse_is_fresh(run, record)) run->report.unjudged++;
    return run_take(run, record);
}

static bool run_goes_on(const evrehearse *run, const rawfile_record *record) {
    if (!run->in_step || record->group != run->group) return false;
    return record->type == RAWFILE_EVENT && record->head.cause != 0 && record->system == run->step.place.system + 1u;
}

static void run_begin(evrehearse *run, const rawfile_record *record) {
    run->step = (evrehearse_step){.stored = evrehearse_stored(run), .made = evrehearse_made(run), .talk = evrehearse_talked(run)};
    run->step.place = (evrehearse_place){.seq = record->head.seq, .offset = record->offset, .system = (record->system - 1u) & UINT16_MAX,
                                         .kind = record->head.kind, .version = ev_head_version(&record->head)};
    run->group = record->group;
    run->in_step = true;
    run->judged = true;
    run->waits = evrehearse_waits(run, run->step.place.system);
    run->asker = evrehearse_is_fresh(run, record) ? record->origin.system : 0;
    run->made_refused = false;
    run->stored_refused = false;
    run->tried_bytes = 0;
}

static evrehearse_rc run_new_step(evrehearse *run, const rawfile_record *record) {
    evrehearse_row *row;
    evrehearse_rc result = EVREHEARSE_DONE;
    if (record->type == RAWFILE_EVENT && record->head.cause != 0) return evrehearse_stop(run, EVREHEARSE_ORPHAN, record);
    run_begin(run, record);
    row = evrehearse_at(run, run->step.place.system, record->head.kind);
    if (row == NULL) return evrehearse_stop(run, EVREHEARSE_KIND, record);
    if (evrehearse_is_fresh(run, record)) {
        run->judged = false;
        run->report.counts.fresh++;
        row->counts.fresh++;
    } else if (run->config.old_version != 0 && run->step.place.version != run->config.old_version) {
        run->judged = false;
        run->report.counts.other_version++;
        row->counts.other_version++;
    }
    if (run->judged) result = evrehearse_try(run, record);
    return result == EVREHEARSE_DONE ? run_keep(run, record) : result;
}

static evrehearse_rc run_stream(evrehearse *run, const rawfile_record *record) {
    if (run_goes_on(run, record)) return run_keep(run, record);
    evrehearse_end_step(run);
    if (record->system == 0 || record->system > run->config.application->system_count) return evrehearse_stop(run, EVREHEARSE_SYSTEMS, record);
    if (!run->importing) return run_new_step(run, record);
    run->report.imported++;
    run->step.place.system = (record->system - 1u) & UINT16_MAX;
    return run_take(run, record);
}

static evrehearse_rc run_import(evrehearse *run, const rawfile_record *record) {
    if (record->body == NULL || record->body_bytes < RUN_IMPORT_BYTES) return evrehearse_stop(run, EVREHEARSE_CORRUPT, record);
    run->importing = record->body[RUN_IMPORT_STATE_AT] != RUN_IMPORT_ENDED;
    return EVREHEARSE_DONE;
}

bool evrehearse_visit(void *context, const rawfile_record *record) {
    evrehearse *run = context;
    run->report.records++;
    if (record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED) return run_stream(run, record) == EVREHEARSE_DONE;
    evrehearse_end_step(run);
    return record->type != RAWFILE_IMPORT || run_import(run, record) == EVREHEARSE_DONE;
}

static bool run_systems_hold(evrehearse *run) {
    uint32_t rows = 0;
    for (uint16_t system = 0; system < run->config.application->system_count; system++) {
        const evdry *dry = run->config.systems[system];
        const evplan *plan = evdry_plan(dry);
        if (plan == NULL || evdry_system(dry) != system || evdry_next_seq(dry) != 1) return false;
        if (evplan_step_bytes(plan, evdry_system(dry)) > run->config.group_bytes) return false;
        run->first_row[system] = rows;
        rows += evrehearse_row_count(&run->config.systems[system], 1);
    }
    return true;
}

static bool run_config_holds(const evrehearse_config *config) {
    if (evrehearse_memory_bytes(config->group_bytes) == 0 || config->application == NULL || config->systems == NULL) return false;
    if (config->guard == NULL || config->memory == NULL || config->rows == NULL) return false;
    return config->application->system_count != 0 && config->application->system_count <= EV_MAX_SYSTEMS;
}

static evrehearse_rc run_prepare(evrehearse *run) {
    const evrehearse_config *config = &run->config;
    size_t need = evrehearse_memory_bytes(config->group_bytes);
    if (!run_config_holds(config) || !run_systems_hold(run) || !evrehearse_kinds_hold(run)) return EVREHEARSE_ARG;
    if (config->memory_bytes < need) return EVREHEARSE_MEMORY;
    if (config->row_cap < evrehearse_row_count(config->systems, config->application->system_count)) return EVREHEARSE_MEMORY;
    memset(config->rows, 0, config->row_cap * sizeof *config->rows);
    memset(config->memory, 0, need);
    run->slot_bytes = run_slot(config->group_bytes);
    return EVREHEARSE_DONE;
}

static evrehearse_rc run_of_file(rawfile_rc result) {
    if (result == RAWFILE_MISSING) return EVREHEARSE_MISSING;
    if (result == RAWFILE_POISONED) return EVREHEARSE_POISONED;
    if (result == RAWFILE_CORRUPT) return EVREHEARSE_CORRUPT;
    return result == RAWFILE_ARG ? EVREHEARSE_ARG : EVREHEARSE_IO;
}

static evrehearse_rc run_walk(evrehearse *run) {
    rawfile_open_args args = {.files = run->config.files, .name = run->config.file_name, .guard = run->config.guard,
                              .group_max = run->config.group_bytes, .read_only = true, .buffer = run->config.memory,
                              .buffer_bytes = run->slot_bytes, .visit = evrehearse_visit, .context = run};
    rawfile_opened opened = {0};
    rawfile_rc result = rawfile_open(&run->file, &args, &opened);
    if (result == RAWFILE_REFUSED) return run->report.result;
    evrehearse_end_step(run);
    if (result != RAWFILE_OK) return run_of_file(result);
    run->report.torn_bytes = opened.torn_bytes;
    return run->importing ? EVREHEARSE_IMPORT : EVREHEARSE_DONE;
}

evrehearse_rc evrehearse_run(evrehearse *run, const evrehearse_config *config, evrehearse_report *report) {
    evrehearse_rc result;
    if (run == NULL || config == NULL || report == NULL) return EVREHEARSE_ARG;
    memset(run, 0, sizeof *run);
    run->config = *config;
    result = run_prepare(run);
    if (result != EVREHEARSE_DONE) run->config.rows = NULL;
    if (result == EVREHEARSE_DONE) result = run_walk(run);
    if (rawfile_is_open(&run->file)) rawfile_close(&run->file);
    run->report.result = result;
    *report = run->report;
    return result;
}
