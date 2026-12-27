#include <stddef.h>
#include <string.h>

#include "lib/mod/relbook/tests/relbook_bench.h"

enum { AREA_BYTES = 131072, JOURNAL_BYTES = 4194304, STEP_BYTES = 65536, SECOND_MICROS = 1000000 };

const int64_t relbook_bench_t0 = 1798106400000000;

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char bench_scratch[sizeof(relbook_book) + sizeof(relplan) + sizeof(reldecl) + 64];
static relbook_state bench_state;
static relbook_state bench_initial;
static relbook_book bench_copy;
static evtest_kit kit;
static int64_t now_us;
static uint64_t starts;

static const core_str_t figure_names[] = {{"order.refused", 13}, {"order.silent", 12}};
static const core_str_t property_names[] = {{"plan", 4}, {"country", 7}};

static const ev_entry *const bench_entries[] = {
    &release_ordered_entry,    &release_person_found_entry, &release_copy_ready_entry, &release_moved_entry,
    &release_yes_wanted_entry, &release_agreed_entry,       &release_stop_asked_entry, &release_differed_entry,
    &release_stopped_entry,    &release_ended_entry,        &release_frozen_entry,     &release_figures_wanted_entry,
    &release_figures_entry,    &release_found_live_entry,   &clock_tick_entry,         &clock_wake_entry};
static const ev_catalog *const bench_libraries[] = {&release_library, &clock_library};
static const ev_catalog bench_catalog = {.name = "bench.work", .scope = 1, .entries = bench_entries,
                                         .entry_count = sizeof bench_entries / sizeof bench_entries[0],
                                         .libraries = bench_libraries, .library_count = 2};
static const ev_instance bench_instances[] = {
    {.module = &relbook_module, .state = &bench_state, .initial = &bench_initial, .state_bytes = sizeof bench_state},
};
static const ev_subsystem bench_subsystem = {
    .name = "work", .catalog = &bench_catalog, .instances = bench_instances, .instance_count = 1};
static const ev_kind_ref bench_inputs[] = {
    {.kind = RELBOOK_BENCH_ORDERED, .entry = &release_ordered_entry},
    {.kind = RELBOOK_BENCH_PERSON_FOUND, .entry = &release_person_found_entry},
    {.kind = RELBOOK_BENCH_COPY_READY, .entry = &release_copy_ready_entry},
    {.kind = RELBOOK_BENCH_AGREED, .entry = &release_agreed_entry},
    {.kind = RELBOOK_BENCH_STOP_ASKED, .entry = &release_stop_asked_entry},
    {.kind = RELBOOK_BENCH_DIFFERED, .entry = &release_differed_entry},
    {.kind = RELBOOK_BENCH_STOPPED, .entry = &release_stopped_entry},
    {.kind = RELBOOK_BENCH_ENDED, .entry = &release_ended_entry},
    {.kind = RELBOOK_BENCH_FROZEN, .entry = &release_frozen_entry},
    {.kind = RELBOOK_BENCH_FIGURES, .entry = &release_figures_entry},
    {.kind = RELBOOK_BENCH_FOUND_LIVE, .entry = &release_found_live_entry},
    {.kind = RELBOOK_BENCH_TICK, .entry = &clock_tick_entry},
};

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const relbook_book *book = evtest_state(bench, "relbook.book", NULL);
    const int64_t *time_us = context;
    evtest_need judged = {.seconds = 0, .data_time = false};
    clockwake_need need;
    if (book == NULL) return judged;
    need = relbook_need(book, time_known ? *time_us : INT64_MIN);
    judged.seconds = need.seconds;
    judged.data_time = need.data_time;
    return judged;
}

static const evtest_need_config bench_need_config = {
    .need = bench_need, .context = &now_us, .wake_selector = "relbook.clock",
    .wake_offset = offsetof(relbook_clock, wake_s), .tick_kind = RELBOOK_BENCH_TICK, .wake_kind = RELBOOK_BENCH_WAKE};

bool relbook_bench_open(void) {
    evtest_config config = {.system_name = "bench", .subsystem = &bench_subsystem, .module = "relbook.keep",
                            .area = bench_area, .area_bytes = sizeof bench_area, .scratch = bench_scratch,
                            .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .step_bytes = STEP_BYTES,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0],
                               .need = &bench_need_config};
    memset(&bench_state, 0, sizeof bench_state);
    memset(&bench_initial, 0, sizeof bench_initial);
    bench_initial.table.figures = (relplan_names){figure_names, 2};
    bench_initial.table.properties = (relplan_names){property_names, 2};
    now_us = relbook_bench_t0;
    starts = 1;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK && evtest_kit_start(&kit, starts, now_us) == EVTEST_OK;
}

evtest_kit *relbook_bench_kit(void) {
    return &kit;
}

const relbook_book *relbook_bench_book(void) {
    return &bench_state.book;
}

uint32_t relbook_bench_wake_s(void) {
    return bench_state.clock.wake_s;
}

int64_t relbook_bench_now(void) {
    return now_us;
}

void relbook_bench_pass(uint32_t seconds) {
    now_us += (int64_t)seconds * SECOND_MICROS;
}

void relbook_bench_set_time(int64_t time_us) {
    now_us = time_us;
}

static bool is_settled(void) {
    for (uint32_t place = 0; place < bench_state.book.count; place++) {
        relbook_next next = relbook_next_of(&bench_state.book, place, now_us, false);
        if (next.what != RELBOOK_REST && next.what != RELBOOK_WAIT) return false;
    }
    return true;
}

bool relbook_bench_step(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = now_us};
    return evtest_kit_step(&kit, &event) == EVTEST_OK && is_settled();
}

bool relbook_bench_fold(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = now_us};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool relbook_bench_refolds(void) {
    bench_copy = bench_state.book;
    return evtest_kit_refold(&kit) == EVTEST_OK && memcmp(&bench_copy, &bench_state.book, sizeof bench_copy) == 0;
}

bool relbook_bench_restart(void) {
    starts++;
    return relbook_bench_refolds() && evtest_kit_start(&kit, starts, now_us) == EVTEST_OK && is_settled();
}

uint32_t relbook_bench_count(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        ev_head head;
        if (evtest_output(&kit.bench, index, &head, NULL) && head.kind == kind) found++;
    }
    return found;
}

bool relbook_bench_last(uint16_t kind, void *event, uint32_t length) {
    bool found = false;
    memset(event, 0, length);
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        const unsigned char *payload = NULL;
        ev_head head;
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != kind || head.len != length) continue;
        memcpy(event, payload, length);
        found = true;
    }
    return found;
}
