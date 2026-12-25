#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/buslink/tests/buslinkbench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OPS_MAX = 128, OP_BYTES = 4, WAYS = 4, KIND_PICKS = 4, HIGH = 8 };

typedef struct model_way {
    buslinkbench_way way;
    uint64_t last;
    bool hole;
} model_way;

static const model_way fresh[WAYS] = {{.way = {2, 1}}, {.way = {2, 2}}, {.way = {3, 1}}, {.way = {9, 9}}};
static model_way model[WAYS];

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t number_of(uint8_t pick) {
    return pick < UINT8_MAX - HIGH ? pick % (HIGH * WAYS) : UINT64_MAX - (UINT8_MAX - pick);
}

static bool kind_has_a_row(const model_way *way, uint16_t kind) {
    if (way == &model[WAYS - 1]) return false;
    return kind == BUSLINKBENCH_THERE_COUNT || (way == &model[0] && kind != BUSLINKBENCH_THERE_NOTHING);
}

static void check_hole(model_way *way, const buslink_arrived *event) {
    const buslink_hole hole = {.list = event->list, .system = event->system, .last = way->last, .before = event->before, .seq = event->seq};
    require(way->hole ? buslinkbench_gave_nothing() : buslinkbench_told_hole(&hole));
    way->hole = true;
}

static void check_next(model_way *way, const buslink_arrived *event) {
    if (!kind_has_a_row(way, event->kind)) {
        require(buslinkbench_refused_for(event, BUSLINK_REFUSED_NO_ROW));
    } else if (event->kind == BUSLINKBENCH_THERE_COUNT && event->bytes == sizeof(buslinkbench_count)) {
        require(buslinkbench_gave(event->seq));
    } else {
        require(buslinkbench_refused_for(event, BUSLINK_REFUSED_LENGTH));
    }
    way->last = event->seq;
    way->hole = false;
}

static void check_answer(model_way *way, const buslink_arrived *event) {
    if (event->seq <= way->last) {
        require(buslinkbench_gave_nothing());
    } else if (event->before != way->last) {
        check_hole(way, event);
    } else {
        check_next(way, event);
    }
}

static void run_op(const uint8_t *pick) {
    model_way *way = &model[pick[0] % WAYS];
    const uint64_t seq = number_of(pick[2]);
    const uint64_t before = pick[3] % 2 == 0 ? way->last : number_of(pick[3]);
    uint64_t stored[2] = {seq, 0};
    buslink_arrived event = buslinkbench_event(way->way, BUSLINKBENCH_THERE_NOTE, seq, before);
    event.kind += pick[1] % KIND_PICKS;
    event.bytes = pick[1] < UINT8_MAX / 2 ? sizeof(buslinkbench_count) : pick[1] % sizeof(buslinkbench_count);
    require(buslinkbench_send(&event, stored));
    check_answer(way, &event);
    for (uint32_t index = 0; index < WAYS; index++) require(buslinkbench_last(model[index].way) == model[index].last);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static buslink_state before;
    const size_t ops = size / OP_BYTES < OPS_MAX ? size / OP_BYTES : OPS_MAX;
    memcpy(model, fresh, sizeof model);
    require(buslinkbench_open());
    for (size_t index = 0; index < ops; index++) run_op(data + index * OP_BYTES);
    before = buslinkbench_ways;
    require(evtest_kit_refold(&buslinkbench_kit) == EVTEST_OK);
    require(memcmp(&before, &buslinkbench_ways, sizeof before) == 0);
    return 0;
}
