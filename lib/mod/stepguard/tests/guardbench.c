#include "lib/mod/stepguard/tests/guardbench.h"

#include <stddef.h>
#include <string.h>

enum { AREA_BYTES = 4096, JOURNAL_BYTES = 262144, INPUTS = GUARDBENCH_ASKS + 1 };

static const int64_t begin_us = 1767225600000000;

guardbench_seen guardbench_told;
evtest_kit guardbench_kit;
int64_t guardbench_now_us;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char scratch[sizeof(stepguard_counts)];
static stepguard_state state;
static stepguard_state initial;
static uint32_t now_s;
static uint64_t starts;

static const ev_entry *const entries[] = {
    &stepguard_many_entry, &stepguard_quiet_entry, &clock_tick_entry, &clock_wake_entry,
    &guardbench_ask_entries[0], &guardbench_ask_entries[1], &guardbench_ask_entries[2], &guardbench_ask_entries[3],
    &guardbench_ask_entries[4], &guardbench_ask_entries[5], &guardbench_ask_entries[6], &guardbench_ask_entries[7],
    &guardbench_ask_entries[8], &guardbench_ask_entries[9],
};
static const ev_catalog *const libraries[] = {&stepguard_library, &clock_library};
static const ev_catalog catalog = {.name = "demo.till", .scope = 1, .entries = entries,
                                   .entry_count = sizeof entries / sizeof entries[0], .libraries = libraries, .library_count = 2};
static const ev_instance instances[] = {
    {.module = &stepguard_module, .state = &state, .initial = &initial, .state_bytes = sizeof state},
    {.module = &guardbench_refuser_module},
};
static const ev_subsystem subsystem = {.name = "till", .catalog = &catalog, .instances = instances, .instance_count = 2};

static evtest_need look_need(const evtest *bench, void *context, bool time_known) {
    (void)bench;
    (void)context;
    (void)time_known;
    return (evtest_need){.seconds = STEPGUARD_LOOK_S, .data_time = false};
}

static const evtest_need_config need_config = {.need = look_need, .wake_selector = "stepguard.counts",
                                               .wake_offset = offsetof(stepguard_counts, wake_s),
                                               .tick_kind = GUARDBENCH_TICK, .wake_kind = GUARDBENCH_WAKE};

static void fill_inputs(ev_kind_ref *inputs) {
    inputs[0] = (ev_kind_ref){GUARDBENCH_TICK, &clock_tick_entry};
    for (uint16_t ask = 0; ask < GUARDBENCH_ASKS; ask++) {
        inputs[ask + 1u] = (ev_kind_ref){GUARDBENCH_ASK, &guardbench_ask_entries[ask]};
        inputs[ask + 1u].kind += ask;
    }
}

bool guardbench_open(uint32_t limit) {
    static ev_kind_ref inputs[INPUTS];
    const evtest_config config = {.system_name = "demo", .subsystem = &subsystem, .module = "stepguard.watch", .area = area,
                                  .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                                  .system_number = GUARDBENCH_SYSTEM};
    const evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                                     .input_count = INPUTS, .need = &need_config};
    fill_inputs(inputs);
    initial = (stepguard_state){.rule = {.limit = limit}};
    guardbench_told = (guardbench_seen){0};
    guardbench_now_us = begin_us;
    now_s = 0;
    starts = 0;
    guardbench_refuse_ticks(false);
    return evtest_kit_open(&guardbench_kit, &config, &extra, NULL) == EVTEST_OK;
}

static void note_outputs(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; evtest_output(&guardbench_kit.bench, index, &head, &payload); index++) {
        if (head.kind == GUARDBENCH_MANY) {
            guardbench_told.many++;
            memcpy(&guardbench_told.last_many, payload, sizeof guardbench_told.last_many);
        }
        if (head.kind == GUARDBENCH_QUIET) {
            guardbench_told.quiet++;
            memcpy(&guardbench_told.last_quiet, payload, sizeof guardbench_told.last_quiet);
        }
    }
}

bool guardbench_start(void) {
    starts++;
    if (evtest_kit_start(&guardbench_kit, starts, guardbench_now_us) != EVTEST_OK) return false;
    note_outputs();
    return true;
}

bool guardbench_begin(void) {
    return guardbench_open(STEPGUARD_LIMIT) && guardbench_start();
}

static evtest_rc step_tick(uint32_t missed) {
    clock_tick tick = {.missed = missed};
    evtest_event event = {.kind = GUARDBENCH_TICK, .len = sizeof tick, .payload = &tick};
    now_s += missed + 1u;
    tick.at_s = now_s;
    guardbench_now_us += (1 + (int64_t)missed) * GUARDBENCH_SECOND_US;
    event.time_us = guardbench_now_us;
    return evtest_kit_step(&guardbench_kit, &event);
}

bool guardbench_tick(uint32_t missed) {
    if (step_tick(missed) != EVTEST_OK) return false;
    note_outputs();
    return true;
}

bool guardbench_minutes(uint32_t count) {
    for (uint32_t minute = 0; minute < count; minute++) {
        if (!guardbench_tick(STEPGUARD_LOOK_S - 1)) return false;
    }
    return true;
}

bool guardbench_seconds(uint32_t count) {
    for (uint32_t second = 0; second < count; second++) {
        if (!guardbench_tick(0)) return false;
    }
    return true;
}

bool guardbench_refuse(uint16_t ask, guardbench_act act) {
    const guardbench_ask payload = {.act = act};
    evtest_event event = {.kind = GUARDBENCH_ASK, .len = sizeof payload, .payload = &payload, .time_us = guardbench_now_us};
    event.kind += ask;
    return evtest_kit_step(&guardbench_kit, &event) == EVTEST_REFUSED;
}

bool guardbench_refuse_often(uint16_t ask, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (!guardbench_refuse(ask, GUARDBENCH_UNDECLARED)) return false;
    }
    return true;
}

bool guardbench_refuse_tick(uint32_t missed) {
    evtest_rc result;
    guardbench_refuse_ticks(true);
    result = step_tick(missed);
    guardbench_refuse_ticks(false);
    return result == EVTEST_REFUSED;
}

evtest_rc guardbench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    const evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = guardbench_now_us, .stored = true};
    return evtest_kit_fold(&guardbench_kit, &event);
}

const stepguard_counts *guardbench_counts(void) {
    return &state.counts;
}

const stepguard_row *guardbench_row(uint16_t ask) {
    static const stepguard_row none = {0};
    for (uint32_t index = 0; index < STEPGUARD_KINDS; index++) {
        const stepguard_row *row = &state.counts.rows[index];
        if (row->total != 0 && row->kind == GUARDBENCH_ASK + ask) return row;
    }
    return &none;
}

uint32_t guardbench_recent(uint16_t ask) {
    const stepguard_row *row = guardbench_row(ask);
    uint32_t recent = 0;
    for (uint32_t index = 0; index < STEPGUARD_KINDS; index++) {
        if (row != &state.counts.rows[index]) continue;
        recent = state.counts.fresh.by_row[index];
        for (uint32_t slot = 0; slot < STEPGUARD_SLOTS; slot++) recent += state.counts.slots[slot].by_row[index];
    }
    return recent;
}
