#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/nodework/nodebook/nodebook.h"
#include "lib/mod/nodework/nodeplace/tests/nodeplace_bench.h"

enum { AREA_BYTES = 65536, SCRATCH_BYTES = 8192, JOURNAL_BYTES = 2097152, STEP_BYTES = 65536, INSTANCES = 2,
       REPORT_FIXED = sizeof(nodework_report), SEEN_BYTES = sizeof(nodework_seen) };

static evtest_kit kit;
static nodebook_state book;
static nodeplace_state placement;
static nodeplace_state initial;
static uint32_t rule_used = NODEPLACE_FIRST_FIT;
static int64_t now_us;
static uint64_t report_number;
static uint64_t starts;
static nodework_demand sizes[NODEBOOK_NODES];
static bool closed[NODEBOOK_NODES];
static nodework_seen listed[NODEWORK_TRIES_MOST];
static uint8_t listed_count;
static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char scratch[SCRATCH_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];

static const ev_entry *const entries[] = {
    &nodework_report_entry, &nodework_want_entry, &nodework_refused_entry, &nodework_beat_entry,
    &nodework_job_wanted_entry, &nodework_node_changed_entry, &nodework_look_entry, &nodework_placed_entry,
    &nodework_ended_entry, &nodework_not_started_entry, &nodework_job_dropped_entry,
};
static const ev_catalog *const libraries[] = {&nodework_library};
static const ev_catalog catalog = {.name = "demo.farm", .scope = 1, .entries = entries,
                                   .entry_count = sizeof entries / sizeof entries[0], .libraries = libraries,
                                   .library_count = 1};
static ev_instance instances[INSTANCES] = {
    {.module = &nodebook_module, .state = &book, .state_bytes = sizeof book},
    {.module = &nodeplace_module, .state = &placement, .initial = &initial, .state_bytes = sizeof placement},
};
static const ev_subsystem subsystem = {.name = "farm", .catalog = &catalog, .instances = instances, .instance_count = INSTANCES};
static const ev_kind_ref inputs[FARM_INPUTS] = {
    {FARM_REPORT, &nodework_report_entry},
    {FARM_REFUSED, &nodework_refused_entry},
    {FARM_JOB_WANTED, &nodework_job_wanted_entry},
    {FARM_NODE_CHANGED, &nodework_node_changed_entry},
};

bool farm_open_with(const ev_module *module, const nodeplace_setup *setup) {
    evtest_config config = {.system_name = "demo", .subsystem = &subsystem, .module = "nodework.nodebook", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = FARM_INPUTS};
    instances[1].module = module;
    initial.setup = *setup;
    now_us = FARM_START_US;
    report_number = 0;
    starts = 0;
    memset(sizes, 0, sizeof sizes);
    memset(closed, 0, sizeof closed);
    farm_list_clear();
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK && farm_start() == EVTEST_OK;
}

void farm_use_rule(uint32_t rule) {
    rule_used = rule;
}

bool farm_open(void) {
    nodeplace_setup setup = {.rule = rule_used, .cluster = FARM_CLUSTER};
    return farm_open_with(&nodeplace_module, &setup);
}

const ev_subsystem *farm_subsystem(void) {
    return &subsystem;
}

const ev_kind_ref *farm_inputs(void) {
    return inputs;
}

evtest_kit *farm_kit(void) {
    return &kit;
}

const nodebook_state *farm_book(void) {
    return &book;
}

const nodeplace_arrivals *farm_arrivals(void) {
    return &placement.arrivals;
}

void farm_set_time(int64_t time_us) {
    now_us = time_us;
}

static evtest_rc step(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us};
    return evtest_kit_step(&kit, &event);
}

evtest_rc farm_start(void) {
    starts++;
    return evtest_kit_start(&kit, starts, now_us);
}

nodework_demand farm_demand(uint32_t amount) {
    return (nodework_demand){.memory_bytes = (uint64_t)amount * FARM_KIB, .disk_bytes = (uint64_t)amount * FARM_KIB,
                             .network_bytes = (uint64_t)amount * FARM_KIB, .cpu_milli = amount, .disk_operations = amount};
}

void farm_set_figure(nodework_demand *demand, uint32_t figure, uint32_t amount) {
    if (figure == 0) demand->memory_bytes = (uint64_t)amount * FARM_KIB;
    if (figure == 1u) demand->disk_bytes = (uint64_t)amount * FARM_KIB;
    if (figure == 2u) demand->network_bytes = (uint64_t)amount * FARM_KIB;
    if (figure == 3u) demand->cpu_milli = amount;
    if (figure == 4u) demand->disk_operations = amount;
}

uint64_t farm_want_work(const nodework_demand *demand, uint8_t work_class, uint32_t processor_ms) {
    uint64_t number = evtest_next_seq(&kit.bench);
    nodework_job_wanted wanted = {.demand = *demand, .wall_limit_ms = FARM_WALL_MS, .run_ms = UINT32_MAX,
                                  .processor_ms = processor_ms, .work_class = work_class};
    return step(FARM_JOB_WANTED, &wanted, sizeof wanted) == EVTEST_OK ? number : 0;
}

uint64_t farm_want_job(const nodework_demand *demand, uint8_t work_class) {
    return farm_want_work(demand, work_class, UINT32_MAX);
}

void farm_set_size(uint16_t node, const nodework_demand *size) {
    sizes[node] = *size;
}

void farm_set_closed(uint16_t node, bool no_new_work) {
    closed[node] = no_new_work;
}

evtest_rc farm_health(uint16_t node, uint8_t health) {
    nodework_node_changed changed = {.node = node, .health = health};
    return step(FARM_NODE_CHANGED, &changed, sizeof changed);
}

bool farm_join(uint16_t node, const nodework_demand *size) {
    farm_list_clear();
    farm_set_size(node, size);
    return farm_report(node) == EVTEST_OK && farm_health(node, NODEWORK_HEALTHY) == EVTEST_OK;
}

evtest_rc farm_refuse(uint64_t seq, uint16_t node, uint8_t reason) {
    nodework_refused refused = {.key = {.seq = seq, .cluster = FARM_CLUSTER, .epoch = NODEBOOK_EPOCH}, .node = node,
                                .reason = reason};
    return step(FARM_REFUSED, &refused, sizeof refused);
}

void farm_list_clear(void) {
    memset(listed, 0, sizeof listed);
    listed_count = 0;
}

nodework_seen *farm_list(uint64_t seq, uint8_t phase) {
    nodework_seen *seen = &listed[listed_count % NODEWORK_TRIES_MOST];
    if (listed_count < NODEWORK_TRIES_MOST) listed_count++;
    *seen = (nodework_seen){.key = {.seq = seq, .cluster = FARM_CLUSTER, .epoch = NODEBOOK_EPOCH}, .phase = phase};
    if (phase == NODEWORK_ENDED) seen->cause = NODEWORK_CAUSE_EXIT;
    return seen;
}

evtest_rc farm_report(uint16_t node) {
    static _Alignas(8) unsigned char record[REPORT_FIXED + sizeof listed];
    nodework_report report = {.boot = 1, .starts = 1, .size = sizes[node], .node = node, .no_new_work = closed[node],
                              .count = listed_count};
    uint32_t tail = (uint32_t)listed_count * SEEN_BYTES;
    report_number++;
    report.number = report_number;
    memcpy(record, &report, sizeof report);
    memcpy(record + REPORT_FIXED, listed, tail);
    return step(FARM_REPORT, record, REPORT_FIXED + tail);
}

evtest_rc farm_report_all(const farm_end *end) {
    farm_list_clear();
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        const nodebook_try *row = &book.tries[index];
        if (row->phase != NODEBOOK_FREE && row->node == end->node) farm_list(row->key.seq, end->phase)->cause = end->cause;
    }
    return farm_report(end->node);
}

bool farm_placed_at(uint32_t which, farm_placed *placed) {
    uint32_t found = 0;
    const unsigned char *place = NULL;
    ev_head head;
    for (uint32_t index = 0; evtest_output(&kit.bench, index, &head, &place); index++) {
        if (head.kind != FARM_PLACED) continue;
        found++;
        if (found <= which) continue;
        placed->seq = head.seq;
        memcpy(&placed->event, place, sizeof placed->event);
        return true;
    }
    return false;
}

uint32_t farm_placed_count(void) {
    uint32_t count = 0;
    farm_placed placed;
    while (farm_placed_at(count, &placed)) count++;
    return count;
}

uint32_t farm_open_tries(uint64_t job) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        if (nodebook_try_open(&book.tries[index]) && book.tries[index].job == job) count++;
    }
    return count;
}
