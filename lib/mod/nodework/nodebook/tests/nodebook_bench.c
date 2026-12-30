#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/nodework/nodebook/tests/nodebook_bench.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 1048576, STEP_BYTES = 65536, TIME_US = 777, REPORT_FIXED = sizeof(nodework_report),
       SEEN_BYTES = sizeof(nodework_seen) };

static evtest_kit kit;
static nodebook_state book;
static uint32_t waiting;
static uint64_t report_number;
static uint64_t starts;
static nodework_seen listed[NODEWORK_TRIES_MOST];
static uint8_t listed_count;
static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];

static void probe_look(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const nodebook_state *state = ev_view_state(view, 0, sizeof *state);
    (void)head;
    (void)payload;
    (void)out;
    waiting = 0;
    for (uint32_t index = 0; index < NODEBOOK_JOBS; index++) {
        if (nodebook_job_waits(state, &state->jobs[index])) waiting++;
    }
}

static const ev_entry *const probe_slots[] = {&nodework_look_entry};
static const ev_handler probe_handlers[] = {
    {.kind = EV_SCOPE_SLOT * EV_SCOPE_KINDS, .least = sizeof(nodework_look), .entry = &nodework_look_entry, .handle = probe_look},
};
static const ev_read probe_reads[] = {{.selector = "nodework.book", .bytes = sizeof(nodebook_state)}};
static const ev_module probe_module = {.name = "nodework.probe", .handlers = probe_handlers, .handler_count = 1,
                                       .reads = probe_reads, .read_count = 1, .slots = probe_slots, .slot_count = 1};

static const ev_entry *const entries[] = {
    &nodework_report_entry, &nodework_want_entry, &nodework_refused_entry, &nodework_beat_entry,
    &nodework_job_wanted_entry, &nodework_node_changed_entry, &nodework_look_entry, &nodework_placed_entry,
    &nodework_ended_entry, &nodework_not_started_entry, &nodework_job_dropped_entry,
};
static const ev_catalog *const libraries[] = {&nodework_library};
static const ev_catalog catalog = {.name = "demo.farm", .scope = 1, .entries = entries,
                                   .entry_count = sizeof entries / sizeof entries[0], .libraries = libraries,
                                   .library_count = 1};
static const ev_instance instances[] = {
    {.module = &nodebook_module, .state = &book, .state_bytes = sizeof book},
    {.module = &probe_module},
};
static const ev_subsystem subsystem = {.name = "farm", .catalog = &catalog, .instances = instances, .instance_count = 2};
static const ev_kind_ref inputs[] = {
    {BENCH_REPORT, &nodework_report_entry},
    {BENCH_REFUSED, &nodework_refused_entry},
    {BENCH_JOB_WANTED, &nodework_job_wanted_entry},
    {BENCH_NODE_CHANGED, &nodework_node_changed_entry},
    {BENCH_PLACED, &nodework_placed_entry},
};

bool nodebook_bench_open(void) {
    evtest_config config = {.system_name = "demo", .subsystem = &subsystem, .module = "nodework.nodebook", .area = area,
                            .area_bytes = sizeof area, .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    memset(&book, 0, sizeof book);
    report_number = 0;
    starts = 0;
    bench_list_clear();
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK && nodebook_bench_start() == EVTEST_OK;
}

evtest_kit *nodebook_bench_kit(void) {
    return &kit;
}

const nodebook_state *nodebook_bench_book(void) {
    return &book;
}

uint32_t bench_waiting_at_look(void) {
    return waiting;
}

evtest_rc nodebook_bench_step(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = TIME_US};
    return evtest_kit_step(&kit, &event);
}

evtest_rc nodebook_bench_deliver(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = TIME_US};
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc nodebook_bench_start(void) {
    starts++;
    return evtest_kit_start(&kit, starts, TIME_US);
}

uint64_t bench_want_job(void) {
    uint64_t number = evtest_next_seq(&kit.bench);
    nodework_job_wanted wanted = {.demand = {.memory_bytes = BENCH_MEMORY, .cpu_milli = 1}, .wall_limit_ms = BENCH_WALL_MS,
                                  .run_ms = UINT32_MAX, .processor_ms = UINT32_MAX, .work_class = NODEWORK_PURE};
    memset(wanted.spec_digest, BENCH_DIGEST_FILL, sizeof wanted.spec_digest);
    return nodebook_bench_step(BENCH_JOB_WANTED, &wanted, sizeof wanted) == EVTEST_OK ? number : 0;
}

uint64_t bench_place(uint64_t job, uint16_t node) {
    uint64_t seq = evtest_next_seq(&kit.bench);
    nodework_placed placed = {.job = job, .cluster = 1, .epoch = NODEBOOK_EPOCH, .node = node};
    return nodebook_bench_step(BENCH_PLACED, &placed, sizeof placed) == EVTEST_OK ? seq : 0;
}

evtest_rc nodebook_bench_refuse(uint64_t seq, uint16_t node, uint8_t reason) {
    nodework_refused refused = {.key = {.seq = seq, .cluster = 1, .epoch = NODEBOOK_EPOCH}, .node = node, .reason = reason};
    return nodebook_bench_step(BENCH_REFUSED, &refused, sizeof refused);
}

void bench_list_clear(void) {
    memset(listed, 0, sizeof listed);
    listed_count = 0;
}

nodework_seen *bench_list(uint64_t seq, uint8_t phase) {
    nodework_seen *seen = &listed[listed_count % NODEWORK_TRIES_MOST];
    if (listed_count < NODEWORK_TRIES_MOST) listed_count++;
    *seen = (nodework_seen){.key = {.seq = seq, .cluster = 1, .epoch = NODEBOOK_EPOCH}, .phase = phase};
    if (phase == NODEWORK_ENDED) seen->cause = NODEWORK_CAUSE_EXIT;
    return seen;
}

evtest_rc bench_report_as(const nodework_report *report) {
    static _Alignas(8) unsigned char record[REPORT_FIXED + sizeof listed];
    uint32_t tail = (uint32_t)listed_count * SEEN_BYTES;
    memcpy(record, report, sizeof *report);
    record[offsetof(nodework_report, count)] = listed_count;
    memcpy(record + REPORT_FIXED, listed, tail);
    return nodebook_bench_step(BENCH_REPORT, record, REPORT_FIXED + tail);
}

evtest_rc bench_report(uint16_t node) {
    nodework_report report = {.boot = 1, .starts = 1, .node = node};
    report_number++;
    report.number = report_number;
    return bench_report_as(&report);
}

uint8_t bench_phase(uint64_t seq) {
    nodework_key key = {.seq = seq, .cluster = 1, .epoch = NODEBOOK_EPOCH};
    const nodebook_try *row = nodebook_find_try(&book, &key);
    return row == NULL ? NODEBOOK_FREE : row->phase;
}

bool bench_output(uint16_t kind, uint32_t which, void *payload, uint32_t bytes) {
    uint32_t found = 0;
    const unsigned char *place = NULL;
    ev_head head;
    for (uint32_t index = 0; evtest_output(&kit.bench, index, &head, &place); index++) {
        if (head.kind != kind) continue;
        if (found == which) {
            if (payload != NULL && head.len == bytes) memcpy(payload, place, bytes);
            return payload == NULL || head.len == bytes;
        }
        found++;
    }
    return false;
}

uint32_t bench_count(uint16_t kind) {
    uint32_t found = 0;
    while (bench_output(kind, found, NULL, 0)) found++;
    return found;
}

uint32_t bench_orders(uint8_t verb) {
    uint32_t found = 0;
    nodework_want want;
    for (uint32_t which = 0; bench_output(BENCH_WANT, which, &want, sizeof want); which++) {
        if (want.verb == verb) found++;
    }
    return found;
}

bool bench_ordered(uint8_t verb, uint64_t seq, uint16_t node) {
    nodework_want want;
    for (uint32_t which = 0; bench_output(BENCH_WANT, which, &want, sizeof want); which++) {
        if (want.verb == verb && want.key.seq == seq && want.node == node) return true;
    }
    return false;
}
