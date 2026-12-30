#include "lib/mod/buslink/tests/buslinkbench.h"

#include <stddef.h>
#include <string.h>

enum { AREA_BYTES = BUSLINKBENCH_STEP_BYTES, JOURNAL_BYTES = 1048576 };

evtest_kit buslinkbench_kit;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char packed[EV_MAX_PAYLOAD_BYTES];

buslink_arrived buslinkbench_event(buslinkbench_way way, uint16_t kind, uint64_t seq, uint64_t before) {
    return (buslink_arrived){.list = way.list, .system = way.system, .kind = kind, .seq = seq, .before = before,
                             .writer = BUSLINKBENCH_WRITER, .time_us = BUSLINKBENCH_TIME_THERE_US};
}

uint32_t buslinkbench_pack(unsigned char *payload, const buslink_arrived *event, const void *stored) {
    memcpy(payload, event, sizeof *event);
    if (event->bytes > 0) memcpy(payload + sizeof *event, stored, event->bytes);
    return BUSLINK_ARRIVED_BYTES + event->bytes;
}

bool buslinkbench_open_with(const buslink_state *table) {
    const evtest_config config = {.system_name = "shop", .subsystem = &buslinkbench_subsystem, .module = "buslink.take", .area = area,
                                  .area_bytes = sizeof area};
    const evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = BUSLINKBENCH_STEP_BYTES,
                                     .inputs = buslinkbench_inputs, .input_count = 2};
    buslinkbench_initial = *table;
    return evtest_kit_open(&buslinkbench_kit, &config, &extra, NULL) == EVTEST_OK;
}

bool buslinkbench_open(void) {
    return buslinkbench_open_with(&buslinkbench_table);
}

bool buslinkbench_send(const buslink_arrived *event, const void *stored) {
    const uint32_t bytes = buslinkbench_pack(packed, event, stored);
    const evtest_event input = {.kind = BUSLINKBENCH_ARRIVED, .len = bytes, .payload = packed, .time_us = BUSLINKBENCH_TIME_HERE_US};
    return evtest_kit_step(&buslinkbench_kit, &input) == EVTEST_OK;
}

bool buslinkbench_count_sent(buslinkbench_way way, uint64_t seq, uint64_t before) {
    const buslinkbench_count count = {.number = seq};
    buslink_arrived event = buslinkbench_event(way, BUSLINKBENCH_THERE_COUNT, seq, before);
    event.bytes = sizeof count;
    return buslinkbench_send(&event, &count);
}

bool buslinkbench_gave(uint64_t number) {
    const buslinkbench_count count = {.number = number};
    const evtest_expect wanted = {.kind = BUSLINKBENCH_COUNT, .len = sizeof count, .payload = &count};
    return evtest_only_output(&buslinkbench_kit.bench, &wanted);
}

bool buslinkbench_gave_nothing(void) {
    return evtest_output_count(&buslinkbench_kit.bench) == 0;
}

bool buslinkbench_told_hole(const buslink_hole *wanted) {
    const evtest_expect hole = {.kind = BUSLINKBENCH_HOLE, .len = sizeof *wanted, .payload = wanted};
    return evtest_only_output(&buslinkbench_kit.bench, &hole);
}

bool buslinkbench_refused_for(const buslink_arrived *event, uint8_t reason) {
    const buslink_refused refused = {.list = event->list, .system = event->system, .kind = event->kind, .seq = event->seq,
                                     .writer = event->writer, .bytes = event->bytes, .reason = reason};
    const evtest_expect wanted = {.kind = BUSLINKBENCH_REFUSED, .len = sizeof refused, .payload = &refused};
    return evtest_only_output(&buslinkbench_kit.bench, &wanted);
}

uint64_t buslinkbench_last(buslinkbench_way way) {
    return buslink_last(&buslinkbench_ways.ways, way.list, way.system);
}
